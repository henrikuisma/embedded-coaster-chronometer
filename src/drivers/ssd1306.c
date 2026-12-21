#include "drivers/ssd1306.h"

#include <avr/pgmspace.h>
#include "config.h"
#include "drivers/twi.h"

#define SSD1306_SLA_W      ((uint8_t)(OLED_I2C_ADDR << 1U))
#define SSD1306_CTRL_CMD   0x00U
#define SSD1306_CTRL_DATA  0x40U

/* 128x32 SSD1306 initialization sequence (internal charge pump, page addressing). */
static const uint8_t SSD1306_INIT_SEQ[] PROGMEM = {
    0xAEU,              /* Display OFF */
    0xD5U, 0x80U,       /* Clock divide ratio / oscillator frequency */
    0xA8U, 0x1FU,       /* Multiplex ratio = 31 (32 rows) */
    0xD3U, 0x00U,       /* Display offset = 0 */
    0x40U,              /* Start line = 0 */
    0x8DU, 0x14U,       /* Charge pump enable (internal VCC) */
    0x20U, 0x02U,       /* Memory addressing mode = Page Addressing */
#if DISPLAY_ROTATE_180
    0xA0U,              /* Segment remap = 0 (180-deg horizontal flip) */
    0xC0U,              /* COM scan direction = normal (180-deg vertical flip) */
#else
    0xA1U,              /* Segment remap = 1 (default upright orientation) */
    0xC8U,              /* COM scan direction = remapped */
#endif
    0xDAU, 0x02U,       /* COM pins hardware config (sequential, 128x32) */
    0x81U, 0x8FU,       /* Contrast */
    0xD9U, 0xF1U,       /* Pre-charge period (internal VCC) */
    0xDBU, 0x40U,       /* VCOMH deselect level */
    0xA4U,              /* Resume RAM content display */
    0xA6U,              /* Normal (non-inverted) display */
    0x2EU               /* Deactivate scroll */
};

/* Minimal 5x7 font stored exclusively in Flash (PROGMEM): 0 SRAM footprint.
 * Bit 0 = top pixel row, Bit 6 = bottom pixel row. */
typedef struct {
    char    ch;
    uint8_t cols[5];
} glyph_t;

static const glyph_t FONT_5X7[] PROGMEM = {
    {'0', {0x3EU, 0x41U, 0x41U, 0x41U, 0x3EU}},
    {'1', {0x00U, 0x42U, 0x7FU, 0x40U, 0x00U}},
    {'2', {0x42U, 0x61U, 0x51U, 0x49U, 0x46U}},
    {'3', {0x22U, 0x41U, 0x49U, 0x49U, 0x36U}},
    {'4', {0x18U, 0x14U, 0x12U, 0x7FU, 0x10U}},
    {'5', {0x27U, 0x45U, 0x45U, 0x45U, 0x39U}},
    {'6', {0x3CU, 0x4AU, 0x49U, 0x49U, 0x30U}},
    {'7', {0x01U, 0x71U, 0x09U, 0x05U, 0x03U}},
    {'8', {0x36U, 0x49U, 0x49U, 0x49U, 0x36U}},
    {'9', {0x06U, 0x49U, 0x49U, 0x29U, 0x1EU}},
    {':', {0x00U, 0x36U, 0x36U, 0x00U, 0x00U}},
    {'.', {0x00U, 0x60U, 0x60U, 0x00U, 0x00U}},
    {' ', {0x00U, 0x00U, 0x00U, 0x00U, 0x00U}},
    {'A', {0x7EU, 0x11U, 0x11U, 0x11U, 0x7EU}},
    {'B', {0x7FU, 0x49U, 0x49U, 0x49U, 0x36U}},
    {'C', {0x3EU, 0x41U, 0x41U, 0x41U, 0x22U}},
    {'E', {0x7FU, 0x49U, 0x49U, 0x49U, 0x41U}},
    {'I', {0x00U, 0x41U, 0x7FU, 0x41U, 0x00U}},
    {'L', {0x7FU, 0x40U, 0x40U, 0x40U, 0x40U}},
    {'R', {0x7FU, 0x09U, 0x19U, 0x29U, 0x46U}}
};

#define FONT_GLYPH_COUNT  (sizeof(FONT_5X7) / sizeof(FONT_5X7[0]))

