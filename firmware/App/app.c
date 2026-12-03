#include <stdio.h>
#include "app.h"
#include "selftest.h"
#include "teleop.h"

void app_init(app_t *a, const board_t *b)
{
  *a = (app_t){0};
  a->b = b;
  a->imu = (mpu6050_t){&b->i2c, MPU6050_ADDR};
  a->oled = (ssd1306_t){&b->i2c, SSD1306_ADDR};
  a->sd = (sdcard_t){.bus = &b->spi};
  a->pan = (servo_t){&b->pwm_pan, 0};
  a->tilt = (servo_t){&b->pwm_tilt, 0};
}

int app_step(app_t *a, uint32_t now)
{
  int ran_selftest = 0;

  a->imu_st = mpu6050_read(&a->imu, &a->raw);
  a->fails = a->imu_st == ST_OK ? 0 : a->fails + 1;
  if (a->imu_st == ST_OK) {
    int32_t ax = mpu6050_accel_mg(a->raw.ax), ay = mpu6050_accel_mg(a->raw.ay), az = mpu6050_accel_mg(a->raw.az);
    a->pitch = teleop_atan2_deg(ax, az);
    a->roll = teleop_atan2_deg(ay, az);
  }
  uint16_t pot = a->b->adc_pot();
  if (pot != ADC_ERROR)
    a->dz = teleop_deadzone_deg(pot);

  if (a->fails >= APP_IMU_FAIL_MAX) {
    servo_set_deg(&a->pan, 0);
    servo_set_deg(&a->tilt, 0);
  } else {
    servo_set_deg(&a->pan, teleop_follow(a->pan.deg, a->roll, a->dz));
    servo_set_deg(&a->tilt, teleop_follow(a->tilt.deg, a->pitch, a->dz));
  }

  int btn = a->b->button();
  if (btn && !a->btn_prev && now - a->btn_t > APP_DEBOUNCE_MS) {
    a->btn_t = now;
    selftest_run(a);
    ran_selftest = 1;
  }
  a->btn_prev = btn;

  if (++a->steps % APP_LOG_EVERY == 0) {
    a->b->led((int)(a->steps / APP_LOG_EVERY) & 1);
    printf("T %lu imu=%s acc_raw=%d,%d,%d pitch=%d roll=%d dz=%d pan_us=%u tilt_us=%u\r\n", (unsigned long)now,
           status_str(a->imu_st), a->raw.ax, a->raw.ay, a->raw.az, a->pitch, a->roll, a->dz, servo_get_us(&a->pan),
           servo_get_us(&a->tilt));
  }
  return ran_selftest;
}

/* GCOVR_EXCL_START нескінченний цикл, перевіряється в Wokwi */
void app_main(void)
{
  static app_t a;
  app_init(&a, board_init());
  printf("\r\nMotion-Mirroring Teleoperator | NUCLEO-C031C6\r\n");
  selftest_run(&a);

  uint32_t next = a.b->millis();
  for (;;) {
    uint32_t now = a.b->millis();
    if ((int32_t)(now - next) < 0)
      continue;
    next = app_step(&a, now) ? a.b->millis() : next + APP_PERIOD_MS;
  }
}
/* GCOVR_EXCL_STOP */
