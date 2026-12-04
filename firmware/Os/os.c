/* організація виконання на FreeRTOS: задачі викликають кроки App, ресурси захищені замками ОС */
#include <string.h>
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "app.h"
#include "fmt.h"
#include "selftest.h"
#include "os.h"

/* без 64-бітного ділення, яке дає pdMS_TO_TICKS для змінних */
#define OS_MS(ms) ((TickType_t)((ms) * configTICK_RATE_HZ / 1000u))
#define RX_Q      64
#define INV_HOLD_MS 30
#define INV_SPIN_MS 200

extern const char fw_rev[];
void xPortSysTickHandler(void);

enum { T_BTN, T_IMU, T_REC, T_CMD, T_SD, T_UI, T_N };

typedef struct {
  uint8_t c;
  uint32_t t;
} rx_item_t;

static void t_btn(void *p);
static void t_imu(void *p);
static void t_rec(void *p);
static void t_cmd(void *p);
static void t_sd(void *p);
static void t_ui(void *p);

/* пріоритет: більше – важливіше; стек у словах */
static const struct {
  TaskFunction_t f;
  const char *name;
  uint16_t words;
  uint8_t prio;
} spec[T_N] = {
  {t_btn, "btn", 96, 6},
  {t_imu, "imu", 128, 5},
  {t_rec, "rec", 96, 4},
  {t_cmd, "cmd", 224, 3},
  {t_sd, "sd", 136, 2},
  {t_ui, "ui", 208, 1},
};

static app_t a;
static board_t ob;
static const board_t *hw;
static TaskHandle_t h[T_N];
static QueueHandle_t q_rx;
static SemaphoreHandle_t lk_mutex, lk_sem, tx_lock;
static SemaphoreHandle_t volatile lk;
static perf_stat_t op_tick = {.name = "os_tick"}, op_ctx = {.name = "ctx_switch"}, op_wait = {.name = "i2c_wait"};
static volatile uint32_t bench_t;
static volatile uint8_t inv_req;
static uint32_t malloc_fail, us0;

/* лічильник run-time stats: мкс від старту планувальника */
uint32_t os_us(void)
{
  return hw ? hw->micros() - us0 : 0;
}

/* Wokwi (C031) не маскує SysTick і PendSV через PRIMASK, і тік витісняє навіть ISR. Тому кожен вхід у ядро
   (критична секція задачі, ISR з викликом FromISR, тік, перемикання контексту) ще й вимикає переривання в NVIC,
   а тік ядра і PendSV усередині відкладаються до виходу. На МК усе це вже робить PRIMASK.
   uwTick росте завжди, інакше cycles() відставав би на період і мітки ISR ішли б назад */
void __real_vPortEnterCritical(void);
void __real_vPortExitCritical(void);
void __real_vTaskSwitchContext(void);
void xPortPendSVHandler(void);
volatile uint32_t os_crit, os_sv_defer;
static uint32_t crit_irq;
static volatile uint8_t tick_owed;

static uint32_t k_lock(void)
{
  uint32_t m = NVIC->ISER[0];
  NVIC->ICER[0] = m;
  os_crit++;
  return m;
}

static void k_unlock(uint32_t m)
{
  if (os_crit == 1)
    while (tick_owed) {
      tick_owed--;
      xPortSysTickHandler();
    }
  if (--os_crit == 0) {
    NVIC->ISER[0] = m;
    if (os_sv_defer) {
      os_sv_defer = 0;
      SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    }
  }
}

void __wrap_vPortEnterCritical(void)
{
  uint32_t m = k_lock();
  if (os_crit == 1)
    crit_irq = m;
  __real_vPortEnterCritical();
}

void __wrap_vPortExitCritical(void)
{
  k_unlock(crit_irq);
  __real_vPortExitCritical();
}

/* усередині PendSV без повтору тіку: борг віддасть наступний тік */
void __wrap_vTaskSwitchContext(void)
{
  uint32_t m = k_lock();
  __real_vTaskSwitchContext();
  os_crit--;
  NVIC->ISER[0] = m;
}

__attribute__((naked)) void PendSV_Handler(void)
{
  __asm volatile(" ldr r0, =os_crit\n ldr r0, [r0]\n cmp r0, #0\n bne 1f\n ldr r0, =xPortPendSVHandler\n bx r0\n"
                 "1: ldr r0, =os_sv_defer\n movs r1, #1\n str r1, [r0]\n bx lr\n .ltorg\n");
}

