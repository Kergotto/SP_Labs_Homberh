/* єдине місце, де відомі піни, хендли HAL і регістри */
#include "main.h"
#include "board.h"

extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;
extern TIM_HandleTypeDef htim3;

#define I2C_TIMEOUT_MS 10
/* 100 кГц: ~0.09 мс на байт, запас ×3 */
#define I2C_TIMEOUT_N(n) (I2C_TIMEOUT_MS + (uint32_t)(n) / 4)
#define SPI_TIMEOUT_MS 10
#define CYC_PER_MS     48000u
#define STACK_PATTERN  0xDEADBEEFu

/* регістрами, як HAL_UART_Transmit: TXE на кожен байт, TC наприкінці; бракувало flash для ядра ОС */
static void write(const char *s, uint32_t n)
{
  while (n--) {
    while (!(USART2->ISR & USART_ISR_TXE_TXFNF)) {
    }
    USART2->TDR = (uint8_t)*s++;
  }
  while (!(USART2->ISR & USART_ISR_TC)) {
  }
}

/* у Cortex-M0+ немає DWT CYCCNT: такти = мілісекунди HAL × 48000 + пройдене в поточному періоді SysTick.
   Період SysTick – 1 мс до старту ОС і 1000 / configTICK_RATE_HZ мс після, тому поправка – цілий період */
static uint32_t tick_now(uint32_t *sub)
{
  uint32_t ms, v, pend, load = SysTick->LOAD;
  do {
    ms = uwTick;
    v = SysTick->VAL;
    pend = SCB->ICSR & SCB_ICSR_PENDSTSET_Msk;
  } while (ms != uwTick);
  /* SysTick уже перезавантажився, а uwTick ще не збільшено (ISR того ж або вищого пріоритету): VAL читається
     вдруге, вже з нового періоду. Перевірка лише «VAL > LOAD/2» відставала на період, якщо тік чекав довше */
  if (pend) {
    v = SysTick->VAL;
    ms += (load + 1) / CYC_PER_MS;
  }
  *sub = load - v;
  return ms;
}

static uint32_t cycles(void)
{
  uint32_t sub, ms = tick_now(&sub);
  return ms * CYC_PER_MS + sub;
}

static uint32_t micros(void)
{
  uint32_t sub, ms = tick_now(&sub);
  return ms * 1000u + sub / (CYC_PER_MS / 1000u);
}

static void probe(int id, int on)
{
  static GPIO_TypeDef *const port[] = {PROBE_IMU_GPIO_Port, PROBE_REACT_GPIO_Port, PROBE_LONG_GPIO_Port};
  static const uint16_t pin[] = {PROBE_IMU_Pin, PROBE_REACT_Pin, PROBE_LONG_Pin};
  port[id]->BSRR = on ? pin[id] : (uint32_t)pin[id] << 16;
}

/* після утримання SDA/SCL периферія лишається в BUSY: програмне скидання через PE (RM0490) */
static void i2c_recover(I2C_TypeDef *i2c)
{
  i2c->CR1 &= ~I2C_CR1_PE;
  while (i2c->CR1 & I2C_CR1_PE) {
  }
  i2c->CR1 |= I2C_CR1_PE;
}

/* HAL_I2C_Master_Transmit завантажує TXDR ще до START, і модель Wokwi втрачає перший байт;
   n = 0 – лише адреса (перевірка ACK) */
