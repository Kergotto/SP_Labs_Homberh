#ifndef PERF_H
#define PERF_H

#include <stdint.h>

/* усі величини – у тактах ядра; у мкс переводяться лише під час виводу */
typedef struct {
  const char *name;
  uint32_t n, min, max;
  uint64_t sum;
} perf_stat_t;

/* межі гістограми |джитера|, мкс: ≤100, ≤1000, ≤5000, ≤20000, ≤50000, більше */
#define PERF_HIST 6

typedef struct {
  const char *name;
  uint32_t period, next, last, cpu;
  uint32_t n, missed;
  int32_t jmin, jmax;
  uint8_t fresh;
  uint32_t hist[PERF_HIST];
} sched_t;

void perf_add(perf_stat_t *s, uint32_t v);
uint32_t perf_avg(const perf_stat_t *s);
void perf_clear(perf_stat_t *s);

/* cpu – тактів на мкс */
void sched_init(sched_t *t, const char *name, uint32_t period_us, uint32_t cpu, uint32_t now);
/* 1, якщо настав час; рахує джитер старту і пропущені запуски */
int sched_due(sched_t *t, uint32_t now);
void sched_clear(sched_t *t);
/* перезапуск сітки без пропусків і джитера (задача була вимкнена) */
void sched_restart(sched_t *t, uint32_t now);
/* задача ОС: запуск у момент now (після vTaskDelayUntil); пропуски – цілі періоди між запусками */
void sched_mark(sched_t *t, uint32_t now);
uint32_t sched_hist_bin(uint32_t abs_us);

#endif
