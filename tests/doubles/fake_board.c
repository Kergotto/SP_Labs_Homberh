#include <string.h>
#include "fake_board.h"
#include "fake_sd.h"
#include "mpu6050.h"
#include "ssd1306.h"

fake_board_t fb;

static status_t i2c_w(void *ctx, uint8_t addr, const uint8_t *d, uint16_t n)
{
  (void)ctx;
  if (addr == MPU6050_ADDR && fb.mpu_present) {
    if (n >= 1)
      fb.mpu_ptr = d[0] & 0x7F;
    for (uint16_t i = 1; i < n; i++)
      fb.mpu_regs[(fb.mpu_ptr + i - 1) & 0x7F] = d[i];
    return ST_OK;
  }
  if (addr == SSD1306_ADDR && fb.oled_present) {
    fb.oled_bytes += n;
    return ST_OK;
  }
  return ST_NACK;
}

static status_t i2c_r(void *ctx, uint8_t addr, uint8_t *d, uint16_t n)
{
  (void)ctx;
  if (addr != MPU6050_ADDR || !fb.mpu_present)
    return ST_NACK;
  if (fb.mpu_fail_reads > 0) {
    fb.mpu_fail_reads--;
    return ST_NACK;
  }
  fb.mpu_reads++;
  for (uint16_t i = 0; i < n; i++)
    d[i] = fb.mpu_regs[(fb.mpu_ptr + i) & 0x7F];
  return ST_OK;
}

static void pwm_set(void *ctx, uint16_t us)
{
  fb.pwm[(int)(long)ctx] = us;
}

static uint16_t pwm_get(void *ctx)
{
  return fb.pwm[(int)(long)ctx];
}

static uint16_t adc(void)
{
  return fb.adc;
}

static int button(void)
{
  return fb.button;
}

static void led(int on)
{
  fb.led = on;
}

/* кожен виклик – +1 мс, щоб очікування в самотесті завершувалися */
static uint32_t millis(void)
{
  return fb.ms++;
}

board_t fake_board = {
  .i2c = {i2c_w, i2c_r, 0},
  .pwm_pan = {pwm_set, pwm_get, (void *)0},
  .pwm_tilt = {pwm_set, pwm_get, (void *)1},
  .adc_pot = adc,
  .button = button,
  .led = led,
  .millis = millis,
  .sysclk_hz = 48000000,
};

void fake_board_accel(int16_t ax, int16_t ay, int16_t az)
{
  int16_t v[3] = {ax, ay, az};
  for (int i = 0; i < 3; i++) {
    fb.mpu_regs[0x3B + 2 * i] = (uint8_t)((uint16_t)v[i] >> 8);
    fb.mpu_regs[0x3C + 2 * i] = (uint8_t)v[i];
  }
}

void fake_board_reset(void)
{
  memset(&fb, 0, sizeof fb);
  fb.mpu_present = fb.oled_present = 1;
  fb.mpu_regs[MPU_WHO_AM_I] = MPU6050_WHO_AM_I_VAL;
  fb.mpu_regs[MPU_PWR_MGMT_1] = 0x40;
  fake_board_accel(0, 0, 16384);
  fb.mpu_regs[0x41] = 0xEF;   /* TEMP = −4260 → 24.01 °C */
  fb.mpu_regs[0x42] = 0x5C;
  fb.adc = 1201;
  fake_sd_reset();
  fake_board.spi = fake_sd_bus;
}

const board_t *board_init(void)
{
  return &fake_board;
}
