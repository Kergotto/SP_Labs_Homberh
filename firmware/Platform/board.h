#ifndef BOARD_H
#define BOARD_H

/* інтерфейс плати для App; без HAL */
#include "bus.h"

enum { PROBE_IMU, PROBE_REACT, PROBE_LONG };

typedef struct {
  uint32_t rx_bytes, rx_dropped, rx_ore, btn_edges;
} board_counters_t;

typedef struct {
  uint32_t stack_used, stack_size, heap_arena, heap_used;
} board_mem_t;

typedef struct {
  i2c_bus_t i2c;
  spi_bus_t spi;
  pwm_out_t pwm_pan, pwm_tilt;
  uint16_t (*adc_pot)(void);
  int (*button)(void);
  void (*led)(int on);
  uint32_t (*millis)(void);
  /* мкс від старту, переповнення раз на ~71 хв */
  uint32_t (*micros)(void);
  /* блокувальна передача в UART */
  void (*write)(const char *s, uint32_t n);
  /* такти ядра, 48 МГц; переповнення раз на ~89 с */
  uint32_t (*cycles)(void);
  void (*probe)(int id, int on);
  /* натискання з ISR: t – мітка спаду, gap – тиша на лінії перед ним (такти) */
  int (*btn_take)(uint32_t *t, uint32_t *gap);
  /* байт з кільця UART RX і такт його прийому */
  int (*rx_take)(uint8_t *c, uint32_t *t);
  void (*counters)(board_counters_t *c);
  void (*mem)(board_mem_t *m);
  /* скидання MCU посеред наступного блоку SD – імітація зникнення живлення */
  void (*fault_sd_reset)(void);
  /* критична секція для даних, які пишуть кілька задач */
  void (*crit)(int on);
  uint32_t sysclk_hz;
} board_t;

#define ADC_ERROR 0xFFFF

const board_t *board_init(void);
/* для ОС: байт UART з ISR (0 – черга повна) і натискання з ISR */
void board_hooks(int (*rx)(uint8_t c, uint32_t t), void (*btn)(void));

#endif
