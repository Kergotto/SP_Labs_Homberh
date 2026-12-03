#ifndef SDCARD_H
#define SDCARD_H

#include "bus.h"

#define SD_BLOCK 512

typedef struct {
  const spi_bus_t *bus;
  uint8_t v2;   /* відповів на CMD8 */
  uint8_t hc;   /* OCR.CCS: адресація блоками */
  uint32_t ocr;
} sdcard_t;

uint8_t sd_crc7(const uint8_t *d, uint8_t n);
status_t sd_command(sdcard_t *c, uint8_t idx, uint32_t arg, uint8_t *r1, uint8_t *extra, uint8_t n_extra);
status_t sd_init(sdcard_t *c);
status_t sd_write_block(sdcard_t *c, uint32_t lba, const uint8_t *buf);
status_t sd_read_block(sdcard_t *c, uint32_t lba, uint8_t *buf);

#endif
