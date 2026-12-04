#include "mpu6050.h"

/* адреса регістра і дані – окремими транзакціями зі STOP, без повторного START */
status_t mpu6050_read_regs(const mpu6050_t *d, uint8_t reg, uint8_t *buf, uint16_t n)
{
  status_t s = d->bus->write(d->bus->ctx, d->addr, &reg, 1);
  return s != ST_OK ? s : d->bus->read(d->bus->ctx, d->addr, buf, n);
}

status_t mpu6050_write_reg(const mpu6050_t *d, uint8_t reg, uint8_t val)
{
  uint8_t b[2] = {reg, val};
  return d->bus->write(d->bus->ctx, d->addr, b, 2);
}

status_t mpu6050_init(const mpu6050_t *d, uint8_t *who)
{
  static const uint8_t cfg[][2] = {
    {MPU_PWR_MGMT_1, 0x01},   /* вихід зі сну, тактування від PLL гіроскопа X */
    {MPU_SMPLRT_DIV, 9},      /* 1 кГц / (1 + 9) = 100 Гц */
    {MPU_CONFIG, 0x03},       /* DLPF 44 Гц */
    {MPU_GYRO_CONFIG, 0x00},  /* ±250 °/с */
    {MPU_ACCEL_CONFIG, 0x00}, /* ±2 g */
  };
  status_t s = mpu6050_read_regs(d, MPU_WHO_AM_I, who, 1);
  if (s != ST_OK)
    return s;
  if (*who != MPU6050_WHO_AM_I_VAL)
    return ST_ID;
  for (unsigned i = 0; i < sizeof cfg / sizeof cfg[0]; i++)
    if ((s = mpu6050_write_reg(d, cfg[i][0], cfg[i][1])) != ST_OK)
      return s;
  return ST_OK;
}

static int16_t be16(const uint8_t *b)
{
  return (int16_t)(b[0] << 8 | b[1]);
}

void mpu6050_parse(const uint8_t b[14], mpu6050_raw_t *r)
{
  r->ax = be16(b);
  r->ay = be16(b + 2);
  r->az = be16(b + 4);
  r->temp = be16(b + 6);
  r->gx = be16(b + 8);
  r->gy = be16(b + 10);
  r->gz = be16(b + 12);
}

status_t mpu6050_read(const mpu6050_t *d, mpu6050_raw_t *r)
{
  uint8_t b[14];
  status_t s = mpu6050_read_regs(d, MPU_ACCEL_XOUT_H, b, sizeof b);
  if (s == ST_OK)
    mpu6050_parse(b, r);
  return s;
}

int32_t mpu6050_accel_mg(int16_t raw)
{
  return (int32_t)raw * 1000 / 16384;
}

int32_t mpu6050_temp_centi(int16_t raw)
{
  return (int32_t)raw * 100 / 340 + 3653;
}

int32_t mpu6050_gyro_mdps(int16_t raw)
{
  return (int32_t)raw * 1000 / 131;
}
