#include <string.h>
#include "unity.h"
#include "fake_board.h"
#include "fake_sd.h"
#include "app.h"
#include "selftest.h"

#define CYC_MS 48000u
/* сторінка: 4 байти команд + 16 транзакцій по 1 + 8 байтів даних */
#define PAGE_BYTES (4 + (SSD1306_W / SSD1306_CHUNK) * (1 + SSD1306_CHUNK))

static app_t a;

static void start(void)
{
  fake_board_reset();
  app_init(&a, &fake_board);
}

/* самотест і старт циклу, як у app_main */
static void boot(void)
{
  start();
  selftest_run(&a);
  app_start(&a);
  fake_board_out_clear();
}

/* прохід циклу кожні 100 мкс модельного часу */
static void run_ms(uint32_t ms)
{
  for (uint32_t i = 0; i < ms * 10; i++) {
    fb.cyc += CYC_MS / 10;
    app_poll(&a);
  }
}

static void send(const char *s)
{
  fb.rx = s;
  fb.rx_pos = 0;
  run_ms(2);
}

static void press(uint32_t gap_ms)
{
  fb.btn_pending = 1;
  fb.btn_t = fb.cyc;
  fb.btn_gap = gap_ms * CYC_MS;
  run_ms(1);
}

static void test_selftest_all_pass(void)
{
  start();
  selftest_result_t r = selftest_run(&a);
  TEST_ASSERT_EQUAL_INT(0, r.fail);
  TEST_ASSERT_EQUAL_INT(8, r.pass);
  TEST_ASSERT_EQUAL_HEX8(0x01, fb.mpu_regs[MPU_PWR_MGMT_1]);
  TEST_ASSERT_EQUAL_UINT32(26 + 8 * PAGE_BYTES, fb.oled_bytes);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[0]);
  TEST_ASSERT_TRUE(a.oled_ok && a.sd_ok);
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "SELFTEST END fail=0 pass=8"));
}

static void test_selftest_reports_missing_devices(void)
{
  start();
  fb.mpu_present = 0;
  fb.oled_present = 0;
  fake_sd.dead = 1;
  fb.button = 1;
  fb.adc = ADC_ERROR;
  selftest_result_t r = selftest_run(&a);
  TEST_ASSERT_EQUAL_INT(5, r.fail);
  TEST_ASSERT_EQUAL_INT(3, r.pass);
  TEST_ASSERT_FALSE(a.oled_ok || a.sd_ok);
}

static void test_selftest_rejects_implausible_gravity(void)
{
  start();
  fake_board_accel(0, 0, 8192);
  TEST_ASSERT_EQUAL_INT(1, selftest_run(&a).fail);
  TEST_ASSERT_FALSE(selftest_accel_plausible(949));
  TEST_ASSERT_TRUE(selftest_accel_plausible(950));
  TEST_ASSERT_TRUE(selftest_accel_plausible(1050));
  TEST_ASSERT_FALSE(selftest_accel_plausible(1051));
}

static void test_selftest_wrong_who_am_i(void)
{
  start();
  fb.mpu_regs[MPU_WHO_AM_I] = 0x70;
  TEST_ASSERT_EQUAL_INT(1, selftest_run(&a).fail);
}

static void test_oled_frame_pattern(void)
{
  uint8_t c[SSD1306_W];
  selftest_frame_page(0, c);
  TEST_ASSERT_EQUAL_HEX8(0xFF, c[0]);
  TEST_ASSERT_EQUAL_HEX8(0x01, c[1]);
  TEST_ASSERT_EQUAL_HEX8(0xFF, c[127]);
  selftest_frame_page(7, c);
  TEST_ASSERT_EQUAL_HEX8(0x80, c[64]);
  selftest_frame_page(4, c);
  TEST_ASSERT_EQUAL_HEX8(0x01, c[64]);
  selftest_frame_page(2, c);
  TEST_ASSERT_EQUAL_HEX8(0x00, c[64]);
}

/* нахил 30° по X → tilt = +30° → 1666 мкс; зміна на 2° менша за мертву зону 3° */
static void test_live_mirrors_tilt(void)
{
  boot();
  fake_board_accel(8192, 0, 14189);
  run_ms(3000);
  TEST_ASSERT_INT_WITHIN(1, 30, a.pitch);
  TEST_ASSERT_EQUAL_INT16(3, a.dz);
  TEST_ASSERT_EQUAL_UINT16(1666, fb.pwm[1]);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[0]);
  fake_board_accel(8600, 0, 13900);
  run_ms(3000);
  TEST_ASSERT_EQUAL_INT16(30, a.tilt.deg);
  TEST_ASSERT_TRUE(a.s_imu.n >= 590);
  TEST_ASSERT_EQUAL_UINT32(0, a.s_imu.missed);
}