static status_t i2c_write(void *ctx, uint8_t addr, const uint8_t *d, uint16_t n)
{
  I2C_TypeDef *i2c = ((I2C_HandleTypeDef *)ctx)->Instance;
  uint32_t t0 = HAL_GetTick();
  if (n > 255)
    return ST_BUS;
  while (i2c->ISR & I2C_ISR_BUSY)
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_MS) {
      i2c_recover(i2c);
      return ST_BUS;
    }
  i2c->ISR = I2C_ISR_TXE;
  i2c->CR2 = (uint32_t)addr << 1 | (uint32_t)n << I2C_CR2_NBYTES_Pos | I2C_CR2_AUTOEND | I2C_CR2_START;
  /* модель Wokwi знімає TXIS із затримкою: пишемо, лише коли TXDR справді порожній (TXE) */
  for (uint16_t left = n; !(i2c->ISR & I2C_ISR_STOPF);) {
    if (left && (i2c->ISR & (I2C_ISR_TXIS | I2C_ISR_TXE)) == (I2C_ISR_TXIS | I2C_ISR_TXE)) {
      i2c->TXDR = *d++;
      left--;
    }
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_N(n)) {
      i2c_recover(i2c);
      return ST_TIMEOUT;
    }
  }
  uint32_t nack = i2c->ISR & I2C_ISR_NACKF;
  i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
  return nack ? ST_NACK : ST_OK;
}

/* та сама послідовність, що в HAL_I2C_Master_Receive: START + читання з AUTOEND, RXNE на кожен байт */
static status_t i2c_read(void *ctx, uint8_t addr, uint8_t *d, uint16_t n)
{
  I2C_TypeDef *i2c = ((I2C_HandleTypeDef *)ctx)->Instance;
  uint32_t t0 = HAL_GetTick();
  uint16_t left = n;
  while (i2c->ISR & I2C_ISR_BUSY)
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_MS) {
      i2c_recover(i2c);
      return ST_BUS;
    }
  i2c->CR2 = (uint32_t)addr << 1 | (uint32_t)n << I2C_CR2_NBYTES_Pos | I2C_CR2_RD_WRN | I2C_CR2_AUTOEND | I2C_CR2_START;
  for (;;) {
    uint32_t isr = i2c->ISR;
    if (left && (isr & I2C_ISR_RXNE)) {
      *d++ = (uint8_t)i2c->RXDR;
      left--;
    } else if (isr & I2C_ISR_STOPF) {
      break;
    }
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_N(n)) {
      i2c_recover(i2c);
      return ST_TIMEOUT;
    }
  }
  uint32_t nack = i2c->ISR & I2C_ISR_NACKF;
  i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
  return nack ? ST_NACK : left ? ST_BUS : ST_OK;
}

static volatile uint8_t sd_reset_armed;

static status_t spi_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n)
{
  uint8_t t, r;
  for (uint16_t i = 0; i < n; i++) {
    /* з задачі ОС: спершу назад на MSP, бо модель Wokwi не скидає CONTROL.SPSEL */
    if (sd_reset_armed && tx && n == 512 && i == n / 2) {
      __set_CONTROL(0);
      __ISB();
      NVIC_SystemReset();
    }
    t = tx ? tx[i] : 0xFF;
    HAL_StatusTypeDef s = HAL_SPI_TransmitReceive(ctx, &t, &r, 1, SPI_TIMEOUT_MS);
    if (s != HAL_OK)
      return s == HAL_TIMEOUT ? ST_TIMEOUT : ST_BUS;
    if (rx)
      rx[i] = r;
  }
  return ST_OK;
}

