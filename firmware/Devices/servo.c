#include "servo.h"

/* −90…+90° → 1000…2000 мкс, 1500 мкс – центр */
uint16_t servo_deg_to_us(int16_t deg)
{
  if (deg < -90)
    deg = -90;
  if (deg > 90)
    deg = 90;
  return (uint16_t)(SERVO_MID_US + deg * (SERVO_MAX_US - SERVO_MIN_US) / 180);
}

void servo_set_deg(servo_t *s, int16_t deg)
{
  s->deg = deg;
  s->pwm->set_us(s->pwm->ctx, servo_deg_to_us(deg));
}

uint16_t servo_get_us(const servo_t *s)
{
  return s->pwm->get_us(s->pwm->ctx);
}