/* PRD FR-02: гіроскоп змінює кут одразу, акселерометр повертає його з τ ≈ 0.5 с */
static void test_filter_uses_gyro(void)
{
  boot();
  fake_board_gyro(1310, 0, 0);
  run_ms(10);
  int32_t r0 = a.roll_m;
  run_ms(100);
  TEST_ASSERT_TRUE(a.roll_m > r0 + 500);
  fake_board_gyro(0, 0, 0);
  run_ms(3000);
  TEST_ASSERT_INT_WITHIN(50, 0, a.roll_m);
}

/* PRD FR-12: після 3 невдалих читань IMU сервоприводи в центр, LD4 – 5 Гц */
static void test_imu_failure_centers_and_blinks(void)
{
  boot();
  fake_board_accel(16384, 0, 0);
  run_ms(50);
  TEST_ASSERT_EQUAL_UINT16(2000, fb.pwm[1]);
  fb.mpu_fail_reads = 1000000;
  run_ms(15);
  TEST_ASSERT_EQUAL_UINT16(2000, fb.pwm[1]);
  TEST_ASSERT_FALSE(a.imu_fault);
  run_ms(20);
  TEST_ASSERT_TRUE(a.imu_fault);
  TEST_ASSERT_EQUAL_UINT16(1500, fb.pwm[1]);
  int t0 = fb.led_toggles;
  run_ms(1000);
  TEST_ASSERT_INT_WITHIN(1, 10, fb.led_toggles - t0);
  fb.mpu_fail_reads = 0;
  run_ms(20);
  TEST_ASSERT_FALSE(a.imu_fault);
  TEST_ASSERT_EQUAL_UINT16(2000, fb.pwm[1]);
  t0 = fb.led_toggles;
  run_ms(1000);
  TEST_ASSERT_INT_WITHIN(1, 2, fb.led_toggles - t0);
}

/* PRD FR-06: LIVE → REC → PLAY → LIVE; спад після тиші < 30 мс – дребезг */
static void test_button_cycles_modes_with_debounce(void)
{
  boot();
  press(500);
  TEST_ASSERT_EQUAL_INT(MODE_REC, a.mode);
  TEST_ASSERT_EQUAL_INT(1, fb.probe_rises[PROBE_REACT]);
  press(2);
  TEST_ASSERT_EQUAL_INT(MODE_REC, a.mode);
  TEST_ASSERT_EQUAL_UINT32(1, a.btn_ignored);
  press(30);
  TEST_ASSERT_EQUAL_INT(MODE_PLAY, a.mode);
  press(400);
  TEST_ASSERT_EQUAL_INT(MODE_LIVE, a.mode);
  TEST_ASSERT_EQUAL_UINT32(3, a.lat_btn.n);
}

/* PRD FR-07/08: 50 Гц, блок 125 пар з CRC; відтворення тих самих кутів у тому ж темпі */
static void test_record_and_playback(void)
{
  boot();
  fake_board_accel(8192, 0, 14189);
  run_ms(3000);
  app_set_mode(&a, MODE_REC);
  run_ms(2500);
  TEST_ASSERT_EQUAL_UINT32(1, a.op_sd_w.n);
  fake_board_accel(0, 0, 16384);
  run_ms(1000);
  app_set_mode(&a, MODE_PLAY);
  TEST_ASSERT_EQUAL_INT(MODE_REC, a.rmode);
  run_ms(50);
  TEST_ASSERT_EQUAL_UINT32(2, a.op_sd_w.n);
  TEST_ASSERT_TRUE(a.play_ok);
  run_ms(100);
  TEST_ASSERT_EQUAL_UINT16(1666, fb.pwm[1]);
  run_ms(3000);
  TEST_ASSERT_UINT32_WITHIN(2, 3100 / 20, a.play_samples);

  uint32_t samples;
  rec_check_t why;
  TEST_ASSERT_EQUAL_INT(2, app_rec_scan(&a, &samples, &why));
  TEST_ASSERT_EQUAL_UINT32(a.rec_samples, samples);
  TEST_ASSERT_EQUAL_INT(REC_OK, why);
}

