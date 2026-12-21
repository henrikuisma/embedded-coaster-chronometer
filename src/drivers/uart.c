#include "drivers/uart.h"

#include <avr/io.h>
#include <avr/pgmspace.h>

void uart_init(uint32_t baud) {
    /* Double-speed async mode (U2X0 = 1) gives 0.16% error at 9600 baud / 16 MHz */
    uint16_t ubrr = (uint16_t)((F_CPU / (8UL * baud)) - 1UL);
    UCSR0A = (1U << U2X0);
    UBRR0H = (uint8_t)(ubrr >> 8U);
    UBRR0L = (uint8_t)(ubrr & 0xFFU);
    UCSR0B = (1U << TXEN0);
    UCSR0C = (uint8_t)((1U << UCSZ01) | (1U << UCSZ00)); /* 8 data, no parity, 1 stop */
}

void uart_putc(char c) {
    while (!(UCSR0A & (1U << UDRE0))) {
        /* Wait for transmit data register empty */
    }
    UDR0 = (uint8_t)c;
}

void uart_puts(const char *s) {
    while (*s != '\0') {
        uart_putc(*s++);
    }
}

void uart_puts_p(const char *progmem_s) {
    char c;
    while ((c = (char)pgm_read_byte(progmem_s++)) != '\0') {
        uart_putc(c);
    }
}

void uart_put_u16(uint16_t val) {
    char buf[6];
    uint8_t idx = 0U;

    if (val == 0U) {
        uart_putc('0');
        return;
    }
    while (val > 0U) {
        buf[idx++] = (char)('0' + (val % 10U));
        val = (uint16_t)(val / 10U);
    }
    while (idx > 0U) {
        uart_putc(buf[--idx]);
    }
}

void uart_put_i16(int16_t val) {
    if (val < 0) {
        uart_putc('-');
        uart_put_u16((uint16_t)(-(int32_t)val));
    } else {
        uart_put_u16((uint16_t)val);
    }
}
