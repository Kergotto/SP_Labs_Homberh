#include "unity.h"
#include "fake_board.h"
#include "fake_sd.h"
#include "app.h"
#include "selftest.h"

static app_t a;

static void start(void)
{
  fake_board_reset();
  app_init(&a, &fake_board);
}

static void test_selftest_all_pass(void)
{
  start();
  selftest_result_t r = selftest_run(&a);
  TEST_ASSERT_EQUAL_INT(0, r.fail);
  TEST_ASSERT_EQUAL_INT(8, r.pass);
  TEST_ASSERT_EQUAL_HEX8(0x01, fb.mpu_regs[MPU_PWR_MGMT_1]);
  TEST_ASSERT_EQUAL_UINT32(26 + 8 * (4 + 129), fb.oled_bytes);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[0]);
}

static void test_selftest_reports_missing_devices(void)
{
  start();
  fb.mpu_present = 0;
  fb.oled_present = 0;
  fake_sd.dead = 1;
  fb.button = 1;
  fb.adc = ADC_ERROR;
  selftest_result_t r = selftest_run(&a);
  TEST_ASSERT_EQUAL_INT(5, r.fail);
  TEST_ASSERT_EQUAL_INT(3, r.pass);
}

static void test_selftest_rejects_implausible_gravity(void)
{
  start();
  fake_board_accel(0, 0, 8192);
  TEST_ASSERT_EQUAL_INT(1, selftest_run(&a).fail);
  TEST_ASSERT_FALSE(selftest_accel_plausible(949));
  TEST_ASSERT_TRUE(selftest_accel_plausible(950));
  TEST_ASSERT_TRUE(selftest_accel_plausible(1050));
  TEST_ASSERT_FALSE(selftest_accel_plausible(1051));
}

static void test_selftest_wrong_who_am_i(void)
{
  start();
  fb.mpu_regs[MPU_WHO_AM_I] = 0x70;
  TEST_ASSERT_EQUAL_INT(1, selftest_run(&a).fail);
}

static void test_oled_frame_pattern(void)
{
  uint8_t c[SSD1306_W];
  selftest_frame_page(0, c);
  TEST_ASSERT_EQUAL_HEX8(0xFF, c[0]);
  TEST_ASSERT_EQUAL_HEX8(0x01, c[1]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, c[127]);
  selftest_frame_page(7, c);
  TEST_ASSERT_EQUAL_HEX8(0x80, c[64]);
  selftest_frame_page(4, c);
  TEST_ASSERT_EQUAL_HEX8(0x01, c[64]);
  selftest_frame_page(2, c);
  TEST_ASSERT_EQUAL_HEX8(0x00, c[64]);
}

/* нахил 30° по X → tilt = +30° → 1666 мкс; зміна на 2° менша за мертву зону 3° */
static void test_step_mirrors_tilt(void)
{
  start();
  fake_board_accel(8192, 0, 14189);
  app_step(&a, 0);
  TEST_ASSERT_EQUAL_INT16(30, a.pitch);
  TEST_ASSERT_EQUAL_INT16(3, a.dz);
  TEST_ASSERT_EQUAL_UINT16(1666, fb.pwm[1]);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[0]);
  fake_board_accel(8600, 0, 13900);
  app_step(&a, 10);
  TEST_ASSERT_EQUAL_INT16(30, a.tilt.deg);
}

/* PRD FR-12: після 3 невдалих читань IMU сервоприводи в центр */
static void test_step_centers_after_three_imu_failures(void)
{
  start();
  fake_board_accel(16384, 0, 0);
  app_step(&a, 0);
  TEST_ASSERT_EQUAL_UINT16(2000, fb.pwm[1]);
  fb.mpu_fail_reads = 3;
  app_step(&a, 10);
  app_step(&a, 20);
  TEST_ASSERT_EQUAL_UINT16(2000, fb.pwm[1]);
  app_step(&a, 30);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[1]);
  app_step(&a, 40);
  TEST_ASSERT_EQUAL_INT(0, a.fails);
}

static void test_step_button_runs_selftest_once(void)
{
  start();
  fb.button = 1;
  TEST_ASSERT_EQUAL_INT(1, app_step(&a, 100));
  TEST_ASSERT_EQUAL_INT(0, app_step(&a, 110));
  fb.button = 0;
  app_step(&a, 120);
  fb.button = 1;
  TEST_ASSERT_EQUAL_INT(0, app_step(&a, 125));
}

static void test_step_logs_and_blinks_every_100(void)
{
  start();
  for (int i = 0; i < APP_LOG_EVERY; i++)
    app_step(&a, (uint32_t)i * 10);
  TEST_ASSERT_EQUAL_INT(1, fb.led);
  TEST_ASSERT_EQUAL_UINT32(APP_LOG_EVERY, a.steps);
}

void run_app(void)
{
  RUN_TEST(test_selftest_all_pass);
  RUN_TEST(test_selftest_reports_missing_devices);
  RUN_TEST(test_selftest_rejects_implausible_gravity);
  RUN_TEST(test_selftest_wrong_who_am_i);
  RUN_TEST(test_oled_frame_pattern);
  RUN_TEST(test_step_mirrors_tilt);
  RUN_TEST(test_step_centers_after_three_imu_failures);
  RUN_TEST(test_step_button_runs_selftest_once);
  RUN_TEST(test_step_logs_and_blinks_every_100);
}
