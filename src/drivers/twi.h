#ifndef DRIVER_TWI_H
#define DRIVER_TWI_H

#include <stdbool.h>
#include <stdint.h>

/* Initializes ATmega328P hardware TWI (I2C) in master mode at `scl_hz`. */
void twi_init(uint32_t scl_hz);

/* Sends START + 8-bit SLA+W address. Returns false on NACK or bus timeout. */
bool twi_start(uint8_t sla_w);

/* Transmits one data byte. Returns false on NACK or bus timeout. */
bool twi_write(uint8_t data);

/* Issues STOP condition on the I2C bus. */
void twi_stop(void);

#endif /* DRIVER_TWI_H */
