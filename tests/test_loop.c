#include <string.h>
#include "unity.h"
#include "fake_sd.h"
#include "fmt.h"
#include "perf.h"
#include "rec.h"
#include "sdcard.h"
#include "teleop.h"
#include "ui.h"

static void test_perf_min_avg_max(void)
{
  perf_stat_t s = {.name = "x"};
  TEST_ASSERT_EQUAL_UINT32(0, perf_avg(&s));
  perf_add(&s, 30);
  perf_add(&s, 10);
  perf_add(&s, 20);
  TEST_ASSERT_EQUAL_UINT32(10, s.min);
  TEST_ASSERT_EQUAL_UINT32(30, s.max);
  TEST_ASSERT_EQUAL_UINT32(20, perf_avg(&s));
  perf_clear(&s);
  TEST_ASSERT_EQUAL_STRING("x", s.name);
  TEST_ASSERT_EQUAL_UINT32(0, s.n);
}

/* сума понад 2^32 – середнє без 64-бітного ділення */
static void test_perf_avg_large_sum(void)
{
  perf_stat_t s = {0};
  for (int i = 0; i < 1000; i++)
    perf_add(&s, 48000000);
  TEST_ASSERT_UINT32_WITHIN(48000, 48000000, perf_avg(&s));
}

static void test_sched_jitter_and_missed(void)
{
  sched_t t;
  sched_init(&t, "imu", 10000, 48, 0);
  TEST_ASSERT_TRUE(sched_due(&t, 0));
  TEST_ASSERT_FALSE(sched_due(&t, 479999));
  TEST_ASSERT_TRUE(sched_due(&t, 480000 + 48 * 50));
  TEST_ASSERT_EQUAL_INT32(48 * 50, t.jmax);
  TEST_ASSERT_EQUAL_UINT32(1, t.hist[0]);
  /* блок 56 мс: момент 20 мс виконано на 66 мс, моменти 30, 40, 50, 60 мс пропущено */
  TEST_ASSERT_TRUE(sched_due(&t, 48 * 66000));
  TEST_ASSERT_EQUAL_UINT32(4, t.missed);
  TEST_ASSERT_EQUAL_UINT32(1, t.hist[4]);
  TEST_ASSERT_TRUE(sched_due(&t, 48 * 70000));
  TEST_ASSERT_EQUAL_INT32(-48 * 6000, t.jmin);
  sched_clear(&t);
  TEST_ASSERT_EQUAL_UINT32(0, t.n + t.missed + t.hist[4]);
  sched_restart(&t, 48 * 500000);
  TEST_ASSERT_TRUE(sched_due(&t, 48 * 500000));
  TEST_ASSERT_EQUAL_UINT32(0, t.missed);
}

/* лічильник тактів 48 МГц переповнюється кожні 89 с */
static void test_sched_counter_wrap(void)
{
  sched_t t;
  uint32_t now = 0xFFFFFFFFu - 48 * 5000;
  sched_init(&t, "imu", 10000, 48, now);
  TEST_ASSERT_TRUE(sched_due(&t, now));
  TEST_ASSERT_FALSE(sched_due(&t, now + 48 * 9000));
  TEST_ASSERT_TRUE(sched_due(&t, now + 48 * 10000));
  TEST_ASSERT_TRUE(sched_due(&t, now + 48 * 20100));
  TEST_ASSERT_EQUAL_UINT32(0, t.missed);
  TEST_ASSERT_EQUAL_INT32(48 * 100, t.jmax);
}

static void test_hist_bins(void)
{
  TEST_ASSERT_EQUAL_UINT32(0, sched_hist_bin(100));
  TEST_ASSERT_EQUAL_UINT32(1, sched_hist_bin(101));
  TEST_ASSERT_EQUAL_UINT32(2, sched_hist_bin(5000));
  TEST_ASSERT_EQUAL_UINT32(3, sched_hist_bin(20000));
  TEST_ASSERT_EQUAL_UINT32(4, sched_hist_bin(50000));
  TEST_ASSERT_EQUAL_UINT32(5, sched_hist_bin(50001));
}

/* CRC-16/CCITT-FALSE("123456789") = 0x29B1 */
static void test_rec_crc_and_checks(void)
{
  rec_block_t b;
  TEST_ASSERT_EQUAL_HEX16(0x29B1, rec_crc16((const uint8_t *)"123456789", 9));
  rec_begin(&b, 42, 3);
  TEST_ASSERT_EQUAL_INT(REC_BAD_CRC, rec_check(&b, 42, 3));
  for (int i = 0; i < REC_PER_BLOCK - 1; i++)
    TEST_ASSERT_FALSE(rec_add(&b, (int16_t)i, (int16_t)-i));
  TEST_ASSERT_TRUE(rec_add(&b, 1, 1));
  TEST_ASSERT_TRUE(rec_add(&b, 2, 2));
  TEST_ASSERT_EQUAL_UINT16(REC_PER_BLOCK, b.n);
  rec_seal(&b);
  TEST_ASSERT_EQUAL_INT(REC_OK, rec_check(&b, 42, 3));
  TEST_ASSERT_EQUAL_INT(REC_BAD_ID, rec_check(&b, 41, 3));
  TEST_ASSERT_EQUAL_INT(REC_BAD_SEQ, rec_check(&b, 42, 4));
  b.s[7][0] ^= 1;
  TEST_ASSERT_EQUAL_INT(REC_BAD_CRC, rec_check(&b, 42, 3));
  b.s[7][0] ^= 1;
  b.n = 0;
  rec_seal(&b);
  TEST_ASSERT_EQUAL_INT(REC_BAD_N, rec_check(&b, 42, 3));
  b.magic = 0;
  TEST_ASSERT_EQUAL_INT(REC_BAD_MAGIC, rec_check(&b, 42, 3));
  TEST_ASSERT_EQUAL_STRING("crc", rec_check_str(REC_BAD_CRC));
  TEST_ASSERT_EQUAL_STRING("io", rec_check_str(REC_IO));
}

