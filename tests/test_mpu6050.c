#include "unity.h"
#include "mock_i2c.h"
#include "mpu6050.h"

static const mpu6050_t imu = {&mock_i2c, MPU6050_ADDR};

/* 14 байтів з декодованого запису I2C (docs/captures/i2c_mpu6050_burst_read.txt),
   UART у той самий момент: acc_mg=0,0,1000 temp_c=24.01 */
static const uint8_t captured[14] = {0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0xEF,
                                     0x5C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

static void expect_reg_write(uint8_t reg, uint8_t val)
{
  uint8_t b[2] = {reg, val};
  mock_i2c_expect_write(MPU6050_ADDR, b, 2, ST_OK);
}

static void test_init_reads_id_then_configures(void)
{
  uint8_t reg = MPU_WHO_AM_I, id = 0x68, who = 0;
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_OK);
  mock_i2c_expect_read(MPU6050_ADDR, &id, 1, ST_OK);
  expect_reg_write(MPU_PWR_MGMT_1, 0x01);
  expect_reg_write(MPU_SMPLRT_DIV, 9);
  expect_reg_write(MPU_CONFIG, 0x03);
  expect_reg_write(MPU_GYRO_CONFIG, 0x00);
  expect_reg_write(MPU_ACCEL_CONFIG, 0x00);
  TEST_ASSERT_EQUAL(ST_OK, mpu6050_init(&imu, &who));
  TEST_ASSERT_EQUAL_HEX8(0x68, who);
  mock_i2c_verify();
}

static void test_init_wrong_id_stops_before_config(void)
{
  uint8_t reg = MPU_WHO_AM_I, id = 0x70, who = 0;
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_OK);
  mock_i2c_expect_read(MPU6050_ADDR, &id, 1, ST_OK);
  TEST_ASSERT_EQUAL(ST_ID, mpu6050_init(&imu, &who));
  TEST_ASSERT_EQUAL_HEX8(0x70, who);
  mock_i2c_verify();
}

static void test_init_nack_on_address(void)
{
  uint8_t reg = MPU_WHO_AM_I, who = 0;
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_NACK);
  TEST_ASSERT_EQUAL(ST_NACK, mpu6050_init(&imu, &who));
  mock_i2c_verify();
}

static void test_init_config_write_error_propagates(void)
{
  uint8_t reg = MPU_WHO_AM_I, id = 0x68, who = 0, b[2] = {MPU_PWR_MGMT_1, 0x01};
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_OK);
  mock_i2c_expect_read(MPU6050_ADDR, &id, 1, ST_OK);
  mock_i2c_expect_write(MPU6050_ADDR, b, 2, ST_TIMEOUT);
  TEST_ASSERT_EQUAL(ST_TIMEOUT, mpu6050_init(&imu, &who));
  mock_i2c_verify();
}

static void test_read_timeout_on_data_phase(void)
{
  uint8_t reg = MPU_ACCEL_XOUT_H, zero[14] = {0};
  mpu6050_raw_t r = {1, 2, 3, 4, 5, 6, 7};
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_OK);
  mock_i2c_expect_read(MPU6050_ADDR, zero, 14, ST_TIMEOUT);
  TEST_ASSERT_EQUAL(ST_TIMEOUT, mpu6050_read(&imu, &r));
  TEST_ASSERT_EQUAL_INT16(1, r.ax);
  mock_i2c_verify();
}

static void test_burst_read_with_captured_bytes(void)
{
  uint8_t reg = MPU_ACCEL_XOUT_H;
  mpu6050_raw_t r;
  mock_i2c_expect_write(MPU6050_ADDR, &reg, 1, ST_OK);
  mock_i2c_expect_read(MPU6050_ADDR, captured, 14, ST_OK);
  TEST_ASSERT_EQUAL(ST_OK, mpu6050_read(&imu, &r));
  TEST_ASSERT_EQUAL_INT16(0, r.ax);
  TEST_ASSERT_EQUAL_INT16(16384, r.az);
  TEST_ASSERT_EQUAL_INT16(-4260, r.temp);
  TEST_ASSERT_EQUAL_INT32(1000, mpu6050_accel_mg(r.az));
  TEST_ASSERT_EQUAL_INT32(2401, mpu6050_temp_centi(r.temp));
  mock_i2c_verify();
}

static void test_parse_signed_big_endian(void)
{
  const uint8_t b[14] = {0x80, 0x00, 0x7F, 0xFF, 0xFF, 0xFF, 0, 0, 0x00, 0x83, 0xFF, 0x7D, 0, 0};
  mpu6050_raw_t r;
  mpu6050_parse(b, &r);
  TEST_ASSERT_EQUAL_INT16(-32768, r.ax);
  TEST_ASSERT_EQUAL_INT16(32767, r.ay);
  TEST_ASSERT_EQUAL_INT16(-1, r.az);
  TEST_ASSERT_EQUAL_INT16(131, r.gx);
  TEST_ASSERT_EQUAL_INT16(-131, r.gy);
}

static void test_accel_scale_2g(void)
{
  TEST_ASSERT_EQUAL_INT32(1000, mpu6050_accel_mg(16384));
  TEST_ASSERT_EQUAL_INT32(-1000, mpu6050_accel_mg(-16384));
  TEST_ASSERT_EQUAL_INT32(500, mpu6050_accel_mg(8192));
  TEST_ASSERT_EQUAL_INT32(-2000, mpu6050_accel_mg(-32768));
}

/* RM-MPU-6000A, 4.18: T = TEMP_OUT / 340 + 36.53 */
static void test_temperature_formula_from_register_map(void)
{
  TEST_ASSERT_EQUAL_INT32(3653, mpu6050_temp_centi(0));
  TEST_ASSERT_EQUAL_INT32(3753, mpu6050_temp_centi(340));
  TEST_ASSERT_EQUAL_INT32(3553, mpu6050_temp_centi(-340));
}

static void test_gyro_scale_250dps(void)
{
  TEST_ASSERT_EQUAL_INT32(1000, mpu6050_gyro_mdps(131));
  TEST_ASSERT_EQUAL_INT32(-250137, mpu6050_gyro_mdps(-32768));
}

void run_mpu6050(void)
{
  RUN_TEST(test_init_reads_id_then_configures);
  RUN_TEST(test_init_wrong_id_stops_before_config);
  RUN_TEST(test_init_nack_on_address);
  RUN_TEST(test_init_config_write_error_propagates);
  RUN_TEST(test_read_timeout_on_data_phase);
  RUN_TEST(test_burst_read_with_captured_bytes);
  RUN_TEST(test_parse_signed_big_endian);
  RUN_TEST(test_accel_scale_2g);
  RUN_TEST(test_temperature_formula_from_register_map);
  RUN_TEST(test_gyro_scale_250dps);
}
