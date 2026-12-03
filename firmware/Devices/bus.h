#ifndef BUS_H
#define BUS_H

#include <stdint.h>

typedef enum {
  ST_OK = 0,
  ST_NACK = -1,
  ST_TIMEOUT = -2,
  ST_BUS = -3,
  ST_ID = -4,
  ST_RESP = -5,
  ST_DATA = -6
} status_t;

const char *status_str(status_t s);

/* addr – 7-бітна адреса */
typedef struct {
  status_t (*write)(void *ctx, uint8_t addr, const uint8_t *d, uint16_t n);
  status_t (*read)(void *ctx, uint8_t addr, uint8_t *d, uint16_t n);
  void *ctx;
} i2c_bus_t;

/* tx == NULL – на шину йде 0xFF, rx == NULL – прийняте відкидається */
typedef struct {
  status_t (*xfer)(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n);
  void (*select)(void *ctx, int on);
  void *ctx;
} spi_bus_t;

typedef struct {
  void (*set_us)(void *ctx, uint16_t us);
  uint16_t (*get_us)(void *ctx);
  void *ctx;
} pwm_out_t;

#endif