static void crit(int on)
{
  if (on)
    taskENTER_CRITICAL();
  else
    taskEXIT_CRITICAL();
}

static int btn_take(uint32_t *t, uint32_t *gap)
{
  taskENTER_CRITICAL();
  int p = hw->btn_take(t, gap);
  taskEXIT_CRITICAL();
  return p;
}

/* SysTick спільний: до старту ОС – тік HAL, після – тік ядра, який веде й uwTick */
void SysTick_Handler(void)
{
  if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) {
    HAL_IncTick();
    return;
  }
  uint32_t v0 = SysTick->VAL;
  uwTick += 1000u / configTICK_RATE_HZ;
  if (os_crit) {
    tick_owed++;
    return;
  }
  uint32_t m = k_lock();
  xPortSysTickHandler();
  k_unlock(m);
  /* вибірка, що перетнула перезавантаження SysTick, не враховується */
  uint32_t v1 = SysTick->VAL;
  if (v1 < v0)
    perf_add(&op_tick, v0 - v1);
}

static SemaphoreHandle_t bus_take(void)
{
  SemaphoreHandle_t l = lk;
  uint32_t t = hw->cycles();
  xSemaphoreTake(l, portMAX_DELAY);
  if (xTaskGetCurrentTaskHandle() == h[T_IMU])
    perf_add(&op_wait, hw->cycles() - t);
  return l;
}

static status_t i2c_r(void *ctx, uint8_t addr, uint8_t *d, uint16_t n)
{
  SemaphoreHandle_t l = bus_take();
  status_t s = n & 0x8000u ? hw->i2c.write(ctx, addr, d, n & 0x7FFFu) : hw->i2c.read(ctx, addr, d, n);
  xSemaphoreGive(l);
  return s;
}

/* старший біт довжини – запис */
static status_t i2c_w(void *ctx, uint8_t addr, const uint8_t *d, uint16_t n)
{
  return i2c_r(ctx, addr, (uint8_t *)d, n | 0x8000u);
}

static void tx(const char *s, uint32_t n)
{
  xSemaphoreTake(tx_lock, portMAX_DELAY);
  hw->write(s, n);
  xSemaphoreGive(tx_lock);
}

static int rx_sink(uint8_t c, uint32_t t)
{
  BaseType_t woken = pdFALSE;
  rx_item_t x = {c, t};
  uint32_t m = k_lock();
  int ok = xQueueSendFromISR(q_rx, &x, &woken) == pdTRUE;
  k_unlock(m);
  portYIELD_FROM_ISR(woken);
  return ok;
}

/* перший байт рядка забирає сама задача cmd, коли блокується на черзі */
static rx_item_t rx_held;
static volatile uint8_t rx_has;

static int rx_take(uint8_t *c, uint32_t *t)
{
  rx_item_t x;
  if (rx_has)
    x = rx_held;
  else if (xQueueReceive(q_rx, &x, 0) != pdTRUE)
    return 0;
  rx_has = 0;
  *c = x.c;
  *t = x.t;
  return 1;
}

static void btn_isr(void)
{
  BaseType_t woken = pdFALSE;
  uint32_t m = k_lock();
  vTaskNotifyGiveFromISR(h[T_BTN], &woken);
  k_unlock(m);
  portYIELD_FROM_ISR(woken);
}

static void sd_kick(void)
{
  xTaskNotifyGive(h[T_SD]);
}

/* без наздоганяння, як і в super loop: прострочений період не повторюється. Задача, що не вклалась
   у період (timeout I2C при відмові), спить хоча б тік, інакше нижчі пріоритети голодують */
static void period_wait(TickType_t *last, TickType_t per)
{
  if (xTaskDelayUntil(last, per ? per : 1) == pdFALSE) {
    ulTaskNotifyTake(pdTRUE, 1);
    *last = xTaskGetTickCount();
  }
}

static void t_btn(void *p)
{
  (void)p;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, OS_MS(50));
    if (bench_t) {
      perf_add(&op_ctx, hw->cycles() - bench_t);
      bench_t = 0;
    }
    app_btn_step(&a);
  }
}

static void t_imu(void *p)
{
  (void)p;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    period_wait(&last, OS_MS(a.s_imu.period / a.cpu / 1000u));
    app_imu_step(&a, hw->cycles());
  }
}

