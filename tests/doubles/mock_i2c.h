#ifndef MOCK_I2C_H
#define MOCK_I2C_H

/* mock: перевіряє точну послідовність транзакцій, які драйвер подає на шину */
#include "bus.h"

extern i2c_bus_t mock_i2c;

void mock_i2c_reset(void);
void mock_i2c_expect_write(uint8_t addr, const uint8_t *d, uint16_t n, status_t ret);
void mock_i2c_expect_read(uint8_t addr, const uint8_t *d, uint16_t n, status_t ret);
void mock_i2c_verify(void);

#endif
