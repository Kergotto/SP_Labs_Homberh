#ifndef FAKE_SD_H
#define FAKE_SD_H

/* fake: спрощена робоча модель SD-карти в SPI-режимі (стан, пам'ять, журнал команд) */
#include "bus.h"

#define FAKE_SD_LOG 64

typedef struct {
  int v1;             /* стара карта: CMD8 → illegal command */
  int hc;             /* SDHC: адресація блоками */
  int busy_acmd41;    /* скільки разів ACMD41 повертає 0x01 */
  int dead;           /* MISO завжди 0xFF */
  uint8_t cmd0_r1;    /* відповідь на CMD0 */
  uint8_t data_resp;  /* відповідь на блок даних, 0x05 – прийнято */

  uint8_t log[FAKE_SD_LOG];
  uint32_t args[FAKE_SD_LOG];
  int n_log;
  int crc_errors;
  int clocks_deselected;
  int cs_breaks;      /* CS знято посеред кадру команди */
  int keep_write;     /* як справжня карта: зняття CS не перериває прийом блоку */
  uint8_t mem[8][512];
  uint32_t mem_addr[8];
  int n_mem;
} fake_sd_t;

extern fake_sd_t fake_sd;
extern spi_bus_t fake_sd_bus;

void fake_sd_reset(void);
/* карта посеред CMD24: прийнято received байтів даних, MCU скинуто */
void fake_sd_interrupt_write(uint32_t addr, int received);

#endif
