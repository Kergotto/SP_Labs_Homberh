#ifndef SERVO_H
#define SERVO_H

#include "bus.h"

#define SERVO_MIN_US 1000
#define SERVO_MID_US 1500
#define SERVO_MAX_US 2000

typedef struct {
  const pwm_out_t *pwm;
  int16_t deg;
} servo_t;

uint16_t servo_deg_to_us(int16_t deg);
void servo_set_deg(servo_t *s, int16_t deg);
uint16_t servo_get_us(const servo_t *s);

#endif
