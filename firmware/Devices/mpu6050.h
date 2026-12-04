#ifndef MPU6050_H
#define MPU6050_H

#include "bus.h"

#define MPU6050_ADDR         0x68
#define MPU6050_WHO_AM_I_VAL 0x68

enum {
  MPU_SMPLRT_DIV = 0x19,
  MPU_CONFIG = 0x1A,
  MPU_GYRO_CONFIG = 0x1B,
  MPU_ACCEL_CONFIG = 0x1C,
  MPU_ACCEL_XOUT_H = 0x3B,
  MPU_PWR_MGMT_1 = 0x6B,
  MPU_WHO_AM_I = 0x75
};

typedef struct {
  const i2c_bus_t *bus;
  uint8_t addr;
} mpu6050_t;

typedef struct {
  int16_t ax, ay, az, temp, gx, gy, gz;
} mpu6050_raw_t;

status_t mpu6050_read_regs(const mpu6050_t *d, uint8_t reg, uint8_t *buf, uint16_t n);
status_t mpu6050_write_reg(const mpu6050_t *d, uint8_t reg, uint8_t val);
status_t mpu6050_init(const mpu6050_t *d, uint8_t *who);
status_t mpu6050_read(const mpu6050_t *d, mpu6050_raw_t *r);
void mpu6050_parse(const uint8_t b[14], mpu6050_raw_t *r);

int32_t mpu6050_accel_mg(int16_t raw);
int32_t mpu6050_temp_centi(int16_t raw);
int32_t mpu6050_gyro_mdps(int16_t raw);

#endif
