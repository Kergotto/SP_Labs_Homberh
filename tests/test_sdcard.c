#include <string.h>
#include "unity.h"
#include "fake_sd.h"
#include "sdcard.h"

static sdcard_t card;

static void reset(void)
{
  fake_sd_reset();
  card = (sdcard_t){.bus = &fake_sd_bus};
}

/* SD PLS 6.00, 4.5 «CRC7 Examples» */
static void test_crc7_spec_examples(void)
{
  const uint8_t cmd0[5] = {0x40, 0, 0, 0, 0}, cmd17[5] = {0x51, 0, 0, 0, 0};
  const uint8_t resp17[5] = {0x11, 0x00, 0x00, 0x09, 0x00}, cmd8[5] = {0x48, 0, 0, 0x01, 0xAA};
  TEST_ASSERT_EQUAL_HEX8(0x4A << 1 | 1, sd_crc7(cmd0, 5));
  TEST_ASSERT_EQUAL_HEX8(0x2A << 1 | 1, sd_crc7(cmd17, 5));
  TEST_ASSERT_EQUAL_HEX8(0x33 << 1 | 1, sd_crc7(resp17, 5));
  TEST_ASSERT_EQUAL_HEX8(0x87, sd_crc7(cmd8, 5));
}

static void test_init_sdhc_command_sequence(void)
{
  const uint8_t seq[] = {0, 8, 55, 41, 55, 41, 55, 41, 58};
  reset();
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_EQUAL_INT(sizeof seq, fake_sd.n_log);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(seq, fake_sd.log, sizeof seq);
  TEST_ASSERT_EQUAL_HEX32(0x1AA, fake_sd.args[1]);
  TEST_ASSERT_EQUAL_HEX32(0x40000000, fake_sd.args[3]);
  TEST_ASSERT_EQUAL_UINT8(1, card.v2);
  TEST_ASSERT_EQUAL_UINT8(1, card.hc);
  TEST_ASSERT_EQUAL_HEX32(0xC0FF8000, card.ocr);
  TEST_ASSERT_EQUAL_INT(0, fake_sd.crc_errors);
}

static void test_init_starts_with_74_clocks_cs_high(void)
{
  reset();
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_TRUE(fake_sd.clocks_deselected >= 74);
  TEST_ASSERT_EQUAL_INT(0, fake_sd.cs_breaks);
}

static void test_init_v1_card_without_cmd8(void)
{
  const uint8_t seq[] = {0, 8, 55, 41, 16};
  reset();
  fake_sd.v1 = 1;
  fake_sd.busy_acmd41 = 0;
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(seq, fake_sd.log, sizeof seq);
  TEST_ASSERT_EQUAL_HEX32(0, fake_sd.args[3]);
  TEST_ASSERT_EQUAL_UINT8(0, card.hc);
  TEST_ASSERT_EQUAL_HEX32(512, fake_sd.args[4]);
}

static void test_init_sdsc_v2_sets_block_length(void)
{
  reset();
  fake_sd.hc = 0;
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_EQUAL_UINT8(16, fake_sd.log[fake_sd.n_log - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, card.hc);
}

static void test_no_card_times_out(void)
{
  reset();
  fake_sd.dead = 1;
  TEST_ASSERT_EQUAL(ST_TIMEOUT, sd_init(&card));
}

static void test_cmd0_wrong_r1(void)
{
  reset();
  fake_sd.cmd0_r1 = 0x00;
  TEST_ASSERT_EQUAL(ST_RESP, sd_init(&card));
}

static void test_acmd41_never_ready(void)
{
  reset();
  fake_sd.busy_acmd41 = 10000;
  TEST_ASSERT_EQUAL(ST_TIMEOUT, sd_init(&card));
}

static void test_write_then_read_block(void)
{
  uint8_t wr[SD_BLOCK], rd[SD_BLOCK];
  for (int i = 0; i < SD_BLOCK; i++)
    wr[i] = (uint8_t)(i * 7 + 3);
  reset();
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  int n0 = fake_sd.n_log;
  TEST_ASSERT_EQUAL(ST_OK, sd_write_block(&card, 1000, wr));
  TEST_ASSERT_EQUAL(ST_OK, sd_read_block(&card, 1000, rd));
  TEST_ASSERT_EQUAL_UINT8(24, fake_sd.log[n0]);
  TEST_ASSERT_EQUAL_HEX32(1000, fake_sd.args[n0]);
  TEST_ASSERT_EQUAL_UINT8(17, fake_sd.log[n0 + 1]);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(wr, rd, SD_BLOCK);
  TEST_ASSERT_EQUAL_INT(0, fake_sd.crc_errors);
}

static void test_sdsc_uses_byte_address(void)
{
  uint8_t wr[SD_BLOCK] = {1, 2, 3};
  reset();
  fake_sd.hc = 0;
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_EQUAL(ST_OK, sd_write_block(&card, 3, wr));
  TEST_ASSERT_EQUAL_HEX32(3 * 512, fake_sd.args[fake_sd.n_log - 1]);
}

static void test_write_rejected_by_card(void)
{
  uint8_t wr[SD_BLOCK] = {0};
  reset();
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  fake_sd.data_resp = 0x0B;
  TEST_ASSERT_EQUAL(ST_DATA, sd_write_block(&card, 1, wr));
}

static void test_read_unknown_command_response(void)
{
  uint8_t r1 = 0;
  reset();
  TEST_ASSERT_EQUAL(ST_OK, sd_init(&card));
  TEST_ASSERT_EQUAL(ST_OK, sd_command(&card, 63, 0, &r1, 0, 0));
  TEST_ASSERT_EQUAL_HEX8(0x04, r1);
}

void run_sdcard(void)
{
  RUN_TEST(test_crc7_spec_examples);
  RUN_TEST(test_init_sdhc_command_sequence);
  RUN_TEST(test_init_starts_with_74_clocks_cs_high);
  RUN_TEST(test_init_v1_card_without_cmd8);
  RUN_TEST(test_init_sdsc_v2_sets_block_length);
  RUN_TEST(test_no_card_times_out);
  RUN_TEST(test_cmd0_wrong_r1);
  RUN_TEST(test_acmd41_never_ready);
  RUN_TEST(test_write_then_read_block);
  RUN_TEST(test_sdsc_uses_byte_address);
  RUN_TEST(test_write_rejected_by_card);
  RUN_TEST(test_read_unknown_command_response);
}