static void test_play_without_recording_and_scan_reasons(void)
{
  boot();
  app_set_mode(&a, MODE_PLAY);
  TEST_ASSERT_FALSE(a.play_ok);
  run_ms(200);
  TEST_ASSERT_EQUAL_UINT32(0, a.play_samples);
  TEST_ASSERT_EQUAL_STRING("SD EMPTY", a.ui[3]);

  uint32_t samples;
  rec_check_t why;
  rec_block_t *b = &a.blk[1];
  rec_begin(b, 7, 0);
  for (int i = 0; i < REC_PER_BLOCK; i++)
    rec_add(b, 1, 2);
  rec_seal(b);
  sd_write_block(&a.sd, REC_LBA0, (const uint8_t *)b);
  b->seq = 5;
  rec_seal(b);
  sd_write_block(&a.sd, REC_LBA0 + 1, (const uint8_t *)b);
  TEST_ASSERT_EQUAL_INT(1, app_rec_scan(&a, &samples, &why));
  TEST_ASSERT_EQUAL_INT(REC_BAD_SEQ, why);
  fake_sd.dead = 1;
  TEST_ASSERT_EQUAL_INT(0, app_rec_scan(&a, &samples, &why));
  TEST_ASSERT_EQUAL_INT(REC_IO, why);
}

static void test_record_stops_when_full(void)
{
  boot();
  app_set_mode(&a, MODE_REC);
  run_ms(1);
  a.seq = REC_MAX_BLOCKS - 1;
  a.blk[a.cur].seq = a.seq;
  run_ms(2520);
  TEST_ASSERT_TRUE(a.rec_full);
  uint32_t n = a.rec_samples;
  run_ms(100);
  TEST_ASSERT_EQUAL_UINT32(n, a.rec_samples);
  TEST_ASSERT_EQUAL_STRING("SD FULL", a.ui[3]);
}

/* лише змінені рядки дисплея */
static void test_oled_redraws_changed_lines_only(void)
{
  boot();
  uint32_t b0 = fb.oled_bytes;
  run_ms(150);
  TEST_ASSERT_EQUAL_UINT32(4 * PAGE_BYTES, fb.oled_bytes - b0);
  b0 = fb.oled_bytes;
  run_ms(300);
  TEST_ASSERT_EQUAL_UINT32(0, fb.oled_bytes - b0);
  fb.mpu_fail_reads = 1000000;
  run_ms(100);
  TEST_ASSERT_EQUAL_UINT32(PAGE_BYTES, fb.oled_bytes - b0);
  TEST_ASSERT_EQUAL_STRING("IMU FAIL", a.ui[3]);
  fb.mpu_fail_reads = 0;
  a.sd_ok = 0;
  run_ms(100);
  TEST_ASSERT_EQUAL_STRING("SD ERR", a.ui[3]);
}

/* PRD FR-10: команди, телеметрія раз на секунду, невідома команда – ERR без зависання */
static void test_commands(void)
{
  boot();
  send("status\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "STATUS mode=LIVE"));
  send("mode rec\r\n");
  TEST_ASSERT_EQUAL_INT(MODE_REC, a.mode);
  send("mode play\n");
  send("mode live\n");
  TEST_ASSERT_EQUAL_INT(MODE_LIVE, a.mode);
  send("mode fly\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "ERR mode"));
  send("zero\n");
  TEST_ASSERT_EQUAL_INT32(a.pitch_m, a.pitch_off);
  send("bogus\n");
  send("   \n");
  send("\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "ERR unknown"));
  send("0123456789012345678901234567890123456789\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "ERR too_long"));
  send("period imu 5\n");
  TEST_ASSERT_EQUAL_UINT32(5 * CYC_MS, a.s_imu.period);
  send("period oled 50\nperiod tele 500\n");
  run_ms(1);
  TEST_ASSERT_EQUAL_UINT32(50 * CYC_MS, a.s_oled.period);
  TEST_ASSERT_EQUAL_UINT32(500 * CYC_MS, a.s_tele.period);
  fake_board_out_clear();
  send("period gps 5\n");
  send("period imu 0\n");
  send("period imu\n");
  TEST_ASSERT_EQUAL_UINT32(5 * CYC_MS, a.s_imu.period);
  send("fault sdreset\n");
  TEST_ASSERT_TRUE(fb.sd_reset_armed);
  send("fault x\n");
  fake_board_out_clear();
  run_ms(1100);
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "T t_ms="));
  send("stats\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "JIT name=imu period_us=5000"));
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "MEM stack_used=900 stack_size=2048"));
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "STATS END"));
  send("evt\n");
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "EVT END"));
  send("reset\n");
  TEST_ASSERT_TRUE(a.st_imu.n <= 1);
  TEST_ASSERT_TRUE(a.lat_cmd.n <= 1);
}

