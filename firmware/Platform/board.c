/* єдине місце, де відомі піни, хендли HAL і регістри */
#include "main.h"
#include "board.h"

extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c1;
extern SPI_HandleTypeDef hspi1;
extern TIM_HandleTypeDef htim3;
extern UART_HandleTypeDef huart2;

#define I2C_TIMEOUT_MS 10
/* 100 кГц: ~0.09 мс на байт, запас ×3 */
#define I2C_TIMEOUT_N(n) (I2C_TIMEOUT_MS + (uint32_t)(n) / 4)
#define SPI_TIMEOUT_MS 10
#define CYC_PER_MS     48000u
#define RX_N           64
#define STACK_PATTERN  0xDEADBEEFu

static void write(const char *s, uint32_t n)
{
  HAL_UART_Transmit(&huart2, (const uint8_t *)s, (uint16_t)n, HAL_MAX_DELAY);
}

/* у Cortex-M0+ немає DWT CYCCNT: такти = мілісекунди HAL × 48000 + пройдене в поточному періоді SysTick */
static uint32_t cycles(void)
{
  uint32_t ms, v;
  do {
    ms = uwTick;
    v = SysTick->VAL;
  } while (ms != uwTick);
  /* з ISR вищого пріоритету: SysTick уже перезавантажився, а uwTick ще не збільшено */
  if ((SCB->ICSR & SCB_ICSR_PENDSTSET_Msk) && v > SysTick->LOAD / 2)
    ms++;
  return ms * CYC_PER_MS + (SysTick->LOAD - v);
}

static uint32_t micros(void)
{
  uint32_t ms, v;
  do {
    ms = uwTick;
    v = SysTick->VAL;
  } while (ms != uwTick);
  return ms * 1000u + (SysTick->LOAD - v) / (CYC_PER_MS / 1000u);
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

static status_t i2c_read(void *ctx, uint8_t addr, uint8_t *d, uint16_t n)
{
  I2C_HandleTypeDef *h = ctx;
  HAL_StatusTypeDef s = HAL_I2C_Master_Receive(h, (uint16_t)(addr << 1), d, n, I2C_TIMEOUT_N(n));
  if (s == HAL_OK)
    return ST_OK;
  if (HAL_I2C_GetError(h) & HAL_I2C_ERROR_AF)
    return ST_NACK;
  i2c_recover(h->Instance);
  return s == HAL_TIMEOUT ? ST_TIMEOUT : ST_BUS;
}

static volatile uint8_t sd_reset_armed;

static status_t spi_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n)
{
  uint8_t t, r;
  for (uint16_t i = 0; i < n; i++) {
    if (sd_reset_armed && tx && n == 512 && i == n / 2)
      NVIC_SystemReset();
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

/* TIM3: 48 МГц / (PSC + 1) = 1 МГц, тому CCR – ширина імпульсу в мкс */
static void pwm_set(void *ctx, uint16_t us)
{
  __HAL_TIM_SET_COMPARE(&htim3, (uint32_t)(uintptr_t)ctx, us);
}

static uint16_t pwm_get(void *ctx)
{
  return (uint16_t)__HAL_TIM_GET_COMPARE(&htim3, (uint32_t)(uintptr_t)ctx);
}

/* MARK (PA1) = 1 на час перетворення – мітка для логічного аналізатора */
static uint16_t adc_pot(void)
{
  uint16_t v = ADC_ERROR;
  HAL_GPIO_WritePin(MARK_GPIO_Port, MARK_Pin, GPIO_PIN_SET);
  HAL_ADC_Start(&hadc1);
  if (HAL_ADC_PollForConversion(&hadc1, 2) == HAL_OK)
    v = (uint16_t)HAL_ADC_GetValue(&hadc1);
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

/* спільні з ISR дані: індекси кільця пише лише одна сторона, мітки кнопки читаються в критичній секції */
static volatile uint32_t btn_t, btn_gap, btn_last_edge, btn_edges;
static volatile uint8_t btn_pending, btn_high = 1;

/* фронти дребезгу йдуть через ~1 мкс, тож до входу в ISR можуть стояти обидва прапорці EXTI і їхній порядок
   невідомий. Тому спад визначається за рівнем: якщо після попереднього ISR лінія була високою, перший фронт – спад.
   Рівень, прочитаний в ISR на останньому фронті, буває застарілим – основний цикл уточнює його після 30 мс тиші */
void board_btn_irq(void)
{
  uint32_t t = cycles();
  EXTI->RPR1 = BTN_MODE_Pin;
  EXTI->FPR1 = BTN_MODE_Pin;
  if (btn_high && !btn_pending) {
    btn_t = t;
    btn_gap = t - btn_last_edge;
    btn_pending = 1;
  }
  btn_high = (BTN_MODE_GPIO_Port->IDR & BTN_MODE_Pin) != 0;
  btn_last_edge = t;
  btn_edges++;
}

static int btn_take(uint32_t *t, uint32_t *gap)
{
  __disable_irq();
  if (cycles() - btn_last_edge > SystemCoreClock / 1000u * 30u) {
    uint8_t high = (BTN_MODE_GPIO_Port->IDR & BTN_MODE_Pin) != 0;
    /* фронт, що вже стоїть у прапорцях EXTI, обробить ISR зі старим рівнем */
    if (!((EXTI->RPR1 | EXTI->FPR1) & BTN_MODE_Pin))
      btn_high = high;
  }
  int p = btn_pending;
  *t = btn_t;
  *gap = btn_gap;
  btn_pending = 0;
  __enable_irq();
  return p;
}

static struct {
  uint8_t c;
  uint32_t t;
} rx_buf[RX_N];
static volatile uint8_t rx_head, rx_tail;
static volatile uint32_t rx_bytes, rx_dropped, rx_ore;

void board_uart_irq(void)
{
  uint32_t isr = USART2->ISR;
  if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) {
    rx_ore += (isr & USART_ISR_ORE) != 0;
    USART2->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
  }
  if (isr & USART_ISR_RXNE_RXFNE) {
    uint8_t c = (uint8_t)USART2->RDR, h = rx_head, nh = (uint8_t)((h + 1) % RX_N);
    rx_bytes++;
    if (nh == rx_tail) {
      rx_dropped++;
      return;
    }
    rx_buf[h].c = c;
    rx_buf[h].t = cycles();
    rx_head = nh;
  }
}

static int rx_take(uint8_t *c, uint32_t *t)
{
  uint8_t tl = rx_tail;
  if (tl == rx_head)
    return 0;
  *c = rx_buf[tl].c;
  *t = rx_buf[tl].t;
  rx_tail = (uint8_t)((tl + 1) % RX_N);
  return 1;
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
  .rx_take = rx_take,
  .counters = counters,
  .mem = mem,
  .fault_sd_reset = fault_sd_reset,
};

const board_t *board_init(void)
{
  HAL_ADCEx_Calibration_Start(&hadc1);
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
  b.sysclk_hz = HAL_RCC_GetSysClockFreq();
  USART2->CR1 |= USART_CR1_RXNEIE_RXFNEIE;
  return &b;
}
