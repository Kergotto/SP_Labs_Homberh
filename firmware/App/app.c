#include <string.h>
#include "app.h"
#include "fmt.h"
#include "teleop.h"

extern const char fw_rev[];

static const char *const evt_name[] = {"boot", "selftest", "loop", "imu_first", "btn", "mode", "sd_w",
                                       "sd_w_done", "sd_r", "sd_r_done", "imu_fail", "imu_ok", "cmd", "rec_full", "st_item"};

void app_init(app_t *a, const board_t *b)
{
  memset(a, 0, sizeof *a);
  a->b = b;
  a->cpu = b->sysclk_hz / 1000000u;
  a->imu = (mpu6050_t){&b->i2c, MPU6050_ADDR};
  a->oled = (ssd1306_t){&b->i2c, SSD1306_ADDR};
  a->sd = (sdcard_t){.bus = &b->spi};
  a->pan = (servo_t){&b->pwm_pan, 0};
  a->tilt = (servo_t){&b->pwm_tilt, 0};
  out_sink = b->write;
  a->st_imu.name = "imu";
  a->st_pot.name = "pot";
  a->st_rec.name = "rec_play";
  a->st_oled.name = "oled";
  a->st_tele.name = "telemetry";
  a->st_cmd.name = "cmd";
  a->st_btn.name = "button";
  a->st_loop.name = "loop";
  a->op_sd_w.name = "sd_write_block";
  a->op_sd_r.name = "sd_read_block";
  a->op_page.name = "oled_page";
  a->lat_btn.name = "btn_latency";
  a->lat_cmd.name = "cmd_latency";
}

uint32_t app_us(app_t *a)
{
  return a->b->micros();
}

void app_evt(app_t *a, uint16_t id, uint16_t arg)
{
  uint32_t t = app_us(a);
  if (a->b->crit)
    a->b->crit(1);
  a->evt[a->evt_n++ % APP_EVT_N] = (app_evt_t){t, id, arg};
  if (a->b->crit)
    a->b->crit(0);
}

const char *app_mode_str(app_mode_t m)
{
  static const char *n[] = {"LIVE", "REC", "PLAY"};
  return n[m];
}

static int16_t to_deg(int32_t v, int32_t unit)
{
  return (int16_t)((v + (v < 0 ? -unit / 2 : unit / 2)) / unit);
}

