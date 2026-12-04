#ifndef SSD1306_H
#define SSD1306_H

#include "bus.h"

#define SSD1306_ADDR  0x3C
#define SSD1306_W     128
#define SSD1306_PAGES 8
#define SSD1306_CHUNK 8

typedef struct {
  const i2c_bus_t *bus;
  uint8_t addr;
} ssd1306_t;

extern const uint8_t ssd1306_init_seq[];
extern const uint16_t ssd1306_init_len;

status_t ssd1306_cmd(const ssd1306_t *d, const uint8_t *cmd, uint16_t n);
status_t ssd1306_init(const ssd1306_t *d);
status_t ssd1306_page(const ssd1306_t *d, uint8_t page, const uint8_t cols[SSD1306_W]);

#endif
