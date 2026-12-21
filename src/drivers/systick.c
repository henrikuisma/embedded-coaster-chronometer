#include "drivers/systick.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <util/atomic.h>

static volatile uint32_t g_systick_ms = 0UL;

ISR(TIMER1_COMPA_vect) {
    g_systick_ms++;
}

void systick_init(void) {
    /* Timer1 CTC mode (WGM12 = 1), prescaler /64 (CS11 | CS10):
     * 16 MHz / 64 = 250 kHz -> OCR1A = 249 yields an exact 1.000 ms tick. */
    TCCR1A = 0U;
    TCCR1B = (uint8_t)((1U << WGM12) | (1U << CS11) | (1U << CS10));
    TCNT1 = 0U;
    OCR1A = (uint16_t)((F_CPU / 64UL / 1000UL) - 1UL);
    TIMSK1 = (1U << OCIE1A);
}

uint32_t systick_millis(void) {
    uint32_t now;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        now = g_systick_ms;
    }
    return now;
}

void systick_delay_ms(uint32_t ms) {
    uint32_t start = systick_millis();
    set_sleep_mode(SLEEP_MODE_IDLE);
    while ((systick_millis() - start) < ms) {
        cli();
        sleep_enable();
        sei();
        sleep_cpu();
        sleep_disable();
    }
}
