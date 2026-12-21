#ifndef DRIVER_ADC_H
#define DRIVER_ADC_H

#include <stdint.h>

/* Initializes the 10-bit SAR ADC (AVCC ref, 125 kHz clock @ 16 MHz). */
void     adc_init(uint8_t channel);

/* Single 10-bit blocking conversion (0..1023) on the given ADC channel (0..7). */
uint16_t adc_read_raw(uint8_t channel);

/* Averages `samples` consecutive readings with integer rounding. */
uint16_t adc_read_oversampled(uint8_t channel, uint8_t samples);

#endif /* DRIVER_ADC_H */
