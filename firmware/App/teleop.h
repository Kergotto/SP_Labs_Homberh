#ifndef TELEOP_H
#define TELEOP_H

#include <stdint.h>

int16_t teleop_atan2_deg(int32_t y, int32_t x);
uint32_t teleop_isqrt(uint32_t v);
int32_t teleop_norm_mg(int32_t ax, int32_t ay, int32_t az);
int16_t teleop_deadzone_deg(uint16_t pot_raw);
int16_t teleop_follow(int16_t current, int16_t target, int16_t dz);
uint32_t teleop_pot_mv(uint16_t raw);

#endif
