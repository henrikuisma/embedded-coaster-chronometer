#ifndef DRIVER_SYSTICK_H
#define DRIVER_SYSTICK_H

#include <stdint.h>

/* Configures Timer1 in CTC mode for an exact 1 ms monotonic interrupt tick. */
void     systick_init(void);

/* Interrupt-safe (atomic) 32-bit millisecond counter readout. */
uint32_t systick_millis(void);

/* Low-power delay that sleeps in IDLE mode between 1 ms Timer1 ticks. */
void     systick_delay_ms(uint32_t ms);

#endif /* DRIVER_SYSTICK_H */