static void spi_select(void *ctx, int on)
{
  (void)ctx;
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void fault_sd_reset(void)
{
  sd_reset_armed = 1;
}

static void crit(int on)
{
  if (on)
    __disable_irq();
  else
    __enable_irq();
}

/* TIM3: 48 МГц / (PSC + 1) = 1 МГц, тому CCR – ширина імпульсу в мкс */
static void pwm_set(void *ctx, uint16_t us)
{
  __HAL_TIM_SET_COMPARE(&htim3, (uint32_t)(uintptr_t)ctx, us);
}

static uint16_t pwm_get(void *ctx)
{
  return (uint16_t)__HAL_TIM_GET_COMPARE(&htim3, (uint32_t)(uintptr_t)ctx);
}

/* ADC регістрами з тими самими налаштуваннями, що в MX_ADC1_Init (тепер не викликається, firmware.ioc):
   PCLK/4, 12 біт, канал IN0, 79.5 такту вибірки */
static int adc_wait(volatile uint32_t *reg, uint32_t mask, uint32_t want)
{
  uint32_t t0 = cycles();
  while ((*reg & mask) != want)
    if (cycles() - t0 > 2u * CYC_PER_MS)
      return 0;
  return 1;
}

static void adc_init(void)
{
  __HAL_RCC_ADC_CLK_ENABLE();
  ADC1->CFGR2 = ADC_CFGR2_CKMODE_1;
  ADC1->SMPR = ADC_SMPR_SMP1_2 | ADC_SMPR_SMP1_1;
  ADC1->CR = ADC_CR_ADVREGEN;
  /* стабілізація регулятора ADC – 20 мкс (LL_ADC_DELAY_INTERNAL_REGUL_STAB_US) */
  for (uint32_t t0 = cycles(); cycles() - t0 < 20u * (CYC_PER_MS / 1000u);) {
  }
  ADC1->CR |= ADC_CR_ADCAL;
  adc_wait(&ADC1->CR, ADC_CR_ADCAL, 0);
  ADC1->ISR = ADC_ISR_CCRDY;
  ADC1->CHSELR = ADC_CHSELR_CHSEL0;
  adc_wait(&ADC1->ISR, ADC_ISR_CCRDY, ADC_ISR_CCRDY);
  ADC1->ISR = ADC_ISR_ADRDY;
  ADC1->CR |= ADC_CR_ADEN;
  adc_wait(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

/* MARK (PA1) = 1 на час перетворення – мітка для логічного аналізатора */
static uint16_t adc_pot(void)
{
  uint16_t v = ADC_ERROR;
  HAL_GPIO_WritePin(MARK_GPIO_Port, MARK_Pin, GPIO_PIN_SET);
  ADC1->ISR = ADC_ISR_EOC | ADC_ISR_EOS | ADC_ISR_OVR;
  ADC1->CR |= ADC_CR_ADSTART;
  if (adc_wait(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC))
    v = (uint16_t)ADC1->DR;
  HAL_GPIO_WritePin(MARK_GPIO_Port, MARK_Pin, GPIO_PIN_RESET);
  return v;
}

static int button(void)
{
  return HAL_GPIO_ReadPin(BTN_MODE_GPIO_Port, BTN_MODE_Pin) == GPIO_PIN_RESET;
}

static void led(int on)
{
  HAL_GPIO_WritePin(LD4_GPIO_Port, LD4_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static uint32_t millis(void)
{
  return HAL_GetTick();
}

/* спільні з ISR дані: мітки кнопки читаються в критичній секції */
static volatile uint32_t btn_t, btn_gap, btn_last_edge, btn_edges;
static volatile uint8_t btn_pending, btn_down;
static int (*rx_sink)(uint8_t c, uint32_t t);
static void (*btn_hook)(void);

void board_hooks(int (*rx)(uint8_t c, uint32_t t), void (*btn)(void))
{
  rx_sink = rx;
  btn_hook = btn;
}

/* фронти дребезгу йдуть через ~1 мкс, і рівень, прочитаний в ISR, буває застарілим. Тому стан кнопки змінює
   лише перший фронт після 30 мс тиші: відпущена → натиснута – це натискання. Задача звіряє стан з лінією в тиші */
void board_btn_irq(void)
{
  uint32_t t = cycles();
  EXTI->RPR1 = BTN_MODE_Pin;
  EXTI->FPR1 = BTN_MODE_Pin;
  int press = 0;
  if ((int32_t)(t - btn_last_edge) > (int32_t)(SystemCoreClock / 1000u * 30u)) {
    btn_down ^= 1;
    press = btn_down && !btn_pending;
  }
  if (press) {
    btn_t = t;
    btn_gap = t - btn_last_edge;
    btn_pending = 1;
  }
  btn_last_edge = t;
  btn_edges++;
  if (press && btn_hook)
    btn_hook();
}

/* PRIMASK відновлюється, а не вмикається: виклик буває всередині критичної секції ОС */
static int btn_take(uint32_t *t, uint32_t *gap)
{
  uint32_t m = __get_PRIMASK();
  __disable_irq();
  if (cycles() - btn_last_edge > SystemCoreClock / 1000u * 30u) {
    uint8_t down = !(BTN_MODE_GPIO_Port->IDR & BTN_MODE_Pin);
    /* фронт, що вже стоїть у прапорцях EXTI, ще не врахований ISR */
    if (!((EXTI->RPR1 | EXTI->FPR1) & BTN_MODE_Pin))
      btn_down = down;
  }
  int p = btn_pending;
  *t = btn_t;
  *gap = btn_gap;
  btn_pending = 0;
  __set_PRIMASK(m);
  return p;
}

static volatile uint32_t rx_bytes, rx_dropped, rx_ore;

void board_uart_irq(void)
{
  uint32_t isr = USART2->ISR;
  if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) {
    rx_ore += (isr & USART_ISR_ORE) != 0;
    USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
  }
  /* черга ОС замість кільця; без неї (до старту задач) байт відкидається */
  if (isr & USART_ISR_RXNE_RXFNE) {
    uint8_t c = (uint8_t)USART2->RDR;
    rx_bytes++;
    if (!rx_sink || !rx_sink(c, cycles()))
      rx_dropped++;
  }
}

static void counters(board_counters_t *c)
{
  c->rx_bytes = rx_bytes;
  c->rx_dropped = rx_dropped;
  c->rx_ore = rx_ore;
  c->btn_edges = btn_edges;
}

extern uint32_t _sstack, _estack, _end;
void *_sbrk(ptrdiff_t incr);

/* до HAL_Init: шаблон від дна резерву стека до поточного кадру */
void board_stack_paint(void)
{
  uint32_t *p = &_sstack, *sp = (uint32_t *)__get_MSP();
  while (p < sp - 16)
    *p++ = STACK_PATTERN;
}

static void mem(board_mem_t *m)
{
  uint32_t *p = &_sstack;
  while (p < &_estack && *p == STACK_PATTERN)
    p++;
  m->stack_used = (uint32_t)((uintptr_t)&_estack - (uintptr_t)p);
  m->stack_size = (uint32_t)((uintptr_t)&_estack - (uintptr_t)&_sstack);
  /* malloc у прошивці немає: heap = скільки _sbrk видав від кінця .bss */
  m->heap_arena = (uint32_t)((uintptr_t)_sbrk(0) - (uintptr_t)&_end);
  m->heap_used = m->heap_arena;
}

static board_t b = {
  .i2c = {i2c_write, i2c_read, &hi2c1},
  .spi = {spi_xfer, spi_select, &hspi1},
  .pwm_pan = {pwm_set, pwm_get, (void *)TIM_CHANNEL_1},
  .pwm_tilt = {pwm_set, pwm_get, (void *)TIM_CHANNEL_2},
  .adc_pot = adc_pot,
  .button = button,
  .led = led,
  .millis = millis,
  .micros = micros,
  .write = write,
  .cycles = cycles,
  .probe = probe,
  .btn_take = btn_take,
  .counters = counters,
  .mem = mem,
  .fault_sd_reset = fault_sd_reset,
  .crit = crit,
};

const board_t *board_init(void)
{
  adc_init();
  TIM3->CCER |= TIM_CCER_CC1E | TIM_CCER_CC2E;
  TIM3->CR1 |= TIM_CR1_CEN;
  b.sysclk_hz = HAL_RCC_GetSysClockFreq();
  USART2->CR1 |= USART_CR1_RXNEIE_RXFNEIE;
  return &b;
}