static void t_rec(void *p)
{
  (void)p;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    period_wait(&last, OS_MS(APP_REC_MS));
    app_rec_step(&a, hw->cycles());
  }
}

static void t_cmd(void *p)
{
  (void)p;
  for (;;) {
    xQueueReceive(q_rx, &rx_held, portMAX_DELAY);
    rx_has = 1;
    app_cmd_step(&a);
  }
}

static void t_sd(void *p)
{
  (void)p;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    app_sd_step(&a);
  }
}

static void busy_ms(uint32_t ms)
{
  uint32_t t = hw->cycles();
  while (hw->cycles() - t < ms * (hw->sysclk_hz / 1000u)) {
  }
}

/* LOAD – частка часу поза idle за вікно 1 с (run-time stats) */
static void t_ui(void *p)
{
  (void)p;
  TickType_t last = xTaskGetTickCount();
  uint32_t w0 = os_us(), i0 = ulTaskGetIdleRunTimeCounter();
  for (;;) {
    period_wait(&last, OS_MS(10));
    if (inv_req) {
      inv_req = 0;
      SemaphoreHandle_t l = bus_take();
      busy_ms(INV_HOLD_MS);
      xSemaphoreGive(l);
    }
    app_ui_step(&a);
    uint32_t w = os_us() - w0;
    if (w >= 1000000u) {
      uint32_t i = ulTaskGetIdleRunTimeCounter(), idle = i - i0;
      a.load = (uint8_t)(idle >= w ? 0 : (w - idle) / (w / 100));
      if (a.load < a.load_min)
        a.load_min = a.load;
      if (a.load > a.load_max)
        a.load_max = a.load;
      w0 += w;
      i0 = i;
    }
  }
}

static void osop(const perf_stat_t *s)
{
  out("OSOP name=%s n=%lu min_cyc=%lu avg_cyc=%lu max_cyc=%lu\r\n", s->name, (unsigned long)s->n,
      (unsigned long)s->min, (unsigned long)perf_avg(s), (unsigned long)s->max);
}

static void tasks(void)
{
  uint32_t tot = os_us();
  out("TASKS run_us=%lu lock=%s\r\n", (unsigned long)tot, lk == lk_mutex ? "mutex" : "sem");
  for (int i = 0; i <= T_N; i++) {
    TaskHandle_t t = i < T_N ? h[i] : xTaskGetIdleTaskHandle();
    if (!t)
      continue;
    uint32_t r = ulTaskGetRunTimeCounter(t);
    out("TASK name=%s prio=%u stack_words=%u free_min_words=%u run_us=%lu cpu=%lu\r\n", pcTaskGetName(t),
        i < T_N ? spec[i].prio : 0, i < T_N ? spec[i].words : configMINIMAL_STACK_SIZE,
        (unsigned)uxTaskGetStackHighWaterMark(t), (unsigned long)r, (unsigned long)(r / (tot / 100)));
  }
  /* heap_1 не звільняє пам'ять: мінімум за весь час дорівнює поточному залишку */
  out("HEAP free=%u min_ever_free=%u total=%u malloc_failed=%lu\r\n", (unsigned)xPortGetFreeHeapSize(),
      (unsigned)xPortGetFreeHeapSize(), (unsigned)configTOTAL_HEAP_SIZE, (unsigned long)malloc_fail);
  osop(&op_tick);
  osop(&op_ctx);
  osop(&op_wait);
  out("TASKS END\r\n");
}

static void t_bad(void *p)
{
  (void)p;
  /* не 0xA5: таким байтом ядро заповнює стек і за ним шукає переповнення */
  volatile uint8_t buf[256];
  for (unsigned i = 0; i < sizeof buf; i++)
    buf[i] = 0x5A;
  for (;;)
    ulTaskNotifyTake(pdTRUE, 1);
}

static uint32_t num(const char *s)
{
  uint32_t v = 0;
  while (s && *s >= '0' && *s <= '9' && v < 100000u)
    v = v * 10 + (uint32_t)(*s++ - '0');
  return v;
}

