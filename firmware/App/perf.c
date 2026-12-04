#include "perf.h"

void perf_add(perf_stat_t *s, uint32_t v)
{
  if (s->n == 0 || v < s->min)
    s->min = v;
  if (v > s->max)
    s->max = v;
  s->sum += v;
  s->n++;
}

/* без 64-бітного ділення (~0.9 КБ бібліотеки на M0+): сума зсувається до 32 біт, частка – назад */
uint32_t perf_avg(const perf_stat_t *s)
{
  uint64_t sum = s->sum;
  uint32_t k = 0;
  while (sum >> 32) {
    sum >>= 1;
    k++;
  }
  return s->n ? ((uint32_t)sum / s->n) << k : 0;
}

void perf_clear(perf_stat_t *s)
{
  *s = (perf_stat_t){.name = s->name};
}

uint32_t sched_hist_bin(uint32_t abs_us)
{
  static const uint32_t edge[PERF_HIST - 1] = {100, 1000, 5000, 20000, 50000};
  uint32_t i = 0;
  while (i < PERF_HIST - 1 && abs_us > edge[i])
    i++;
  return i;
}

void sched_init(sched_t *t, const char *name, uint32_t period_us, uint32_t cpu, uint32_t now)
{
  *t = (sched_t){.name = name, .period = period_us * cpu, .cpu = cpu, .next = now};
}

void sched_clear(sched_t *t)
{
  t->n = t->missed = 0;
  t->jmin = t->jmax = 0;
  for (int i = 0; i < PERF_HIST; i++)
    t->hist[i] = 0;
}

void sched_restart(sched_t *t, uint32_t now)
{
  t->next = now;
  t->last = now - t->period;
  t->fresh = 1;
}

static void jitter(sched_t *t, uint32_t now)
{
  if (t->n && !t->fresh) {
    int32_t j = (int32_t)(now - t->last - t->period);
    if (t->n == 1 || j < t->jmin)
      t->jmin = j;
    if (t->n == 1 || j > t->jmax)
      t->jmax = j;
    t->hist[sched_hist_bin((uint32_t)(j < 0 ? -j : j) / t->cpu)]++;
  }
  t->n++;
  t->last = now;
  t->fresh = 0;
}

void sched_mark(sched_t *t, uint32_t now)
{
  uint32_t d = now - t->last;
  if (t->n && !t->fresh && d > t->period + t->period / 2)
    t->missed += (d + t->period / 2) / t->period - 1;
  jitter(t, now);
}

int sched_due(sched_t *t, uint32_t now)
{
  if ((int32_t)(now - t->next) < 0)
    return 0;
  jitter(t, now);
  t->next += t->period;
  /* без наздоганяння: момент, що минув, поки задача чекала, – пропущений запуск */
  while ((int32_t)(now - t->next) >= 0) {
    t->next += t->period;
    t->missed++;
  }
  return 1;
}
