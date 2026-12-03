#include <math.h>
#include "unity.h"
#include "teleop.h"
#include "servo.h"

static void test_atan2_known_angles(void)
{
  TEST_ASSERT_EQUAL_INT16(0, teleop_atan2_deg(0, 1000));
  TEST_ASSERT_EQUAL_INT16(30, teleop_atan2_deg(500, 866));
  TEST_ASSERT_EQUAL_INT16(-30, teleop_atan2_deg(-500, 866));
  TEST_ASSERT_EQUAL_INT16(45, teleop_atan2_deg(707, 707));
  TEST_ASSERT_EQUAL_INT16(90, teleop_atan2_deg(1000, 0));
  TEST_ASSERT_EQUAL_INT16(-90, teleop_atan2_deg(-1000, 0));
  TEST_ASSERT_EQUAL_INT16(180, teleop_atan2_deg(0, -1000));
  TEST_ASSERT_EQUAL_INT16(0, teleop_atan2_deg(0, 0));
  TEST_ASSERT_EQUAL_INT16(45, teleop_atan2_deg(200000, 200000));
}

/* PRD FR-02: похибка в статиці ≤ 2° */
static void test_atan2_error_below_1_degree(void)
{
  double worst = 0;
  for (int y = -2000; y <= 2000; y += 37)
    for (int x = -2000; x <= 2000; x += 41) {
      double e = fabs(teleop_atan2_deg(y, x) - atan2(y, x) * 180.0 / M_PI);
      if (e > 180)
        e = 360 - e;
      if (e > worst)
        worst = e;
    }
  TEST_ASSERT_TRUE(worst < 1.0);
}

static void test_isqrt_and_norm(void)
{
  TEST_ASSERT_EQUAL_UINT32(0, teleop_isqrt(0));
  TEST_ASSERT_EQUAL_UINT32(3, teleop_isqrt(15));
  TEST_ASSERT_EQUAL_UINT32(4, teleop_isqrt(16));
  TEST_ASSERT_EQUAL_UINT32(1000, teleop_isqrt(1000000));
  TEST_ASSERT_EQUAL_UINT32(65535, teleop_isqrt(0xFFFFFFFFu));
  TEST_ASSERT_EQUAL_INT32(1000, teleop_norm_mg(0, 0, 1000));
  TEST_ASSERT_EQUAL_INT32(1000, teleop_norm_mg(600, 0, -800));
}

static void test_deadzone_from_pot(void)
{
  TEST_ASSERT_EQUAL_INT16(0, teleop_deadzone_deg(0));
  TEST_ASSERT_EQUAL_INT16(3, teleop_deadzone_deg(1201));
  TEST_ASSERT_EQUAL_INT16(5, teleop_deadzone_deg(2048));
  TEST_ASSERT_EQUAL_INT16(10, teleop_deadzone_deg(4095));
  TEST_ASSERT_EQUAL_INT16(10, teleop_deadzone_deg(65535));
}

/* PRD FR-04: зміна, менша за мертву зону, не відпрацьовується */
static void test_follow_respects_deadzone(void)
{
  TEST_ASSERT_EQUAL_INT16(10, teleop_follow(10, 14, 5));
  TEST_ASSERT_EQUAL_INT16(15, teleop_follow(10, 15, 5));
  TEST_ASSERT_EQUAL_INT16(5, teleop_follow(10, 5, 5));
  TEST_ASSERT_EQUAL_INT16(11, teleop_follow(10, 11, 0));
}

static void test_pot_millivolts(void)
{
  TEST_ASSERT_EQUAL_UINT32(0, teleop_pot_mv(0));
  TEST_ASSERT_EQUAL_UINT32(967, teleop_pot_mv(1201));
  TEST_ASSERT_EQUAL_UINT32(3300, teleop_pot_mv(4095));
}

static uint16_t pwm_us;
static void pwm_set(void *ctx, uint16_t us)
{
  (void)ctx;
  pwm_us = us;
}
static uint16_t pwm_get(void *ctx)
{
  (void)ctx;
  return pwm_us;
}

/* PRD FR-03: 1000–2000 мкс ↔ −90…+90°, 1500 мкс – нуль */
static void test_servo_angle_to_pulse(void)
{
  TEST_ASSERT_EQUAL_UINT16(1000, servo_deg_to_us(-90));
  TEST_ASSERT_EQUAL_UINT16(1500, servo_deg_to_us(0));
  TEST_ASSERT_EQUAL_UINT16(1750, servo_deg_to_us(45));
  TEST_ASSERT_EQUAL_UINT16(2000, servo_deg_to_us(90));
  TEST_ASSERT_EQUAL_UINT16(1000, servo_deg_to_us(-120));
  TEST_ASSERT_EQUAL_UINT16(2000, servo_deg_to_us(200));
}

static void test_servo_writes_pwm(void)
{
  pwm_out_t pwm = {pwm_set, pwm_get, 0};
  servo_t s = {&pwm, 0};
  servo_set_deg(&s, -45);
  TEST_ASSERT_EQUAL_UINT16(1250, pwm_us);
  TEST_ASSERT_EQUAL_INT16(-45, s.deg);
  TEST_ASSERT_EQUAL_UINT16(1250, servo_get_us(&s));
}

void run_teleop(void)
{
  RUN_TEST(test_atan2_known_angles);
  RUN_TEST(test_atan2_error_below_1_degree);
  RUN_TEST(test_isqrt_and_norm);
  RUN_TEST(test_deadzone_from_pot);
  RUN_TEST(test_follow_respects_deadzone);
  RUN_TEST(test_pot_millivolts);
  RUN_TEST(test_servo_angle_to_pulse);
  RUN_TEST(test_servo_writes_pwm);
}