/* команди ОС; 0 – передати звичайному обробнику */
static int ext(app_t *ap, const char *cmd, const char *arg, const char *arg2)
{
  (void)ap;
  if (!strcmp(cmd, "reset")) {
    perf_clear(&op_tick);
    perf_clear(&op_ctx);
    perf_clear(&op_wait);
    return 0;
  }
  if (!strcmp(cmd, "tasks")) {
    tasks();
  } else if (!strcmp(cmd, "bench")) {
    for (int i = 0; i < 100; i++) {
      bench_t = hw->cycles();
      xTaskNotifyGive(h[T_BTN]);
    }
    osop(&op_ctx);
  } else if (!strcmp(cmd, "lock") && arg && (!strcmp(arg, "sem") || !strcmp(arg, "mutex"))) {
    SemaphoreHandle_t old = lk;
    xSemaphoreTake(old, portMAX_DELAY);
    lk = arg[0] == 's' ? lk_sem : lk_mutex;
    xSemaphoreGive(old);
    out("OK lock=%s\r\n", arg);
  } else if (!strcmp(cmd, "fault") && arg && !strcmp(arg, "spin")) {
    busy_ms(num(arg2));
    out("OK spin ms=%lu\r\n", (unsigned long)num(arg2));
  } else if (!strcmp(cmd, "fault") && arg && !strcmp(arg, "inv")) {
    /* ui (1) тримає шину, cmd (3) займає CPU, imu (5) чекає на шину */
    inv_req = 1;
    ulTaskNotifyTake(pdTRUE, OS_MS(15));
    busy_ms(INV_SPIN_MS);
    out("OK inv hold_ms=%u spin_ms=%u\r\n", INV_HOLD_MS, INV_SPIN_MS);
  } else if (!strcmp(cmd, "fault") && arg && !strcmp(arg, "heap")) {
    uint32_t n = 0;
    while (xQueueCreate(1, 32))
      n++;
    out("OK heap queues=%lu free=%u\r\n", (unsigned long)n, (unsigned)xPortGetFreeHeapSize());
  } else if (!strcmp(cmd, "fault") && arg && !strcmp(arg, "stack")) {
    /* стек 48 слів проти локального буфера 256 Б; блок перед ним поглинає перезапис */
    int ok = pvPortMalloc(160) && xTaskCreate(t_bad, "bad", 48, NULL, 4, NULL) == pdPASS;
    out(ok ? "OK stack\r\n" : "ERR stack\r\n");
  } else {
    return 0;
  }
  return 1;
}

void vApplicationMallocFailedHook(void)
{
  malloc_fail++;
  out("OS malloc_failed free=%u\r\n", (unsigned)xPortGetFreeHeapSize());
}

void vApplicationStackOverflowHook(TaskHandle_t t, char *name)
{
  (void)t;
  hw->write("FATAL stack overflow in ", 24);
  hw->write(name, strlen(name));
  hw->write("\r\n", 2);
  NVIC_SystemReset();
}

/* GCOVR_EXCL_START */
void os_main(void)
{
  hw = board_init();
  ob = *hw;
  app_init(&a, &ob);
  app_evt(&a, EVT_BOOT, 0);
  out("\r\nMotion-Mirroring Teleoperator | NUCLEO-C031C6 | fw=%s | FreeRTOS %s tick=%u\r\n", fw_rev,
      tskKERNEL_VERSION_NUMBER, configTICK_RATE_HZ);
  selftest_run(&a);
  app_evt(&a, EVT_SELFTEST, 0);
  app_start(&a);

  lk = lk_mutex = xSemaphoreCreateMutex();
  lk_sem = xSemaphoreCreateBinary();
  xSemaphoreGive(lk_sem);
  tx_lock = xSemaphoreCreateMutex();
  q_rx = xQueueCreate(RX_Q, sizeof(rx_item_t));
  for (int i = 0; i < T_N; i++)
    xTaskCreate(spec[i].f, spec[i].name, spec[i].words, NULL, spec[i].prio, &h[i]);
  ob.i2c.write = i2c_w;
  ob.i2c.read = i2c_r;
  ob.write = tx;
  ob.rx_take = rx_take;
  ob.crit = crit;
  ob.btn_take = btn_take;
  out_sink = tx;
  a.kick = sd_kick;
  a.cmd_ext = ext;
  NVIC_SetPriority(USART2_IRQn, 3);
  NVIC_SetPriority(EXTI4_15_IRQn, 3);
  board_hooks(rx_sink, btn_isr);
  us0 = hw->micros();
  vTaskStartScheduler();
  for (;;) {
  }
}
/* GCOVR_EXCL_STOP */
