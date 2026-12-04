#include <stddef.h>
#include <string.h>
#include "rec.h"

_Static_assert(sizeof(rec_block_t) == 512, "блок журналу = сектор SD");

/* CRC-16/CCITT-FALSE: поліном 0x1021, початкове 0xFFFF */
uint16_t rec_crc16(const uint8_t *d, uint32_t n)
{
  uint16_t crc = 0xFFFF;
  while (n--) {
    crc ^= (uint16_t)(*d++ << 8);
    for (int i = 0; i < 8; i++)
      crc = (uint16_t)(crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1);
  }
  return crc;
}

void rec_begin(rec_block_t *b, uint16_t id, uint16_t seq)
{
  memset(b, 0, sizeof *b);
  b->magic = REC_MAGIC;
  b->id = id;
  b->seq = seq;
}

int rec_add(rec_block_t *b, int16_t pitch_c, int16_t roll_c)
{
  if (b->n < REC_PER_BLOCK) {
    b->s[b->n][0] = pitch_c;
    b->s[b->n][1] = roll_c;
    b->n++;
  }
  return b->n == REC_PER_BLOCK;
}

void rec_seal(rec_block_t *b)
{
  b->crc = rec_crc16((const uint8_t *)b, offsetof(rec_block_t, crc));
}

rec_check_t rec_check(const rec_block_t *b, uint16_t id, uint16_t seq)
{
  if (b->magic != REC_MAGIC)
    return REC_BAD_MAGIC;
  if (b->crc != rec_crc16((const uint8_t *)b, offsetof(rec_block_t, crc)))
    return REC_BAD_CRC;
  if (b->id != id)
    return REC_BAD_ID;
  if (b->seq != seq)
    return REC_BAD_SEQ;
  if (b->n == 0 || b->n > REC_PER_BLOCK)
    return REC_BAD_N;
  return REC_OK;
}

const char *rec_check_str(rec_check_t c)
{
  static const char *n[] = {"ok", "magic", "crc", "id", "seq", "n", "io"};
  return n[c];
}
