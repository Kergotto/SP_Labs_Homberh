#include "teleop.h"

#define Q15 32768

/* atan(t) у градусах Q15, t = 0…1 у Q15: 45t − t(t − 1)(14.02 + 3.79t), похибка < 0.1° */
static int32_t atan_q15(uint32_t t)
{
  int32_t tt = (int32_t)t;
  int32_t k = 1402 + (int32_t)((379 * t) >> 15);
  int32_t p = (tt * (tt - Q15)) >> 15;
  return 45 * tt - p * k / 100;
}

/* без float: Cortex-M0+ не має FPU, програмна арифметика займає ~3 КБ flash; результат – градуси Q15 */
static int32_t atan2_q15(int32_t y, int32_t x)
{
  uint32_t ax = (uint32_t)(x < 0 ? -x : x), ay = (uint32_t)(y < 0 ? -y : y);
  int32_t r;
  if (!ax && !ay)
    return 0;
  while (ax > 0xFFFF || ay > 0xFFFF) {
    ax >>= 1;
    ay >>= 1;
  }
  if (ax >= ay)
    r = atan_q15(ay * Q15 / ax);
  else
    r = 90 * Q15 - atan_q15(ax * Q15 / ay);
  if (x < 0)
    r = 180 * Q15 - r;
  return y < 0 ? -r : r;
}

int16_t teleop_atan2_deg(int32_t y, int32_t x)
{
  int32_t r = atan2_q15(y, x), d = ((r < 0 ? -r : r) + Q15 / 2) >> 15;
  return (int16_t)(r < 0 ? -d : d);
}

/* 1000/32768 = 125/4096: без переповнення int32 до ±180° */
int32_t teleop_atan2_mdeg(int32_t y, int32_t x)
{
  int32_t r = atan2_q15(y, x), d = ((r < 0 ? -r : r) * 125 + 2048) >> 12;
  return r < 0 ? -d : d;
}

/* комплементарний фільтр у 0.001°: при кроці 2 % помилки залишок округлення < 0.05°;
   0.01°/с × 0.1 мс / 1000 = 0.001° без int64 */
int32_t teleop_comp_mdeg(int32_t prev, int32_t rate_mdps, uint32_t dt_us, int32_t acc_mdeg)
{
  if (dt_us > TELEOP_DT_MAX_US)
    dt_us = TELEOP_DT_MAX_US;
  int32_t p = rate_mdps / 10 * (int32_t)(dt_us / 100);
  int32_t gyro = prev + (p + (p < 0 ? -500 : 500)) / 1000;
  return (TELEOP_ALPHA * gyro + (100 - TELEOP_ALPHA) * acc_mdeg) / 100;
}

uint32_t teleop_isqrt(uint32_t v)
{
  uint32_t r = 0, b = 1u << 30;
  while (b > v)
    b >>= 2;
  while (b) {
    if (v >= r + b) {
      v -= r + b;
      r = (r >> 1) + b;
    } else {
      r >>= 1;
    }
    b >>= 2;
  }
  return r;
}

int32_t teleop_norm_mg(int32_t ax, int32_t ay, int32_t az)
{
  return (int32_t)teleop_isqrt((uint32_t)(ax * ax + ay * ay + az * az));
}

/* потенціометр 0…4095 → мертва зона 0…10° */
int16_t teleop_deadzone_deg(uint16_t pot_raw)
{
  if (pot_raw > 4095)
    pot_raw = 4095;
  return (int16_t)((pot_raw * 10u + 2047) / 4095);
}

int16_t teleop_follow(int16_t current, int16_t target, int16_t dz)
{
  int16_t d = (int16_t)(target - current);
  return (d >= dz || d <= -dz) ? target : current;
}

uint32_t teleop_pot_mv(uint16_t raw)
{
  return (uint32_t)raw * 3300u / 4095u;
}
