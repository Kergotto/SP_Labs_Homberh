#include <string.h>
#include "app.h"
#include "fmt.h"

int cmd_feed(app_t *a)
{
  uint8_t c;
  uint32_t t;
  while (a->b->rx_take(&c, &t)) {
    if (c == '\r')
      continue;
    if (c != '\n') {
      if (a->line_n < APP_CMD_LEN)
        a->line[a->line_n++] = (char)c;
      else
        a->line_long = 1;
      continue;
    }
    a->line[a->line_n] = 0;
    a->line_t = t;
    int run = a->line_n > 0 || a->line_long;
    if (a->line_long)
      out("ERR too_long\r\n");
    else if (run)
      cmd_exec(a, a->line);
    a->line_n = a->line_long = 0;
    if (run)
      return 1;
  }
  return 0;
}

static void status(app_t *a)
{
  out("STATUS mode=%s pitch=%d roll=%d dz=%d imu=%s fails=%d sd=%s rec_s=%lu pan_us=%u tilt_us=%u\r\n",
         app_mode_str(a->mode), a->pitch, a->roll, a->dz, a->imu_fault ? "FAIL" : "OK", a->fails,
         status_str(a->sd_st), (unsigned long)a->rec_samples / 50, servo_get_us(&a->pan), servo_get_us(&a->tilt));
}

/* наступне слово рядка; рядок ріжеться на місці */
static char *word(char **p)
{
  while (**p == ' ')
    (*p)++;
  if (!**p)
    return 0;
  char *w = *p;
  while (**p && **p != ' ')
    (*p)++;
  if (**p)
    *(*p)++ = 0;
  return w;
}

static int set_period(app_t *a, const char *task, const char *ms)
{
  sched_t *s = !strcmp(task, "imu") ? &a->s_imu : !strcmp(task, "oled") ? &a->s_oled
             : !strcmp(task, "tele") ? &a->s_tele : 0;
  int v = 0;
  while (ms && *ms >= '0' && *ms <= '9' && v <= 10000)
    v = v * 10 + *ms++ - '0';
  if (!s || v < 1 || v > 10000)
    return 0;
  s->period = (uint32_t)v * 1000u * a->cpu;
  s->next = a->b->cycles();
  return 1;
}

void cmd_exec(app_t *a, char *line)
{
  perf_add(&a->lat_cmd, a->b->cycles() - a->line_t);
  a->cmds++;
  app_evt(a, EVT_CMD, (uint16_t)a->cmds);
  char *cmd = word(&line), *arg = word(&line), *arg2 = word(&line);
  if (cmd && a->cmd_ext && a->cmd_ext(a, cmd, arg, arg2))
    return;
  if (!cmd) {
    out("ERR unknown\r\n");
  } else if (!strcmp(cmd, "status")) {
    status(a);
  } else if (!strcmp(cmd, "mode") && arg) {
    app_mode_t m = !strcmp(arg, "live") ? MODE_LIVE : !strcmp(arg, "rec") ? MODE_REC
                 : !strcmp(arg, "play") ? MODE_PLAY : (app_mode_t)-1;
    if (m == (app_mode_t)-1) {
      out("ERR mode\r\n");
      return;
    }
    app_set_mode(a, m);
    out("OK mode=%s\r\n", app_mode_str(a->mode));
  } else if (!strcmp(cmd, "zero")) {
    a->pitch_off = a->pitch_m;
    a->roll_off = a->roll_m;
    out("OK zero pitch_off=%ld roll_off=%ld\r\n", (long)a->pitch_off, (long)a->roll_off);
  } else if (!strcmp(cmd, "stats")) {
    app_stats(a);
  } else if (!strcmp(cmd, "reset")) {
    app_stats_reset(a);
    out("OK reset\r\n");
  } else if (!strcmp(cmd, "evt")) {
    app_evt_dump(a);
  } else if (!strcmp(cmd, "period") && set_period(a, arg ? arg : "", arg2)) {
    out("OK period %s=%s\r\n", arg, arg2);
  } else if (!strcmp(cmd, "fault") && arg && !strcmp(arg, "sdreset")) {
    a->b->fault_sd_reset();
    out("OK armed\r\n");
  } else {
    out("ERR unknown\r\n");
  }
}
