#ifndef REC_H
#define REC_H

#include <stdint.h>

/* журнал руху на SD: блок 512 байтів = заголовок + 125 пар кутів (0.01°) + CRC-16 */
#define REC_MAGIC      0x4D4D
#define REC_PER_BLOCK  125
#define REC_LBA0       2048
#define REC_MAX_BLOCKS 64

typedef struct {
  uint16_t magic, id, seq, n;
  int16_t s[REC_PER_BLOCK][2];
  uint16_t crc, pad;
} rec_block_t;

typedef enum { REC_OK, REC_BAD_MAGIC, REC_BAD_CRC, REC_BAD_ID, REC_BAD_SEQ, REC_BAD_N, REC_IO } rec_check_t;

uint16_t rec_crc16(const uint8_t *d, uint32_t n);
void rec_begin(rec_block_t *b, uint16_t id, uint16_t seq);
/* 1, якщо блок заповнено */
int rec_add(rec_block_t *b, int16_t pitch_c, int16_t roll_c);
void rec_seal(rec_block_t *b);
rec_check_t rec_check(const rec_block_t *b, uint16_t id, uint16_t seq);
const char *rec_check_str(rec_check_t c);

#endif
