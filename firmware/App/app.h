#ifndef APP_H
#define APP_H

#include "board.h"
#include "mpu6050.h"
#include "ssd1306.h"
#include "sdcard.h"
#include "servo.h"
#include "perf.h"
#include "rec.h"
#include "ui.h"

/* періоди задач, мс */
#define APP_IMU_MS       10
#define APP_POT_MS       50
#define APP_REC_MS       20
#define APP_OLED_MS      100
#define APP_TELE_MS      1000
#define APP_LED_MS       100
#define APP_IMU_FAIL_MAX 3
#define APP_DEBOUNCE_MS  30
#define APP_CMD_LEN      32
#define APP_EVT_N        48

typedef enum { MODE_LIVE, MODE_REC, MODE_PLAY } app_mode_t;

enum {
  EVT_BOOT, EVT_SELFTEST, EVT_LOOP, EVT_IMU_FIRST, EVT_BTN, EVT_MODE, EVT_SD_W, EVT_SD_W_DONE, EVT_SD_R,
  EVT_SD_R_DONE, EVT_IMU_FAIL, EVT_IMU_OK, EVT_CMD, EVT_REC_FULL, EVT_ST_ITEM
};

typedef struct {
  uint32_t t_us;
  uint16_t id, arg;
} app_evt_t;

/* запит до задачі SD: його ставить задача запису, виконує задача SD */
typedef struct {
  uint8_t busy, write, buf;
  uint16_t seq;
  status_t st;
} app_sdreq_t;

typedef struct app_s app_t;

struct app_s {
  const board_t *b;
  mpu6050_t imu;
  ssd1306_t oled;
  sdcard_t sd;
  servo_t pan, tilt;
  uint32_t cpu;

  app_mode_t mode;
  mpu6050_raw_t raw;
  status_t imu_st;
  int fails, imu_fault, imu_seen;
  int32_t pitch_m, roll_m, pitch_off, roll_off;
  int16_t pitch, roll, dz;
  uint32_t imu_t;

  int oled_ok, sd_ok;
  status_t sd_st;
  /* подвійний буфер: blk[cur] наповнюється або відтворюється, інший пишеться чи читається */
  rec_block_t blk[2];
  uint8_t cur, play_wait;
  app_mode_t rmode;
  volatile app_sdreq_t sdr;
  void (*kick)(void);
  uint16_t rec_id, seq, play_i;
  int rec_full, play_ok;
  uint32_t rec_samples, play_samples, rec_lost, play_under;
  char ui[UI_LINES][UI_COLS + 1];

  sched_t s_imu, s_pot, s_rec, s_oled, s_tele, s_led;
  perf_stat_t st_imu, st_pot, st_rec, st_oled, st_tele, st_cmd, st_btn, st_loop;
  perf_stat_t op_sd_w, op_sd_r, op_page, lat_btn, lat_cmd;

  uint32_t btn_t_ok, btn_ok, btn_ignored;
  char line[APP_CMD_LEN + 1];
  uint8_t line_n, line_long;
  uint32_t line_t, cmds;

  uint32_t busy, win_t;
  uint8_t load, load_min, load_max;
  app_evt_t evt[APP_EVT_N];
  uint32_t evt_n;
  board_counters_t cnt0;
  uint8_t led_on, led_n;
  /* команди ОС: 1 – оброблено; reset спершу проходить через нього */
  int (*cmd_ext)(app_t *a, const char *cmd, const char *arg, const char *arg2);
};

void app_init(app_t *a, const board_t *b);
/* після самотесту: очищення дисплея, перевірка журналу на SD, планувальник */
void app_start(app_t *a);
/* кроки задач; now – момент пробудження, від нього рахується джитер */
void app_imu_step(app_t *a, uint32_t now);
void app_rec_step(app_t *a, uint32_t now);
void app_sd_step(app_t *a);
void app_ui_step(app_t *a);
void app_btn_step(app_t *a);
void app_cmd_step(app_t *a);
/* усі кроки по черзі в одному потоці (хостові тести) */
void app_poll(app_t *a);

uint32_t app_us(app_t *a);
void app_evt(app_t *a, uint16_t id, uint16_t arg);
void app_set_mode(app_t *a, app_mode_t m);
void app_stats(app_t *a);
void app_stats_reset(app_t *a);
void app_stat_line(const app_t *a, const char *kind, const perf_stat_t *s);
void app_evt_dump(app_t *a);
const char *app_mode_str(app_mode_t m);
/* перевірка журналу на SD: кількість цілих блоків і причина зупинки */
int app_rec_scan(app_t *a, uint32_t *samples, rec_check_t *why);

/* cmd.c: не більше одного рядка за прохід; 1, якщо команду виконано */
int cmd_feed(app_t *a);
void cmd_exec(app_t *a, char *line);

#endif
