#ifndef APP_H
#define APP_H

#include "board.h"
#include "mpu6050.h"
#include "ssd1306.h"
#include "sdcard.h"
#include "servo.h"

#define APP_PERIOD_MS    10
#define APP_LOG_EVERY    100
#define APP_IMU_FAIL_MAX 3
#define APP_DEBOUNCE_MS  30

typedef struct {
  const board_t *b;
  mpu6050_t imu;
  ssd1306_t oled;
  sdcard_t sd;
  servo_t pan, tilt;

  mpu6050_raw_t raw;
  status_t imu_st;
  int16_t pitch, roll, dz;
  int fails, btn_prev;
  uint32_t steps, btn_t;
} app_t;

void app_init(app_t *a, const board_t *b);
/* один цикл керування; повертає 1, якщо кнопка запустила самотест */
int app_step(app_t *a, uint32_t now);
void app_main(void);

#endif
