#include "unity.h"
#include "mock_i2c.h"

void run_mpu6050(void);
void run_ssd1306(void);
void run_sdcard(void);
void run_teleop(void);
void run_app(void);
void run_loop(void);

void setUp(void)
{
  mock_i2c_reset();
}

void tearDown(void)
{
}

int main(void)
{
  UNITY_BEGIN();
  run_mpu6050();
  run_ssd1306();
  run_sdcard();
  run_teleop();
  run_app();
  run_loop();
  return UNITY_END();
}
