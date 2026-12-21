#include "drivers/twi.h"

#include <avr/io.h>
#include <util/twi.h>

#define TWI_TIMEOUT_ITERS  2000U

static bool twi_wait_int(void) {
    uint16_t timeout = TWI_TIMEOUT_ITERS;
    while (!(TWCR & (1U << TWINT))) {
        if (--timeout == 0U) {
            return false;
        }
    }
    return true;
}

void twi_init(uint32_t scl_hz) {
    /* Enable internal pull-ups on PC4 (SDA) and PC5 (SCL) */
    DDRC &= (uint8_t)~((1U << PC4) | (1U << PC5));
    PORTC |= (uint8_t)((1U << PC4) | (1U << PC5));

    /* Prescaler = 1 (TWPS1:0 = 0); SCL = F_CPU / (16 + 2 * TWBR) */
    TWSR = 0U;
    uint32_t br = ((F_CPU / scl_hz) - 16UL) / 2UL;
    TWBR = (br > 255UL) ? 255U : (uint8_t)br;
    TWCR = (1U << TWEN);
}

bool twi_start(uint8_t sla_w) {
    TWCR = (uint8_t)((1U << TWINT) | (1U << TWSTA) | (1U << TWEN));
    if (!twi_wait_int()) {
        return false;
    }

    uint8_t status = TW_STATUS;
    if (status != TW_START && status != TW_REP_START) {
        return false;
    }

    TWDR = sla_w;
    TWCR = (uint8_t)((1U << TWINT) | (1U << TWEN));
    if (!twi_wait_int()) {
        return false;
    }

    return TW_STATUS == TW_MT_SLA_ACK;
}

bool twi_write(uint8_t data) {
    TWDR = data;
    TWCR = (uint8_t)((1U << TWINT) | (1U << TWEN));
    if (!twi_wait_int()) {
        return false;
    }
    return TW_STATUS == TW_MT_DATA_ACK;
}

void twi_stop(void) {
    TWCR = (uint8_t)((1U << TWINT) | (1U << TWEN) | (1U << TWSTO));
}
