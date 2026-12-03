#ifndef FAKE_BOARD_H
#define FAKE_BOARD_H

/* fake-плата: MPU-6050 і SSD1306 як моделі регістрів на I2C, SD – fake_sd */
#include "board.h"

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
  int led;
  uint32_t ms;
} fake_board_t;

extern fake_board_t fb;
extern board_t fake_board;

void fake_board_reset(void);
void fake_board_accel(int16_t ax, int16_t ay, int16_t az);

#endif
