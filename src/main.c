#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/sleep.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "chronometer.h"
#include "config.h"
#include "drivers/adc.h"
#include "drivers/ssd1306.h"
#include "drivers/systick.h"
#include "drivers/twi.h"
#include "drivers/uart.h"

#define OLED_TEXT_COL   16U /* (128 - 8 * 12) / 2 -> horizontally centered */
#define OLED_TEXT_PAGE  1U  /* Pages 1..2 (rows 8..23) -> vertically centered */

static void power_init(void) {
    /* Disable unused Analog Comparator to save current */
    ACSR = (1U << ACD);

    /* Clock-gate unused peripherals via Power Reduction Register (PRR) */
    uint8_t prr_mask = (uint8_t)((1U << PRSPI) | (1U << PRTIM0) | (1U << PRTIM2));
#if !ENABLE_UART_DEBUG
    prr_mask |= (1U << PRUSART0);
#endif
    PRR = prr_mask;
}

static void cpu_sleep_idle(void) {
    set_sleep_mode(SLEEP_MODE_IDLE);
    cli();
    sleep_enable();
    sei();
    sleep_cpu();
    sleep_disable();
}

static uint16_t calibrate_baseline(void) {
    ssd1306_draw_text_2x(OLED_TEXT_COL, OLED_TEXT_PAGE, "CALIB...");
    systick_delay_ms(CALIBRATION_SETTLE_MS);

    uint32_t sum = 0UL;
    for (uint8_t i = 0U; i < CALIBRATION_SAMPLES; ++i) {
        sum += adc_read_oversampled(SENSOR_ADC_CHANNEL, SENSOR_OVERSAMPLES);
        systick_delay_ms(5UL);
    }
    return (uint16_t)((sum + (CALIBRATION_SAMPLES / 2U)) / CALIBRATION_SAMPLES);
}

#if ENABLE_UART_DEBUG
static void log_telemetry(uint16_t raw, const chronometer_t *c) {
    uart_puts_p(PSTR("raw="));
    uart_put_u16(raw);
    uart_puts_p(PSTR(" filt="));
    uart_put_i16(chronometer_filtered_load(c));
    uart_puts_p(PSTR(" base="));
    uart_put_i16(c->baseline);
    uart_puts_p(PSTR(" delta="));
    uart_put_i16(chronometer_load_delta(c));
    uart_puts_p(PSTR(" down="));
    uart_putc(c->can_down ? '1' : '0');
    uart_puts_p(PSTR(" state="));
    uart_puts(chronometer_state_name(c->state));
    uart_puts_p(PSTR("\r\n"));
}
#endif

int main(void) {
    power_init();
    systick_init();
    adc_init(SENSOR_ADC_CHANNEL);
    twi_init(TWI_FREQ_HZ);

#if ENABLE_UART_DEBUG
    uart_init(UART_BAUD_RATE);
#endif

    if (!ssd1306_init()) {
        /* Display failed to ACK on I2C: halt in lowest-power sleep mode */
        set_sleep_mode(SLEEP_MODE_PWR_DOWN);
        cli();
        sleep_enable();
        sleep_cpu();
        for (;;) {
        }
    }

    /* Enable global interrupts for Timer1 systick before sleep-based delays */
    sei();

    uint16_t raw_baseline = calibrate_baseline();

    const chronometer_config_t cfg = {
        .place_threshold   = SENSOR_PLACE_THRESHOLD,
        .lift_threshold    = SENSOR_LIFT_THRESHOLD,
        .debounce_ms       = SENSOR_DEBOUNCE_MS,
        .drift_band        = SENSOR_DRIFT_BAND,
        .drift_interval_ms = SENSOR_DRIFT_INTERVAL_MS,
        .rises_on_load     = (SENSOR_RISES_ON_LOAD != 0)
    };

    chronometer_t chrono;
    chronometer_init(&chrono, &cfg, raw_baseline);

    uint32_t last_poll_ms = systick_millis();
    uint32_t last_display_ms = last_poll_ms;
#if ENABLE_UART_DEBUG
    uint32_t last_debug_ms = last_poll_ms;
#endif
    char last_rendered[9] = "";

    for (;;) {
        uint32_t now_ms = systick_millis();
        bool state_changed = false;

        if ((now_ms - last_poll_ms) >= SENSOR_POLL_INTERVAL_MS) {
            last_poll_ms = now_ms;

            uint16_t raw = adc_read_oversampled(SENSOR_ADC_CHANNEL, SENSOR_OVERSAMPLES);
            state_changed = chronometer_step(&chrono, raw, now_ms);

#if ENABLE_UART_DEBUG
            if ((now_ms - last_debug_ms) >= UART_DEBUG_INTERVAL_MS) {
                last_debug_ms = now_ms;
                log_telemetry(raw, &chrono);
            }
#endif
        }

        char time_buf[9];
        chronometer_format_time(chronometer_display_ms(&chrono, now_ms), time_buf);

        bool text_changed = (strcmp(time_buf, last_rendered) != 0);
        bool refresh_due = ((now_ms - last_display_ms) >= DISPLAY_REFRESH_MS);

        if (text_changed && (state_changed || chrono.state != CHRONO_STATE_RUNNING || refresh_due)) {
            ssd1306_draw_text_2x(OLED_TEXT_COL, OLED_TEXT_PAGE, time_buf);
            memcpy(last_rendered, time_buf, sizeof(last_rendered));
            last_display_ms = now_ms;
        }

        /* Sleep until next 1 ms Timer1 tick (USART0 & Timer1 stay active in IDLE) */
        cpu_sleep_idle();
    }
}
