#include "drivers/adc.h"

#include <avr/io.h>

void adc_init(uint8_t channel) {
    channel &= 0x07U;

    /* Configure pin as high-Z analog input and disable its digital buffer (ADC0..5) */
    if (channel <= 5U) {
        DDRC &= (uint8_t)~(1U << channel);
        PORTC &= (uint8_t)~(1U << channel);
        DIDR0 |= (uint8_t)(1U << channel);
    }

    /* Reference = AVCC (REFS0 = 1), right-adjusted 10-bit result */
    ADMUX = (uint8_t)((1U << REFS0) | channel);

    /* Enable ADC, prescaler /128 -> 125 kHz ADC clock at 16 MHz (optimal 50..200 kHz) */
    ADCSRA = (uint8_t)((1U << ADEN) | (1U << ADPS2) | (1U << ADPS1) | (1U << ADPS0));

    /* Discard the first conversion (25 ADC cycles) to settle internal S&H circuitry */
    (void)adc_read_raw(channel);
}

uint16_t adc_read_raw(uint8_t channel) {
    ADMUX = (uint8_t)((1U << REFS0) | (channel & 0x07U));
    ADCSRA |= (1U << ADSC);
    while (ADCSRA & (1U << ADSC)) {
        /* Wait for conversion complete (~104 us at 125 kHz) */
    }
    return ADC;
}

uint16_t adc_read_oversampled(uint8_t channel, uint8_t samples) {
    if (samples == 0U) {
        return 0U;
    }

    uint32_t sum = 0UL;
    for (uint8_t i = 0U; i < samples; ++i) {
        sum += adc_read_raw(channel);
    }
    return (uint16_t)((sum + (samples / 2U)) / samples);
}
