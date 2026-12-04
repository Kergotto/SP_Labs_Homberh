#ifndef FAKE_BOARD_H
#define FAKE_BOARD_H

/* fake-плата: MPU-6050 і SSD1306 як моделі регістрів на I2C, SD – fake_sd, час і UART – керовані тестом */
#include "board.h"

#define FAKE_OUT 16384

typedef struct {
  int mpu_present, oled_present;
  uint8_t mpu_regs[128];
  uint8_t mpu_ptr;
  int mpu_reads;
  int mpu_fail_reads;   /* скільки наступних читань повернуть NACK */
  uint32_t oled_bytes;
  uint16_t pwm[2];
  uint16_t adc;
  int button;
  int led, led_toggles;
  uint32_t ms;
  uint32_t cyc;         /* такти: тест сам рухає час */
  int probe[3], probe_rises[3];
  int btn_pending;
  uint32_t btn_t, btn_gap;
  const char *rx;       /* байти, що «прийшли» в UART */
  uint32_t rx_pos;
  board_counters_t cnt;
  int sd_reset_armed;
  int crit;            /* вкладеність критичної секції, має повертатися до 0 */
  char out[FAKE_OUT];
  uint32_t out_n;
} fake_board_t;

extern fake_board_t fb;
extern board_t fake_board;

void fake_board_reset(void);
void fake_board_accel(int16_t ax, int16_t ay, int16_t az);
void fake_board_gyro(int16_t gx, int16_t gy, int16_t gz);
void fake_board_out_clear(void);

#endif