static bool send_cmd_list(const uint8_t *cmds, uint8_t len) {
    if (!twi_start(SSD1306_SLA_W)) {
        twi_stop();
        return false;
    }
    bool ok = twi_write(SSD1306_CTRL_CMD);
    for (uint8_t i = 0U; ok && (i < len); ++i) {
        ok = twi_write(cmds[i]);
    }
    twi_stop();
    return ok;
}

static bool send_cmd_list_p(const uint8_t *progmem_cmds, uint8_t len) {
    if (!twi_start(SSD1306_SLA_W)) {
        twi_stop();
        return false;
    }
    bool ok = twi_write(SSD1306_CTRL_CMD);
    for (uint8_t i = 0U; ok && (i < len); ++i) {
        ok = twi_write(pgm_read_byte(&progmem_cmds[i]));
    }
    twi_stop();
    return ok;
}

static void set_page_col(uint8_t page, uint8_t col) {
    uint8_t cmds[3] = {
        (uint8_t)(0xB0U | (page & 0x03U)),
        (uint8_t)(0x00U | (col & 0x0FU)),
        (uint8_t)(0x10U | ((col >> 4U) & 0x0FU))
    };
    (void)send_cmd_list(cmds, 3U);
}

/* Expands 4 vertical bits (0..3) into 8 vertical bits (2x height). */
static uint8_t stretch_nibble(uint8_t nibble) {
    uint8_t out = 0U;
    if (nibble & 0x01U) { out |= 0x03U; }
    if (nibble & 0x02U) { out |= 0x0CU; }
    if (nibble & 0x04U) { out |= 0x30U; }
    if (nibble & 0x08U) { out |= 0xC0U; }
    return out;
}

static void load_glyph(char ch, uint8_t out_cols[5]) {
    for (uint8_t i = 0U; i < FONT_GLYPH_COUNT; ++i) {
        if ((char)pgm_read_byte(&FONT_5X7[i].ch) == ch) {
            for (uint8_t c = 0U; c < 5U; ++c) {
                out_cols[c] = pgm_read_byte(&FONT_5X7[i].cols[c]);
            }
            return;
        }
    }
    for (uint8_t c = 0U; c < 5U; ++c) {
        out_cols[c] = 0x00U;
    }
}

bool ssd1306_init(void) {
    if (!send_cmd_list_p(SSD1306_INIT_SEQ, (uint8_t)sizeof(SSD1306_INIT_SEQ))) {
        return false;
    }
    ssd1306_clear();

    uint8_t display_on = 0xAFU;
    return send_cmd_list(&display_on, 1U);
}

void ssd1306_clear(void) {
    for (uint8_t page = 0U; page < SSD1306_PAGES; ++page) {
        set_page_col(page, 0U);
        if (!twi_start(SSD1306_SLA_W)) {
            twi_stop();
            return;
        }
        if (twi_write(SSD1306_CTRL_DATA)) {
            for (uint8_t col = 0U; col < SSD1306_WIDTH; ++col) {
                if (!twi_write(0x00U)) {
                    break;
                }
            }
        }
        twi_stop();
    }
}

void ssd1306_draw_text_2x(uint8_t start_col, uint8_t top_page, const char *text) {
    if (top_page + 1U >= SSD1306_PAGES) {
        return;
    }

    for (uint8_t half = 0U; half < 2U; ++half) {
        set_page_col((uint8_t)(top_page + half), start_col);
        if (!twi_start(SSD1306_SLA_W)) {
            twi_stop();
            return;
        }
        if (!twi_write(SSD1306_CTRL_DATA)) {
            twi_stop();
            return;
        }

        uint8_t col = start_col;
        for (const char *p = text; *p != '\0'; ++p) {
            if ((uint16_t)col + 12U > SSD1306_WIDTH) {
                break;
            }
            uint8_t glyph[5];
            load_glyph(*p, glyph);

            for (uint8_t i = 0U; i < 5U; ++i) {
                uint8_t nibble = (half == 0U)
                                     ? (uint8_t)(glyph[i] & 0x0FU)
                                     : (uint8_t)(glyph[i] >> 4U);
                uint8_t px = stretch_nibble(nibble);
                (void)twi_write(px);
                (void)twi_write(px);
            }
            /* 2-pixel inter-character gap */
            (void)twi_write(0x00U);
            (void)twi_write(0x00U);
            col = (uint8_t)(col + 12U);
        }
        twi_stop();
    }
}

void ssd1306_set_contrast(uint8_t contrast) {
    uint8_t cmds[2] = {0x81U, contrast};
    (void)send_cmd_list(cmds, 2U);
}