static void test_event_log_keeps_last_entries(void)
{
  boot();
  for (int i = 0; i < APP_EVT_N + 5; i++)
    app_evt(&a, EVT_CMD, (uint16_t)i);
  app_evt_dump(&a);
  TEST_ASSERT_NULL(strstr(fb.out, "arg=4\r"));
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "arg=52\r"));
  TEST_ASSERT_EQUAL_UINT32(0, a.evt_n);
}

/* найгірший випадок суперциклу: блок SD під час руху – IMU пропускає запуски */
static void test_load_and_missed_deadlines_are_counted(void)
{
  boot();
  run_ms(200);
  TEST_ASSERT_TRUE(a.st_loop.n > 1000);
  a.busy = 24000000;
  a.win_t = fb.cyc - 48000000;
  app_poll(&a);
  TEST_ASSERT_EQUAL_UINT8(50, a.load);
  TEST_ASSERT_EQUAL_UINT8(50, a.load_max);
  a.s_imu.next = fb.cyc;
  fb.cyc += 35 * CYC_MS;
  app_poll(&a);
  TEST_ASSERT_TRUE(a.s_imu.missed >= 3);
  TEST_ASSERT_TRUE(a.s_imu.jmax >= (int32_t)(20 * CYC_MS));
}

static int ext_calls;

static int test_ext(app_t *ap, const char *cmd, const char *arg, const char *arg2)
{
  (void)ap;
  (void)arg;
  (void)arg2;
  ext_calls++;
  return !strcmp(cmd, "os");
}

/* кроки задач ОС: джитер у момент пробудження, пропуски між пробудженнями, SD у своїй задачі */
static void test_rtos_task_steps(void)
{
  boot();
  for (int i = 0; i < 5; i++) {
    fb.cyc += 10 * CYC_MS;
    app_imu_step(&a, fb.cyc);
  }
  fb.cyc += 32 * CYC_MS;
  app_imu_step(&a, fb.cyc);
  TEST_ASSERT_EQUAL_UINT32(2, a.s_imu.missed);
  TEST_ASSERT_EQUAL_INT32(22 * CYC_MS, a.s_imu.jmax);

  app_rec_step(&a, fb.cyc);
  TEST_ASSERT_EQUAL_UINT32(0, a.s_rec.n);
  app_set_mode(&a, MODE_REC);
  fb.cyc += CYC_MS;
  app_rec_step(&a, fb.cyc);
  TEST_ASSERT_EQUAL_INT(MODE_REC, a.rmode);
  TEST_ASSERT_EQUAL_UINT32(1, a.rec_samples);
  /* задача SD не виконується: перший блок чекає, другий заповнюється, далі відліки губляться */
  for (int i = 0; i < 2 * REC_PER_BLOCK; i++) {
    fb.cyc += 20 * CYC_MS;
    app_rec_step(&a, fb.cyc);
  }
  TEST_ASSERT_TRUE(a.sdr.busy);
  TEST_ASSERT_EQUAL_UINT32(1, a.rec_lost);
  TEST_ASSERT_EQUAL_UINT32(0, a.s_rec.missed);
  app_sd_step(&a);
  TEST_ASSERT_FALSE(a.sdr.busy);
  TEST_ASSERT_EQUAL_UINT32(1, a.op_sd_w.n);

  a.cmd_ext = test_ext;
  fake_board_out_clear();
  fb.rx = "os\nstatus\n";
  fb.rx_pos = 0;
  app_cmd_step(&a);
  TEST_ASSERT_EQUAL_INT(2, ext_calls);
  TEST_ASSERT_NULL(strstr(fb.out, "ERR"));
  TEST_ASSERT_NOT_NULL(strstr(fb.out, "STATUS mode=REC"));
  TEST_ASSERT_EQUAL_INT(0, fb.crit);
}

void run_app(void)
{
  RUN_TEST(test_selftest_all_pass);
  RUN_TEST(test_selftest_reports_missing_devices);
  RUN_TEST(test_selftest_rejects_implausible_gravity);
  RUN_TEST(test_selftest_wrong_who_am_i);
  RUN_TEST(test_oled_frame_pattern);
  RUN_TEST(test_live_mirrors_tilt);
  RUN_TEST(test_filter_uses_gyro);
  RUN_TEST(test_imu_failure_centers_and_blinks);
  RUN_TEST(test_button_cycles_modes_with_debounce);
  RUN_TEST(test_record_and_playback);
  RUN_TEST(test_play_without_recording_and_scan_reasons);
  RUN_TEST(test_record_stops_when_full);
  RUN_TEST(test_oled_redraws_changed_lines_only);
  RUN_TEST(test_commands);
  RUN_TEST(test_event_log_keeps_last_entries);
  RUN_TEST(test_load_and_missed_deadlines_are_counted);
  RUN_TEST(test_rtos_task_steps);
}
