#include <string.h>
#include "fake_sd.h"
#include "sdcard.h"

fake_sd_t fake_sd;

static int sel, app_cmd, idle;
static uint8_t frame[6];
static int nframe;
static uint8_t out[600];
static int out_n, out_pos;
static enum { IDLE, WR_TOKEN, WR_DATA } wr;
static uint8_t wbuf[514];
static int wn;
static uint32_t waddr;

static void emit(uint8_t b)
{
  if (out_n < (int)sizeof out)
    out[out_n++] = b;
}

static uint8_t *slot(uint32_t addr, int create)
{
  for (int i = 0; i < fake_sd.n_mem; i++)
    if (fake_sd.mem_addr[i] == addr)
      return fake_sd.mem[i];
  if (!create || fake_sd.n_mem == 8)
    return 0;
  fake_sd.mem_addr[fake_sd.n_mem] = addr;
  return fake_sd.mem[fake_sd.n_mem++];
}

static void command(void)
{
  uint8_t idx = frame[0] & 0x3F;
  uint32_t arg = (uint32_t)frame[1] << 24 | (uint32_t)frame[2] << 16 | (uint32_t)frame[3] << 8 | frame[4];
  uint8_t r1 = idle ? 0x01 : 0x00;
  if (sd_crc7(frame, 5) != frame[5])
    fake_sd.crc_errors++;
  if (fake_sd.n_log < FAKE_SD_LOG) {
    fake_sd.log[fake_sd.n_log] = idx;
    fake_sd.args[fake_sd.n_log++] = arg;
  }
  out_n = out_pos = 0;
  emit(0xFF);
  int acmd = app_cmd;
  app_cmd = 0;
  switch (idx) {
  case 0:
    idle = 1;
    emit(fake_sd.cmd0_r1);
    break;
  case 8:
    if (fake_sd.v1) {
      emit(0x05);
    } else {
      emit(r1);
      emit(0);
      emit(0);
      emit((uint8_t)(arg >> 8 & 0x0F));
      emit((uint8_t)arg);
    }
    break;
  case 55:
    app_cmd = 1;
    emit(r1);
    break;
  case 41:
    if (!acmd) {
      emit(0x05);
    } else if (fake_sd.busy_acmd41 > 0) {
      fake_sd.busy_acmd41--;
      emit(0x01);
    } else {
      idle = 0;
      emit(0x00);
    }
    break;
  case 58:
    emit(r1);
    emit(fake_sd.hc ? 0xC0 : 0x80);
    emit(0xFF);
    emit(0x80);
    emit(0x00);
    break;
  case 16:
    emit(r1);
    break;
  case 24:
    emit(0x00);
    wr = WR_TOKEN;
    waddr = arg;
    break;
  case 17: {
    uint8_t *m = slot(arg, 0);
    emit(0x00);
    emit(0xFF);
    emit(0xFE);
    for (int i = 0; i < 512; i++)
      emit(m ? m[i] : 0);
    emit(0x12);
    emit(0x34);
    break;
  }
  default:
    emit(0x04);
  }
}

static void feed(uint8_t b)
{
  if (wr == WR_TOKEN) {
    if (b == 0xFE) {
      wr = WR_DATA;
      wn = 0;
    }
    return;
  }
  if (wr == WR_DATA) {
    wbuf[wn++] = b;
    if (wn == 514) {
      wr = IDLE;
      fake_sd.keep_write = 0;
      out_n = out_pos = 0;
      emit(fake_sd.data_resp);
      if ((fake_sd.data_resp & 0x1F) == 0x05) {
        memcpy(slot(waddr, 1), wbuf, 512);
        emit(0x00);
        emit(0x00);
      }
    }
    return;
  }
  if (nframe == 0 && (b & 0xC0) != 0x40)
    return;
  frame[nframe++] = b;
  if (nframe == 6) {
    nframe = 0;
    command();
  }
}

static status_t xfer(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n)
{
  (void)ctx;
  for (uint16_t i = 0; i < n; i++) {
    uint8_t b = tx ? tx[i] : 0xFF, o = 0xFF;
    if (!sel) {
      fake_sd.clocks_deselected += 8;
    } else if (!fake_sd.dead) {
      if (out_pos < out_n)
        o = out[out_pos++];
      feed(b);
    }
    if (rx)
      rx[i] = o;
  }
  return ST_OK;
}

static void cs(void *ctx, int on)
{
  (void)ctx;
  if (!on && nframe)
    fake_sd.cs_breaks++;
  sel = on;
  if (!on) {
    out_n = out_pos = nframe = 0;
    if (!fake_sd.keep_write)
      wr = IDLE;
  }
}

spi_bus_t fake_sd_bus = {xfer, cs, 0};

void fake_sd_interrupt_write(uint32_t addr, int received)
{
  fake_sd.keep_write = 1;
  wr = WR_DATA;
  wn = received;
  waddr = addr;
  idle = 0;
}

void fake_sd_reset(void)
{
  memset(&fake_sd, 0, sizeof fake_sd);
  fake_sd.hc = 1;
  fake_sd.busy_acmd41 = 2;
  fake_sd.cmd0_r1 = 0x01;
  fake_sd.data_resp = 0x05;
  sel = app_cmd = idle = nframe = out_n = out_pos = 0;
  wr = IDLE;
}
