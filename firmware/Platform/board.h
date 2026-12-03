#ifndef BOARD_H
#define BOARD_H

/* інтерфейс плати для App; без HAL */
#include "bus.h"

typedef struct {
  i2c_bus_t i2c;
  spi_bus_t spi;
  pwm_out_t pwm_pan, pwm_tilt;
  uint16_t (*adc_pot)(void);
  int (*button)(void);
  void (*led)(int on);
  uint32_t (*millis)(void);
  uint32_t sysclk_hz;
} board_t;

#define ADC_ERROR 0xFFFF

const board_t *board_init(void);

#endif
