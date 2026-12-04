#ifndef SELFTEST_H
#define SELFTEST_H

#include "app.h"

#define SELFTEST_SD_LBA  1000
#define SELFTEST_BAD_I2C 0x3D

typedef struct {
  int pass, fail;
} selftest_result_t;

void selftest_frame_page(uint8_t page, uint8_t out[SSD1306_W]);
int selftest_accel_plausible(int32_t norm_mg);
selftest_result_t selftest_run(app_t *a);

#endif
