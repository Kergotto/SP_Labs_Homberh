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
  fb.led_toggles += fb.led != on;
  fb.led = on;
}

/* кожен виклик – +1 мс, щоб очікування в самотесті завершувалися */
static uint32_t millis(void)
{
  return fb.ms++;
}

static uint32_t micros(void)
{
  return fb.cyc / 48;
}

static void write(const char *s, uint32_t n)
{
  if (fb.out_n + n < FAKE_OUT) {
    memcpy(fb.out + fb.out_n, s, n);
    fb.out_n += n;
    fb.out[fb.out_n] = 0;
  }
}

static uint32_t cycles(void)
{
  return fb.cyc;
}

static void probe(int id, int on)
{
  fb.probe_rises[id] += on && !fb.probe[id];
  fb.probe[id] = on;
}

static int btn_take(uint32_t *t, uint32_t *gap)
{
  int p = fb.btn_pending;
  *t = fb.btn_t;
  *gap = fb.btn_gap;
  fb.btn_pending = 0;
  return p;
}

static int rx_take(uint8_t *c, uint32_t *t)
{
  if (!fb.rx || !fb.rx[fb.rx_pos])
    return 0;
  *c = (uint8_t)fb.rx[fb.rx_pos++];
  *t = fb.cyc;
  fb.cnt.rx_bytes++;
  return 1;
}

static void counters(board_counters_t *c)
{
  *c = fb.cnt;
}

static void mem(board_mem_t *m)
{
  *m = (board_mem_t){900, 2048, 0, 0};
}

static void fault_sd_reset(void)
{
  fb.sd_reset_armed = 1;
}

static void crit(int on)
{
  fb.crit += on ? 1 : -1;
}

board_t fake_board = {
  .i2c = {i2c_w, i2c_r, 0},
  .pwm_pan = {pwm_set, pwm_get, (void *)0},
  .pwm_tilt = {pwm_set, pwm_get, (void *)1},
  .adc_pot = adc,
  .button = button,
  .led = led,
  .millis = millis,
  .micros = micros,
  .write = write,
  .cycles = cycles,
  .probe = probe,
  .btn_take = btn_take,
  .rx_take = rx_take,
  .counters = counters,
  .mem = mem,
  .fault_sd_reset = fault_sd_reset,
  .crit = crit,
  .sysclk_hz = 48000000,
};

static void put16(int reg, int16_t v)
{
  fb.mpu_regs[reg] = (uint8_t)((uint16_t)v >> 8);
  fb.mpu_regs[reg + 1] = (uint8_t)v;
}

void fake_board_accel(int16_t ax, int16_t ay, int16_t az)
{
  put16(0x3B, ax);
  put16(0x3D, ay);
  put16(0x3F, az);
}

void fake_board_gyro(int16_t gx, int16_t gy, int16_t gz)
{
  put16(0x43, gx);
  put16(0x45, gy);
  put16(0x47, gz);
}

void fake_board_out_clear(void)
{
  fb.out_n = 0;
  fb.out[0] = 0;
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
