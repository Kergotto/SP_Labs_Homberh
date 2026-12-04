#include <string.h>
#include "unity.h"
#include "mock_i2c.h"
#include "ssd1306.h"

static const ssd1306_t oled = {&mock_i2c, SSD1306_ADDR};

static void test_init_is_one_command_stream(void)
{
  uint8_t b[32] = {0x00};
  memcpy(b + 1, ssd1306_init_seq, ssd1306_init_len);
  mock_i2c_expect_write(SSD1306_ADDR, b, (uint16_t)(ssd1306_init_len + 1), ST_OK);
  TEST_ASSERT_EQUAL(ST_OK, ssd1306_init(&oled));
  mock_i2c_verify();
}

/* SSD1306 rev 1.1, рис. 10: display off на початку, charge pump 8Dh 14h до AFh */
static void test_init_sequence_order(void)
{
  int pump = -1, on = -1;
  for (int i = 0; i + 1 < ssd1306_init_len; i++)
    if (ssd1306_init_seq[i] == 0x8D && ssd1306_init_seq[i + 1] == 0x14)
      pump = i;
  for (int i = 0; i < ssd1306_init_len; i++)
    if (ssd1306_init_seq[i] == 0xAF)
      on = i;
  TEST_ASSERT_EQUAL_HEX8(0xAE, ssd1306_init_seq[0]);
  TEST_ASSERT_EQUAL_INT(ssd1306_init_len - 1, on);
  TEST_ASSERT_TRUE(pump > 0 && pump < on);
}

/* дані йдуть транзакціями по SSD1306_CHUNK байтів, кожна з байтом керування 0x40 */
static void test_page_write_sets_address_then_data(void)
{
  uint8_t cols[SSD1306_W], pos[4] = {0x00, 0xB3, 0x00, 0x10}, data[SSD1306_CHUNK + 1];
  for (int i = 0; i < SSD1306_W; i++)
    cols[i] = (uint8_t)i;
  mock_i2c_expect_write(SSD1306_ADDR, pos, 4, ST_OK);
  data[0] = 0x40;
  for (int i = 0; i < SSD1306_W; i += SSD1306_CHUNK) {
    memcpy(data + 1, cols + i, SSD1306_CHUNK);
    mock_i2c_expect_write(SSD1306_ADDR, data, sizeof data, ST_OK);
  }
  TEST_ASSERT_EQUAL(ST_OK, ssd1306_page(&oled, 3, cols));
  mock_i2c_verify();
}

static void test_page_stops_on_chunk_error(void)
{
  uint8_t cols[SSD1306_W] = {0}, pos[4] = {0x00, 0xB1, 0x00, 0x10}, data[SSD1306_CHUNK + 1] = {0x40};
  mock_i2c_expect_write(SSD1306_ADDR, pos, 4, ST_OK);
  mock_i2c_expect_write(SSD1306_ADDR, data, sizeof data, ST_TIMEOUT);
  TEST_ASSERT_EQUAL(ST_TIMEOUT, ssd1306_page(&oled, 1, cols));
  mock_i2c_verify();
}

static void test_page_nack_skips_data(void)
{
  uint8_t cols[SSD1306_W] = {0}, pos[4] = {0x00, 0xB0, 0x00, 0x10};
  mock_i2c_expect_write(SSD1306_ADDR, pos, 4, ST_NACK);
  TEST_ASSERT_EQUAL(ST_NACK, ssd1306_page(&oled, 8, cols));
  mock_i2c_verify();
}

static void test_cmd_too_long_rejected(void)
{
  uint8_t c[40] = {0};
  TEST_ASSERT_EQUAL(ST_BUS, ssd1306_cmd(&oled, c, sizeof c));
  mock_i2c_verify();
}

void run_ssd1306(void)
{
  RUN_TEST(test_init_is_one_command_stream);
  RUN_TEST(test_init_sequence_order);
  RUN_TEST(test_page_write_sets_address_then_data);
  RUN_TEST(test_page_nack_skips_data);
  RUN_TEST(test_page_stops_on_chunk_error);
  RUN_TEST(test_cmd_too_long_rejected);
}
