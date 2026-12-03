/* єдине місце, де відомі піни, хендли HAL і регістри */
#include <stdio.h>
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

int __io_putchar(int ch)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
  return ch;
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
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_MS)
      return ST_BUS;
  i2c->ISR = I2C_ISR_TXE;
  i2c->CR2 = (uint32_t)addr << 1 | (uint32_t)n << I2C_CR2_NBYTES_Pos | I2C_CR2_AUTOEND | I2C_CR2_START;
  /* модель Wokwi знімає TXIS із затримкою: пишемо, лише коли TXDR справді порожній (TXE) */
  for (uint16_t left = n; !(i2c->ISR & I2C_ISR_STOPF);) {
    if (left && (i2c->ISR & (I2C_ISR_TXIS | I2C_ISR_TXE)) == (I2C_ISR_TXIS | I2C_ISR_TXE)) {
      i2c->TXDR = *d++;
      left--;
    }
    if (HAL_GetTick() - t0 > I2C_TIMEOUT_N(n))
      return ST_TIMEOUT;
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
  return s == HAL_TIMEOUT ? ST_TIMEOUT : ST_BUS;
}

static status_t spi_xfer(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n)
{
  uint8_t t, r;
  for (uint16_t i = 0; i < n; i++) {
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

static board_t b = {
  .i2c = {i2c_write, i2c_read, &hi2c1},
  .spi = {spi_xfer, spi_select, &hspi1},
  .pwm_pan = {pwm_set, pwm_get, (void *)TIM_CHANNEL_1},
  .pwm_tilt = {pwm_set, pwm_get, (void *)TIM_CHANNEL_2},
  .adc_pot = adc_pot,
  .button = button,
  .led = led,
  .millis = millis,
};

const board_t *board_init(void)
{
  setvbuf(stdout, NULL, _IONBF, 0);
  HAL_ADCEx_Calibration_Start(&hadc1);
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
  b.sysclk_hz = HAL_RCC_GetSysClockFreq();
  return &b;
}
