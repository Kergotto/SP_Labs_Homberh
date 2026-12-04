#include "sdcard.h"

#define R1_IDLE        0x01
#define R1_ILLEGAL     0x04
#define TOKEN_START    0xFE
#define ACMD41_TRIES   200
#define BUSY_TRIES     20000

/* SD PLS 4.5: G(x) = x^7 + x^3 + 1; повертає байт CRC з кінцевим бітом 1 */
uint8_t sd_crc7(const uint8_t *d, uint8_t n)
{
  uint8_t crc = 0;
  for (uint8_t i = 0; i < n; i++)
    for (int b = 7; b >= 0; b--) {
      uint8_t in = ((d[i] >> b) & 1) ^ (crc >> 6);
      crc = (uint8_t)((crc << 1) & 0x7F);
      if (in)
        crc ^= 0x09;
    }
  return (uint8_t)(crc << 1 | 1);
}

static status_t xfer(sdcard_t *c, const uint8_t *tx, uint8_t *rx, uint16_t n)
{
  return c->bus->xfer(c->bus->ctx, tx, rx, n);
}

static uint8_t rx_byte(sdcard_t *c, status_t *s)
{
  uint8_t b = 0xFF;
  *s = xfer(c, 0, &b, 1);
  return b;
}

static void deselect(sdcard_t *c)
{
  c->bus->select(c->bus->ctx, 0);
  xfer(c, 0, 0, 1);
}

static status_t send_cmd(sdcard_t *c, uint8_t idx, uint32_t arg, uint8_t *r1)
{
  uint8_t f[6] = {(uint8_t)(0x40 | idx), (uint8_t)(arg >> 24), (uint8_t)(arg >> 16),
                  (uint8_t)(arg >> 8), (uint8_t)arg, 0};
  status_t s;
  f[5] = sd_crc7(f, 5);
  if ((s = xfer(c, f, 0, sizeof f)) != ST_OK)
    return s;
  /* NCR: відповідь через 1–8 байтів */
  for (int i = 0; i < 8; i++) {
    *r1 = rx_byte(c, &s);
    if (s != ST_OK || !(*r1 & 0x80))
      return s;
  }
  return ST_TIMEOUT;
}

/* одна команда з утриманим CS: кадр, R1 і n_extra байтів (R3/R7) */
status_t sd_command(sdcard_t *c, uint8_t idx, uint32_t arg, uint8_t *r1, uint8_t *extra, uint8_t n_extra)
{
  c->bus->select(c->bus->ctx, 1);
  status_t s = send_cmd(c, idx, arg, r1);
  if (s == ST_OK && n_extra)
    s = xfer(c, 0, extra, n_extra);
  deselect(c);
  return s;
}

status_t sd_init(sdcard_t *c)
{
  uint8_t r1, r[4];
  status_t s;

  c->v2 = c->hc = 0;
  c->ocr = 0;
  c->bus->select(c->bus->ctx, 0);
  if ((s = xfer(c, 0, 0, 10)) != ST_OK)   /* ≥ 74 такти при CS = 1 */
    return s;

  if ((s = sd_command(c, 0, 0, &r1, 0, 0)) != ST_OK || r1 != R1_IDLE) {
    /* MCU скинуто посеред CMD24, а карту ні: вона ще приймає дані – дотактувати блок, CRC і busy */
    c->bus->select(c->bus->ctx, 1);
    if ((s = xfer(c, 0, 0, SD_BLOCK + 2 + 8)) != ST_OK) {
      deselect(c);
      return s;
    }
    for (int i = 0; i < BUSY_TRIES && rx_byte(c, &s) != 0xFF && s == ST_OK; i++) {
    }
    deselect(c);
    if ((s = sd_command(c, 0, 0, &r1, 0, 0)) != ST_OK)
      return s;
    if (r1 != R1_IDLE)
      return ST_RESP;
  }

  if ((s = sd_command(c, 8, 0x1AA, &r1, r, 4)) != ST_OK)
    return s;
  if (!(r1 & R1_ILLEGAL)) {
    if (r1 != R1_IDLE || (r[2] & 0x0F) != 0x01 || r[3] != 0xAA)
      return ST_RESP;
    c->v2 = 1;
  }

  for (int i = 0;; i++) {
    if (i == ACMD41_TRIES)
      return ST_TIMEOUT;
    if ((s = sd_command(c, 55, 0, &r1, 0, 0)) != ST_OK)
      return s;
    if ((s = sd_command(c, 41, c->v2 ? 0x40000000u : 0, &r1, 0, 0)) != ST_OK)
      return s;
    if (r1 == 0)
      break;
    if (r1 != R1_IDLE)
      return ST_RESP;
  }

  if (c->v2) {
    if ((s = sd_command(c, 58, 0, &r1, r, 4)) != ST_OK)
      return s;
    if (r1 != 0)
      return ST_RESP;
    c->ocr = (uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3];
    c->hc = (c->ocr >> 30) & 1;
  }
  if (!c->hc) {
    if ((s = sd_command(c, 16, SD_BLOCK, &r1, 0, 0)) != ST_OK)
      return s;
    if (r1 != 0)
      return ST_RESP;
  }
  return ST_OK;
}

static uint32_t block_addr(const sdcard_t *c, uint32_t lba)
{
  return c->hc ? lba : lba * SD_BLOCK;
}

status_t sd_write_block(sdcard_t *c, uint32_t lba, const uint8_t *buf)
{
  static const uint8_t token = TOKEN_START, crc[2] = {0xFF, 0xFF};
  uint8_t r1, resp;
  status_t s;

  c->bus->select(c->bus->ctx, 1);
  s = send_cmd(c, 24, block_addr(c, lba), &r1);
  if (s == ST_OK && r1 != 0)
    s = ST_RESP;
  if (s == ST_OK)
    s = xfer(c, 0, 0, 1);
  if (s == ST_OK)
    s = xfer(c, &token, 0, 1);
  if (s == ST_OK)
    s = xfer(c, buf, 0, SD_BLOCK);
  if (s == ST_OK)
    s = xfer(c, crc, 0, 2);
  if (s == ST_OK) {
    resp = rx_byte(c, &s);
    if (s == ST_OK && (resp & 0x1F) != 0x05)
      s = ST_DATA;
  }
  /* карта тримає DO = 0, поки програмує блок */
  for (int i = 0; s == ST_OK; i++) {
    if (rx_byte(c, &s) == 0xFF)
      break;
    if (i == BUSY_TRIES)
      s = ST_TIMEOUT;
  }
  deselect(c);
  return s;
}

status_t sd_read_block(sdcard_t *c, uint32_t lba, uint8_t *buf)
{
  uint8_t r1, t = 0xFF;
  status_t s;

  c->bus->select(c->bus->ctx, 1);
  s = send_cmd(c, 17, block_addr(c, lba), &r1);
  if (s == ST_OK && r1 != 0)
    s = ST_RESP;
  for (int i = 0; s == ST_OK; i++) {
    t = rx_byte(c, &s);
    if (t != 0xFF)
      break;
    if (i == BUSY_TRIES)
      s = ST_TIMEOUT;
  }
  if (s == ST_OK && t != TOKEN_START)
    s = ST_DATA;
  if (s == ST_OK)
    s = xfer(c, 0, buf, SD_BLOCK);
  if (s == ST_OK)
    s = xfer(c, 0, 0, 2);
  deselect(c);
  return s;
}