static int16_t clamp16(int32_t v)
{
  return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

/* бар'єр компілятора: буфер блоку передається між задачами через sdr.busy */
#define BARRIER() __asm__ volatile("" ::: "memory")

static status_t sd_io(app_t *a, int write, uint8_t buf, uint16_t seq)
{
  perf_stat_t *st = write ? &a->op_sd_w : &a->op_sd_r;
  app_evt(a, write ? EVT_SD_W : EVT_SD_R, seq);
  a->b->probe(PROBE_LONG, 1);
  uint32_t t = a->b->cycles();
  status_t s = write ? sd_write_block(&a->sd, REC_LBA0 + seq, (const uint8_t *)&a->blk[buf])
                     : sd_read_block(&a->sd, REC_LBA0 + seq, (uint8_t *)&a->blk[buf]);
  perf_add(st, a->b->cycles() - t);
  a->b->probe(PROBE_LONG, 0);
  app_evt(a, write ? EVT_SD_W_DONE : EVT_SD_R_DONE, (uint16_t)-s);
  a->sd_st = s;
  return s;
}

/* 0 – попередній запит ще виконується */
static int sd_submit(app_t *a, int write, uint8_t buf, uint16_t seq)
{
  if (a->sdr.busy)
    return 0;
  a->sdr.write = (uint8_t)write;
  a->sdr.buf = buf;
  a->sdr.seq = seq;
  BARRIER();
  a->sdr.busy = 1;
  if (a->kick)
    a->kick();
  return 1;
}

void app_sd_step(app_t *a)
{
  if (!a->sdr.busy)
    return;
  a->sdr.st = sd_io(a, a->sdr.write, a->sdr.buf, a->sdr.seq);
  BARRIER();
  a->sdr.busy = 0;
}

static int rec_write(app_t *a)
{
  rec_seal(&a->blk[a->cur]);
  if (!sd_submit(a, 1, a->cur, a->seq))
    return 0;
  if (++a->seq >= REC_MAX_BLOCKS) {
    a->rec_full = 1;
    app_evt(a, EVT_REC_FULL, a->seq);
  } else {
    a->cur ^= 1;
    rec_begin(&a->blk[a->cur], a->rec_id, a->seq);
  }
  return 1;
}

int app_rec_scan(app_t *a, uint32_t *samples, rec_check_t *why)
{
  int n = 0;
  rec_block_t *b = &a->blk[0];
  *samples = 0;
  *why = REC_OK;
  for (uint16_t seq = 0; seq < REC_MAX_BLOCKS; seq++) {
    if (sd_read_block(&a->sd, REC_LBA0 + seq, (uint8_t *)b) != ST_OK) {
      *why = REC_IO;
      break;
    }
    if (seq == 0)
      a->rec_id = b->id;
    if ((*why = rec_check(b, a->rec_id, seq)) != REC_OK)
      break;
    n++;
    *samples += b->n;
    if (b->n < REC_PER_BLOCK)
      break;
  }
  return n;
}

/* лише прапорець: перехід виконує задача запису, коли SD вільна */
void app_set_mode(app_t *a, app_mode_t m)
{
  if (m == a->mode)
    return;
  a->mode = m;
  sched_restart(&a->s_rec, a->b->cycles());
  app_evt(a, EVT_MODE, m);
}

/* 0 – ще чекаємо SD (запис неповного блоку) */
static int rec_apply(app_t *a)
{
  if (a->sdr.busy)
    return 0;
  if (a->rmode == MODE_REC && a->sd_ok && !a->rec_full && a->blk[a->cur].n) {
    rec_write(a);
    return 0;
  }
  a->rmode = a->mode;
  if (a->rmode == MODE_REC) {
    a->rec_id = (uint16_t)(a->b->cycles() | 1);
    a->seq = 0;
    a->cur = 0;
    a->rec_full = 0;
    a->rec_samples = 0;
    rec_begin(&a->blk[0], a->rec_id, 0);
  } else if (a->rmode == MODE_PLAY) {
    a->seq = a->play_i = 0;
    a->cur = 0;
    a->play_samples = 0;
    a->play_ok = 0;
    a->play_wait = (uint8_t)(a->sd_ok && sd_submit(a, 0, 0, 0));
  }
  return 1;
}

static void imu_task(app_t *a)
{
  const board_t *b = a->b;
  b->probe(PROBE_IMU, 1);
  a->imu_st = mpu6050_read(&a->imu, &a->raw);
  uint32_t now = b->cycles();
  if (a->imu_st == ST_OK) {
    int32_t ax = mpu6050_accel_mg(a->raw.ax), ay = mpu6050_accel_mg(a->raw.ay), az = mpu6050_accel_mg(a->raw.az);
    int32_t ap = teleop_atan2_mdeg(ax, az), ar = teleop_atan2_mdeg(ay, az);
    if (a->imu_fault)
      app_evt(a, EVT_IMU_OK, (uint16_t)a->fails);
    a->fails = a->imu_fault = 0;
    if (!a->imu_seen) {
      a->pitch_m = ap;
      a->roll_m = ar;
      a->imu_seen = 1;
      app_evt(a, EVT_IMU_FIRST, 0);
    } else {
      uint32_t dt = (now - a->imu_t) / a->cpu;
      /* pitch = atan2(ax, az) зростає при обертанні проти осі Y */
      a->pitch_m = teleop_comp_mdeg(a->pitch_m, -mpu6050_gyro_mdps(a->raw.gy), dt, ap);
      a->roll_m = teleop_comp_mdeg(a->roll_m, mpu6050_gyro_mdps(a->raw.gx), dt, ar);
    }
    a->imu_t = now;
    a->pitch = to_deg(a->pitch_m - a->pitch_off, 1000);
    a->roll = to_deg(a->roll_m - a->roll_off, 1000);
  } else if (++a->fails >= APP_IMU_FAIL_MAX && !a->imu_fault) {
    a->imu_fault = 1;
    app_evt(a, EVT_IMU_FAIL, (uint16_t)-a->imu_st);
  }
  if (a->mode != MODE_PLAY) {
    if (a->imu_fault) {
      servo_set_deg(&a->pan, 0);
      servo_set_deg(&a->tilt, 0);
    } else if (a->imu_st == ST_OK) {
      servo_set_deg(&a->pan, teleop_follow(a->pan.deg, a->roll, a->dz));
      servo_set_deg(&a->tilt, teleop_follow(a->tilt.deg, a->pitch, a->dz));
    }
  }
  b->probe(PROBE_IMU, 0);
}

static void pot_task(app_t *a)
{
  uint16_t v = a->b->adc_pot();
  if (v != ADC_ERROR)
    a->dz = teleop_deadzone_deg(v);
}

static void rec_task(app_t *a)
{
  if (a->rec_full || !a->sd_ok)
    return;
  /* блок заповнено, а попередній ще пишеться: відлік втрачено */
  if (a->blk[a->cur].n == REC_PER_BLOCK && !rec_write(a)) {
    a->rec_lost++;
    return;
  }
  a->rec_samples++;
  if (rec_add(&a->blk[a->cur], clamp16((a->pitch_m - a->pitch_off) / 10), clamp16((a->roll_m - a->roll_off) / 10)))
    rec_write(a);
}

/* blk[cur] відтворюється, наступний блок (або нульовий після останнього) читається в blk[cur ^ 1] */
static void play_task(app_t *a)
{
  if (a->play_wait) {
    if (a->sdr.busy) {
      a->play_under += a->play_ok;
      return;
    }
    a->play_wait = 0;
    rec_block_t *b = &a->blk[a->cur];
    if (a->seq == 0)
      a->rec_id = b->id;
    if (a->sdr.st != ST_OK || rec_check(b, a->rec_id, a->seq) != REC_OK) {
      a->play_ok = 0;
      if (a->seq)
        a->play_wait = (uint8_t)sd_submit(a, 0, a->cur, a->seq = 0);
      return;
    }
    a->play_ok = 1;
    sd_submit(a, 0, a->cur ^ 1, b->n == REC_PER_BLOCK && a->seq + 1 < REC_MAX_BLOCKS ? a->seq + 1 : 0);
  }
  if (!a->play_ok)
    return;
  rec_block_t *b = &a->blk[a->cur];
  servo_set_deg(&a->pan, to_deg(b->s[a->play_i][1], 100));
  servo_set_deg(&a->tilt, to_deg(b->s[a->play_i][0], 100));
  a->play_samples++;
  if (++a->play_i < b->n)
    return;
  a->play_i = 0;
  a->seq = a->sdr.seq;
  a->cur ^= 1;
  a->play_wait = 1;
}

static void ui_lines(app_t *a, char l[UI_LINES][UI_COLS + 1])
{
  fmt_sn(l[0], UI_COLS + 1, "MODE %s", app_mode_str(a->mode));
  fmt_sn(l[1], UI_COLS + 1, "P %d R %d", a->pitch, a->roll);
  fmt_sn(l[2], UI_COLS + 1, "DZ %d", a->dz);
  if (a->imu_fault)
    fmt_sn(l[3], UI_COLS + 1, "IMU FAIL");
  else if (!a->sd_ok)
    fmt_sn(l[3], UI_COLS + 1, "SD ERR");
  else if (a->mode == MODE_REC)
    fmt_sn(l[3], UI_COLS + 1, a->rec_full ? "SD FULL" : "SD REC %luS", (unsigned long)a->rec_samples / 50);
  else if (a->mode == MODE_PLAY)
    fmt_sn(l[3], UI_COLS + 1, a->play_ok || a->play_wait ? "SD PLAY %luS" : "SD EMPTY", (unsigned long)a->play_samples / 50);
  else
    fmt_sn(l[3], UI_COLS + 1, "SD OK");
}

/* лише змінені рядки: кожна сторінка – 131 байт по I2C */
static void oled_task(app_t *a)
{
  char l[UI_LINES][UI_COLS + 1];
  uint8_t cols[SSD1306_W];
  if (!a->oled_ok)
    return;
  ui_lines(a, l);
  for (int i = 0; i < UI_LINES; i++) {
    if (!strcmp(l[i], a->ui[i]))
      continue;
    strcpy(a->ui[i], l[i]);
    ui_render(l[i], cols);
    a->b->probe(PROBE_LONG, 1);
    uint32_t t = a->b->cycles();
    ssd1306_page(&a->oled, (uint8_t)(i * 2), cols);
    perf_add(&a->op_page, a->b->cycles() - t);
    a->b->probe(PROBE_LONG, 0);
  }
}

static void tele_task(app_t *a)
{
  out("T t_ms=%lu mode=%s pitch=%d roll=%d dz=%d pan_us=%u tilt_us=%u imu=%s load=%u\r\n",
         (unsigned long)a->b->millis(), app_mode_str(a->mode), a->pitch, a->roll, a->dz, servo_get_us(&a->pan),
         servo_get_us(&a->tilt), a->imu_fault ? "FAIL" : "OK", a->load);
}

/* 5 Гц при відмові IMU (FR-12), інакше 1 Гц */
static void led_task(app_t *a)
{
  if (a->imu_fault || ++a->led_n >= 5) {
    a->led_n = 0;
    a->led_on ^= 1;
    a->b->led(a->led_on);
  }
}

/* антидребезг: спад рахується, якщо перед ним лінія була спокійна 30 мс */
static int btn_task(app_t *a)
{
  uint32_t t, gap;
  if (!a->b->btn_take(&t, &gap))
    return 0;
  if (gap < APP_DEBOUNCE_MS * 1000u * a->cpu) {
    a->btn_ignored++;
    return 0;
  }
  a->b->probe(PROBE_REACT, 1);
  perf_add(&a->lat_btn, a->b->cycles() - t);
  a->btn_ok++;
  app_evt(a, EVT_BTN, (uint16_t)a->btn_ok);
  app_set_mode(a, (app_mode_t)((a->mode + 1) % 3));
  a->b->probe(PROBE_REACT, 0);
  return 1;
}

void app_start(app_t *a)
{
  uint8_t blank[SSD1306_W] = {0};
  uint32_t samples;
  rec_check_t why;
  for (uint8_t p = 0; p < SSD1306_PAGES && a->oled_ok; p++)
    ssd1306_page(&a->oled, p, blank);
  if (a->sd_ok) {
    int n = app_rec_scan(a, &samples, &why);
    out("REC scan blocks=%d samples=%lu stop=%s\r\n", n, (unsigned long)samples, rec_check_str(why));
  }
  uint32_t now = a->b->cycles();
  sched_init(&a->s_imu, "imu", APP_IMU_MS * 1000u, a->cpu, now);
  sched_init(&a->s_pot, "pot", APP_POT_MS * 1000u, a->cpu, now);
  sched_init(&a->s_rec, "rec_play", APP_REC_MS * 1000u, a->cpu, now);
  sched_init(&a->s_oled, "oled", APP_OLED_MS * 1000u, a->cpu, now);
  sched_init(&a->s_tele, "telemetry", APP_TELE_MS * 1000u, a->cpu, now + APP_TELE_MS * 1000u * a->cpu);
  sched_init(&a->s_led, "led", APP_LED_MS * 1000u, a->cpu, now);
  a->win_t = now;
  a->load_min = 100;
  a->b->counters(&a->cnt0);
  app_evt(a, EVT_LOOP, 0);
}

static void account(app_t *a, perf_stat_t *st, uint32_t t0)
{
  uint32_t d = a->b->cycles() - t0;
  perf_add(st, d);
  a->busy += d;
}

static void imu_run(app_t *a, uint32_t t0)
{
  imu_task(a);
  account(a, &a->st_imu, t0);
}

static void rec_run(app_t *a, uint32_t t0)
{
  if (a->rmode == a->mode || rec_apply(a)) {
    if (a->rmode == MODE_REC)
      rec_task(a);
    else if (a->rmode == MODE_PLAY)
      play_task(a);
  }
  account(a, &a->st_rec, t0);
}

void app_imu_step(app_t *a, uint32_t now)
{
  sched_mark(&a->s_imu, now);
  imu_run(a, now);
}

void app_rec_step(app_t *a, uint32_t now)
{
  if (a->mode == MODE_LIVE && a->rmode == MODE_LIVE)
    return;
  sched_mark(&a->s_rec, now);
  rec_run(a, now);
}

void app_ui_step(app_t *a)
{
  const board_t *b = a->b;
  uint32_t t;
  if (sched_due(&a->s_pot, t = b->cycles())) {
    pot_task(a);
    account(a, &a->st_pot, t);
  }
  if (sched_due(&a->s_oled, t = b->cycles())) {
    oled_task(a);
    account(a, &a->st_oled, t);
  }
  if (sched_due(&a->s_tele, t = b->cycles())) {
    tele_task(a);
    account(a, &a->st_tele, t);
  }
  if (sched_due(&a->s_led, b->cycles()))
    led_task(a);
}

void app_btn_step(app_t *a)
{
  uint32_t t = a->b->cycles();
  if (btn_task(a))
    account(a, &a->st_btn, t);
}

void app_cmd_step(app_t *a)
{
  uint32_t t;
  while (t = a->b->cycles(), cmd_feed(a))
    account(a, &a->st_cmd, t);
}

void app_poll(app_t *a)
{
  const board_t *b = a->b;
  uint32_t t0 = b->cycles(), t;

  app_btn_step(a);
  t = b->cycles();
  if (cmd_feed(a))
    account(a, &a->st_cmd, t);
  if (sched_due(&a->s_imu, t = b->cycles()))
    imu_run(a, t);
  if ((a->mode != MODE_LIVE || a->rmode != MODE_LIVE) && sched_due(&a->s_rec, t = b->cycles()))
    rec_run(a, t);
  app_sd_step(a);
  app_ui_step(a);

  t = b->cycles();
  perf_add(&a->st_loop, t - t0);
  /* завантаження CPU за вікно 1 с: лише задачі, що виконали роботу */
  uint32_t win = t - a->win_t;
  if (win >= a->cpu * 1000000u) {
    a->load = (uint8_t)(a->busy / (win / 100));
    if (a->load < a->load_min)
      a->load_min = a->load;
    if (a->load > a->load_max)
      a->load_max = a->load;
    a->busy = 0;
    a->win_t = t;
  }
}

void app_stat_line(const app_t *a, const char *kind, const perf_stat_t *s)
{
  out("%s name=%s n=%lu min_us=%lu avg_us=%lu max_us=%lu\r\n", kind, s->name, (unsigned long)s->n,
         (unsigned long)(s->min / a->cpu), (unsigned long)(perf_avg(s) / a->cpu), (unsigned long)(s->max / a->cpu));
}

static void jit_line(const app_t *a, const sched_t *s)
{
  const uint32_t *h = s->hist;
  out("JIT name=%s period_us=%lu n=%lu min_us=%ld max_us=%ld missed=%lu hist=%lu,%lu,%lu,%lu,%lu,%lu\r\n", s->name,
         (unsigned long)(s->period / a->cpu), (unsigned long)s->n, (long)(s->jmin / (int32_t)a->cpu),
         (long)(s->jmax / (int32_t)a->cpu), (unsigned long)s->missed, (unsigned long)h[0], (unsigned long)h[1],
         (unsigned long)h[2], (unsigned long)h[3], (unsigned long)h[4], (unsigned long)h[5]);
}

void app_stats(app_t *a)
{
  const perf_stat_t *task[] = {&a->st_imu, &a->st_pot, &a->st_rec, &a->st_oled, &a->st_tele,
                               &a->st_cmd, &a->st_btn, &a->st_loop};
  const perf_stat_t *op[] = {&a->op_sd_w, &a->op_sd_r, &a->op_page};
  const sched_t *jit[] = {&a->s_imu, &a->s_rec, &a->s_oled, &a->s_tele};
  board_counters_t c;
  board_mem_t m;
  a->b->counters(&c);
  a->b->mem(&m);
  out("STATS fw=%s t_ms=%lu mode=%s\r\n", fw_rev, (unsigned long)a->b->millis(), app_mode_str(a->mode));
  for (unsigned i = 0; i < sizeof task / sizeof *task; i++)
    app_stat_line(a, "STAT", task[i]);
  for (unsigned i = 0; i < sizeof op / sizeof *op; i++)
    app_stat_line(a, "OP", op[i]);
  app_stat_line(a, "LAT", &a->lat_btn);
  app_stat_line(a, "LAT", &a->lat_cmd);
  for (unsigned i = 0; i < sizeof jit / sizeof *jit; i++)
    jit_line(a, jit[i]);
  out("LOAD last=%u min=%u max=%u\r\n", a->load, a->load_min, a->load_max);
  out("RX bytes=%lu dropped=%lu ore=%lu cmds=%lu\r\n", (unsigned long)(c.rx_bytes - a->cnt0.rx_bytes),
         (unsigned long)(c.rx_dropped - a->cnt0.rx_dropped), (unsigned long)(c.rx_ore - a->cnt0.rx_ore),
         (unsigned long)a->cmds);
  out("BTN edges=%lu ok=%lu ignored=%lu\r\n", (unsigned long)(c.btn_edges - a->cnt0.btn_edges),
         (unsigned long)a->btn_ok, (unsigned long)a->btn_ignored);
  out("REC lost=%lu under=%lu\r\n", (unsigned long)a->rec_lost, (unsigned long)a->play_under);
  out("MEM stack_used=%lu stack_size=%lu heap_arena=%lu heap_used=%lu\r\n", (unsigned long)m.stack_used,
         (unsigned long)m.stack_size, (unsigned long)m.heap_arena, (unsigned long)m.heap_used);
  out("STATS END\r\n");
}

void app_stats_reset(app_t *a)
{
  perf_stat_t *s[] = {&a->st_imu, &a->st_pot, &a->st_rec, &a->st_oled, &a->st_tele, &a->st_cmd, &a->st_btn,
                      &a->st_loop, &a->op_sd_w, &a->op_sd_r, &a->op_page, &a->lat_btn, &a->lat_cmd};
  sched_t *j[] = {&a->s_imu, &a->s_pot, &a->s_rec, &a->s_oled, &a->s_tele, &a->s_led};
  for (unsigned i = 0; i < sizeof s / sizeof *s; i++)
    perf_clear(s[i]);
  for (unsigned i = 0; i < sizeof j / sizeof *j; i++)
    sched_clear(j[i]);
  a->load_min = 100;
  a->load_max = 0;
  a->btn_ok = a->btn_ignored = a->cmds = 0;
  a->rec_lost = a->play_under = 0;
  a->b->counters(&a->cnt0);
}

void app_evt_dump(app_t *a)
{
  uint32_t first = a->evt_n > APP_EVT_N ? a->evt_n - APP_EVT_N : 0;
  for (uint32_t i = first; i < a->evt_n; i++) {
    const app_evt_t *e = &a->evt[i % APP_EVT_N];
    out("EVT t_us=%lu name=%s arg=%u\r\n", (unsigned long)e->t_us, evt_name[e->id], e->arg);
  }
  out("EVT END n=%lu\r\n", (unsigned long)a->evt_n);
  a->evt_n = 0;
}
