#include <string.h>
#include "selftest.h"
#include "fmt.h"
#include "teleop.h"

/* формат рядка: ST <пристрій> <PASS|FAIL> ключ=значення ... */
static void line(selftest_result_t *r, const char *dev, int ok, const char *kv)
{
  out("ST %s %s %s\r\n", dev, ok ? "PASS" : "FAIL", kv);
  if (ok)
    r->pass++;
  else
    r->fail++;
}

static void wait_ms(const board_t *b, uint32_t ms)
{
  uint32_t t0 = b->millis();
  while (b->millis() - t0 < ms) {
  }
}

/* рамка і горизонт посередині */
void selftest_frame_page(uint8_t page, uint8_t out[SSD1306_W])
{
  uint8_t fill = page == 0 ? 0x01 : page == SSD1306_PAGES - 1 ? 0x80 : 0x00;
  if (page == SSD1306_PAGES / 2)
    fill = 0x01;
  memset(out, fill, SSD1306_W);
  out[0] = out[SSD1306_W - 1] = 0xFF;
}

/* у спокої |a| = 1 g ± 5 % */
int selftest_accel_plausible(int32_t norm_mg)
{
  return norm_mg >= 950 && norm_mg <= 1050;
}

static void t_clock(app_t *a, selftest_result_t *r)
{
  char kv[40];
  fmt_sn(kv, sizeof kv, "sysclk_hz=%lu", (unsigned long)a->b->sysclk_hz);
  line(r, "clock", a->b->sysclk_hz == 48000000u, kv);
}

static void t_i2c_nack(app_t *a, selftest_result_t *r)
{
  char kv[40];
  status_t s = a->b->i2c.write(a->b->i2c.ctx, SELFTEST_BAD_I2C, 0, 0);
  fmt_sn(kv, sizeof kv, "addr=0x%02X expect=NACK got=%s", SELFTEST_BAD_I2C, status_str(s));
  line(r, "i2c_nack", s == ST_NACK, kv);
}

static void t_mpu(app_t *a, selftest_result_t *r)
{
  char kv[120];
  uint8_t who = 0;
  mpu6050_raw_t raw = {0};
  status_t s = mpu6050_init(&a->imu, &who);
  if (s == ST_OK)
    s = mpu6050_read(&a->imu, &raw);
  int32_t ax = mpu6050_accel_mg(raw.ax), ay = mpu6050_accel_mg(raw.ay), az = mpu6050_accel_mg(raw.az);
  int32_t n = teleop_norm_mg(ax, ay, az), t = mpu6050_temp_centi(raw.temp);
  fmt_sn(kv, sizeof kv, "who=0x%02X acc_mg=%ld,%ld,%ld norm_mg=%ld temp_c=%ld.%02ld gyro_raw=%d,%d,%d st=%s", who,
           (long)ax, (long)ay, (long)az, (long)n, (long)(t / 100), (long)(t < 0 ? -t : t) % 100, raw.gx, raw.gy,
           raw.gz, status_str(s));
  line(r, "mpu6050", s == ST_OK && selftest_accel_plausible(n) && t > -4000 && t < 8500, kv);
}

static void t_oled(app_t *a, selftest_result_t *r)
{
  char kv[60];
  uint8_t cols[SSD1306_W];
  status_t s = ssd1306_init(&a->oled);
  for (uint8_t p = 0; p < SSD1306_PAGES && s == ST_OK; p++) {
    selftest_frame_page(p, cols);
    s = ssd1306_page(&a->oled, p, cols);
  }
  a->oled_ok = s == ST_OK;
  fmt_sn(kv, sizeof kv, "addr=0x%02X init_bytes=%u pages=%u st=%s", a->oled.addr, ssd1306_init_len,
           SSD1306_PAGES, status_str(s));
  line(r, "ssd1306", s == ST_OK, kv);
}

static void t_sd(app_t *a, selftest_result_t *r)
{
  /* буфери журналу до старту задач вільні */
  uint8_t *wr = (uint8_t *)&a->blk[0], *rd = (uint8_t *)&a->blk[1];
  char kv[100];
  int same = 0;
  for (int i = 0; i < SD_BLOCK; i++)
    wr[i] = (uint8_t)(i * 7 + 3);
  memset(rd, 0, SD_BLOCK);
  status_t s = sd_init(&a->sd);
  if (s == ST_OK)
    s = sd_write_block(&a->sd, SELFTEST_SD_LBA, wr);
  if (s == ST_OK)
    s = sd_read_block(&a->sd, SELFTEST_SD_LBA, rd);
  for (int i = 0; i < SD_BLOCK; i++)
    same += wr[i] == rd[i];
  a->sd_ok = s == ST_OK && same == SD_BLOCK;
  a->sd_st = s;
  fmt_sn(kv, sizeof kv, "v2=%u hc=%u ocr=0x%08lX lba=%u match=%d/%d st=%s", a->sd.v2, a->sd.hc,
           (unsigned long)a->sd.ocr, SELFTEST_SD_LBA, same, SD_BLOCK, status_str(s));
  line(r, "sdcard", a->sd_ok, kv);
}

/* дві різні ширини імпульсу по 3 періоди – для запису аналізатором */
static void t_servo(app_t *a, selftest_result_t *r)
{
  char kv[60];
  servo_set_deg(&a->pan, -90);
  wait_ms(a->b, 60);
  uint16_t lo = servo_get_us(&a->pan);
  servo_set_deg(&a->pan, 90);
  wait_ms(a->b, 60);
  uint16_t hi = servo_get_us(&a->pan);
  servo_set_deg(&a->pan, 0);
  servo_set_deg(&a->tilt, 0);
  uint16_t mid = servo_get_us(&a->tilt);
  fmt_sn(kv, sizeof kv, "pan_us=%u,%u tilt_us=%u", lo, hi, mid);
  line(r, "servo", lo == SERVO_MIN_US && hi == SERVO_MAX_US && mid == SERVO_MID_US, kv);
}

static void t_pot(app_t *a, selftest_result_t *r)
{
  char kv[60];
  uint16_t v = a->b->adc_pot();
  fmt_sn(kv, sizeof kv, "raw=%u mv=%lu deadzone_deg=%d", v, (unsigned long)teleop_pot_mv(v),
           teleop_deadzone_deg(v));
  line(r, "pot", v != ADC_ERROR, kv);
}

static void t_button(app_t *a, selftest_result_t *r)
{
  int p = a->b->button();
  line(r, "button", !p, p ? "level=pressed" : "level=released");
}

selftest_result_t selftest_run(app_t *a)
{
  selftest_result_t r = {0, 0};
  out("SELFTEST BEGIN\r\n");
  static void (*const t[])(app_t *, selftest_result_t *) = {t_clock, t_i2c_nack, t_mpu, t_oled,
                                                           t_sd,    t_servo,    t_pot, t_button};
  for (uint16_t i = 0; i < sizeof t / sizeof t[0]; i++) {
    t[i](a, &r);
    app_evt(a, EVT_ST_ITEM, i);
  }
  out("SELFTEST END fail=%d pass=%d\r\n", r.fail, r.pass);
  return r;
}
