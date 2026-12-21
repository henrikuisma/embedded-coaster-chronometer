#ifndef DRIVER_SSD1306_H
#define DRIVER_SSD1306_H

#include <stdbool.h>
#include <stdint.h>

#define SSD1306_WIDTH   128U
#define SSD1306_HEIGHT  32U
#define SSD1306_PAGES   4U

/* Zero-framebuffer 128x32 SSD1306 driver over hardware TWI.
 * Returns false if the display fails to acknowledge on the I2C bus. */
bool ssd1306_init(void);

/* Clears all 4 GDDRAM pages (128x32 pixels). */
void ssd1306_clear(void);

/* Streams 2x-scaled 5x7 glyphs (12x16 px cell) directly from PROGMEM to
 * `top_page` and `top_page + 1`, starting at pixel column `start_col`. */
void ssd1306_draw_text_2x(uint8_t start_col, uint8_t top_page, const char *text);

/* Sets hardware panel contrast (0x00..0xFF). */
void ssd1306_set_contrast(uint8_t contrast);

#endif /* DRIVER_SSD1306_H */