static void test_ui_render(void)
{
  uint8_t c[128];
  ui_render("1a-.:?", c);
  TEST_ASSERT_EQUAL_HEX8(0x42, c[1]);
  TEST_ASSERT_EQUAL_HEX8(0x7E, c[6]);
  TEST_ASSERT_EQUAL_HEX8(0x08, c[12]);
  TEST_ASSERT_EQUAL_HEX8(0x60, c[19]);
  TEST_ASSERT_EQUAL_HEX8(0x36, c[25]);
  TEST_ASSERT_EQUAL_HEX8(0x00, c[31]);
  TEST_ASSERT_EQUAL_HEX8(0x00, c[5]);
  ui_render("WWWWWWWWWWWWWWWWWWWWWWWWW", c);
  TEST_ASSERT_EQUAL_HEX8(0x3F, c[120]);
  TEST_ASSERT_EQUAL_HEX8(0x00, c[126]);
}

static char captured[64];
static void sink(const char *s, uint32_t n)
{
  memcpy(captured, s, n);
  captured[n] = 0;
}

static void test_fmt(void)
{
  char b[64];
  fmt_sn(b, sizeof b, "%d|%5d|%05d|%u", -42, 7, -3, 4000000000u);
  TEST_ASSERT_EQUAL_STRING("-42|    7|-0003|4000000000", b);
  fmt_sn(b, sizeof b, "%ld %lu %02X %08lX %x %s %c %%", -5L, 6UL, 0xA, 0xC0FF8000UL, 255, "ok", 'z');
  TEST_ASSERT_EQUAL_STRING("-5 6 0A C0FF8000 FF ok z %", b);
  TEST_ASSERT_EQUAL_INT(4, fmt_sn(b, 5, "abcdefgh"));
  TEST_ASSERT_EQUAL_STRING("abcd", b);
  fmt_sn(b, sizeof b, "x%");
  TEST_ASSERT_EQUAL_STRING("x%", b);
  out_sink = sink;
  out("v=%d", 12);
  TEST_ASSERT_EQUAL_STRING("v=12", captured);
  out_sink = 0;
  out("lost");
  TEST_ASSERT_EQUAL_STRING("v=12", captured);
}

static void test_comp_filter(void)
{
  int32_t a = 0;
  /* PRD FR-02: через 2 с похибка менша за 2° (τ = 0.49 с), усталена – менша за 0.05° */
  for (int i = 0; i < 200; i++)
    a = teleop_comp_mdeg(a, 0, 10000, 30000);
  TEST_ASSERT_INT_WITHIN(2000, 30000, a);
  for (int i = 0; i < 800; i++)
    a = teleop_comp_mdeg(a, 0, 10000, 30000);
  TEST_ASSERT_INT_WITHIN(50, 30000, a);
  /* 10 °/с × 10 мс = 0.1°, з них 98 % */
  TEST_ASSERT_EQUAL_INT32(98, teleop_comp_mdeg(0, 10000, 10000, 0));
  TEST_ASSERT_EQUAL_INT32(-98, teleop_comp_mdeg(0, -10000, 10000, 0));
  TEST_ASSERT_EQUAL_INT32(teleop_comp_mdeg(0, 10000, TELEOP_DT_MAX_US, 0),
                          teleop_comp_mdeg(0, 10000, 10 * TELEOP_DT_MAX_US, 0));
  TEST_ASSERT_INT32_WITHIN(100, 30000, teleop_atan2_mdeg(500, 866));
  TEST_ASSERT_EQUAL_INT32(-90000, teleop_atan2_mdeg(-1000, 0));
}

/* MCU скинуто посеред CMD24: карта дочікує 256 байтів, ініціалізація дотактовує блок */
static void test_sd_init_after_interrupted_write(void)
{
  sdcard_t c = {.bus = &fake_sd_bus};
  fake_sd_reset();
  TEST_ASSERT_EQUAL_INT(ST_OK, sd_init(&c));
  fake_sd_interrupt_write(2049, 256);
  TEST_ASSERT_EQUAL_INT(ST_OK, sd_init(&c));
  TEST_ASSERT_EQUAL_INT(0, fake_sd.keep_write);
}

void run_loop(void)
{
  RUN_TEST(test_perf_min_avg_max);
  RUN_TEST(test_perf_avg_large_sum);
  RUN_TEST(test_sched_jitter_and_missed);
  RUN_TEST(test_sched_counter_wrap);
  RUN_TEST(test_hist_bins);
  RUN_TEST(test_rec_crc_and_checks);
  RUN_TEST(test_ui_render);
  RUN_TEST(test_fmt);
  RUN_TEST(test_comp_filter);
  RUN_TEST(test_sd_init_after_interrupted_write);
}
