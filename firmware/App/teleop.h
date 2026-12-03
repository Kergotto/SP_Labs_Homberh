#ifndef TELEOP_H
#define TELEOP_H

#include <stdint.h>

#define TELEOP_ALPHA     98
#define TELEOP_DT_MAX_US 100000

int16_t teleop_atan2_deg(int32_t y, int32_t x);
int32_t teleop_atan2_mdeg(int32_t y, int32_t x);
int32_t teleop_comp_mdeg(int32_t prev, int32_t rate_mdps, uint32_t dt_us, int32_t acc_mdeg);
uint32_t teleop_isqrt(uint32_t v);
int32_t teleop_norm_mg(int32_t ax, int32_t ay, int32_t az);
int16_t teleop_deadzone_deg(uint16_t pot_raw);
int16_t teleop_follow(int16_t current, int16_t target, int16_t dz);
uint32_t teleop_pot_mv(uint16_t raw);

#endif
