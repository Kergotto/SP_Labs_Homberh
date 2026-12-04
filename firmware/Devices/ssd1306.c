#include <string.h>
#include "ssd1306.h"

#define CTRL_CMD  0x00
#define CTRL_DATA 0x40

const uint8_t ssd1306_init_seq[] = {
  0xAE,       /* display off */
  0xD5, 0x80, /* частота тактового генератора */
  0xA8, 0x3F, /* multiplex 64 */
  0xD3, 0x00, /* display offset */
  0x40,       /* start line 0 */
  0x8D, 0x14, /* charge pump on */
  0x20, 0x02, /* page addressing */
  0xA1,       /* segment remap */
  0xC8,       /* COM scan dec */
  0xDA, 0x12, /* COM pins */
  0x81, 0xCF, /* contrast */
  0xD9, 0xF1, /* pre-charge */
  0xDB, 0x40, /* VCOMH */
  0xA4,       /* вивід з RAM */
  0xA6,       /* normal */
  0xAF,       /* display on */
};
const uint16_t ssd1306_init_len = sizeof ssd1306_init_seq;

status_t ssd1306_cmd(const ssd1306_t *d, const uint8_t *cmd, uint16_t n)
{
  uint8_t b[32];
  if (n > sizeof b - 1)
    return ST_BUS;
  b[0] = CTRL_CMD;
  memcpy(b + 1, cmd, n);
  return d->bus->write(d->bus->ctx, d->addr, b, n + 1);
}

status_t ssd1306_init(const ssd1306_t *d)
{
  return ssd1306_cmd(d, ssd1306_init_seq, ssd1306_init_len);
}

/* дані сторінки окремими транзакціями по SSD1306_CHUNK байтів: між ними шину може взяти IMU */
status_t ssd1306_page(const ssd1306_t *d, uint8_t page, const uint8_t cols[SSD1306_W])
{
  uint8_t b[SSD1306_CHUNK + 1];
  uint8_t pos[] = {(uint8_t)(0xB0 | (page & 7)), 0x00, 0x10};
  status_t s = ssd1306_cmd(d, pos, sizeof pos);
  b[0] = CTRL_DATA;
  for (uint8_t i = 0; s == ST_OK && i < SSD1306_W; i += SSD1306_CHUNK) {
    memcpy(b + 1, cols + i, SSD1306_CHUNK);
    s = d->bus->write(d->bus->ctx, d->addr, b, sizeof b);
  }
  return s;
}
