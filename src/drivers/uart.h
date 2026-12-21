#ifndef DRIVER_UART_H
#define DRIVER_UART_H

#include <stdint.h>

/* Initializes USART0 in TX-only 8N1 mode using U2X double-speed clocking. */
void uart_init(uint32_t baud);
void uart_putc(char c);
void uart_puts(const char *s);
void uart_puts_p(const char *progmem_s);
void uart_put_u16(uint16_t val);
void uart_put_i16(int16_t val);

#endif /* DRIVER_UART_H */
