# Архітектура прошивки

![Компонентна діаграма](lab_2/img/component_diagram.png)

## 1. Шари

| Шар | Каталог | Що містить | Чи бачить HAL |
|---|---|---|---|
| Core | `firmware/Core/` | Код CubeMX: `main.c`, `MX_*_Init`, обробники переривань, `*_hal_msp.c` | так (генерується) |
| Platform | `firmware/Platform/` | `board.h` – опис плати як набір інтерфейсів; `board.c` – реалізація над HAL і регістрами | так, **єдиний власний шар із HAL** |
| Devices | `firmware/Devices/` | Драйвери MPU-6050, SSD1306, microSD (SPI), SG90; `bus.h` – інтерфейси шин | ні |
| App | `firmware/App/` | `app.c` – цикл 10 мс, `selftest.c` – самотест, `teleop.c` – математика (atan2 Q15, мертва зона) | ні |
| Drivers | `firmware/Drivers/` | STM32CubeC0 HAL 1.4.1 і CMSIS від ST, не редагуються | – |
| tests | `tests/` | Unity, mock і fake шин, тести Devices/ і App/ на gcc хоста | ні |

Виклик іде зверху вниз: `main()` (Core) після `MX_*_Init` викликає `app_main()` (App); `app_main` бере `board_init()` (Platform) і передає інтерфейси шин у драйвери (Devices).

## 2. Правила залежностей

| Шар | Може включати |
|---|---|
| App | заголовки App/ і Devices/, `board.h`, стандартні `stdint.h stddef.h stdbool.h stdio.h string.h stdlib.h` |
| Devices | лише заголовки Devices/ і ті самі стандартні |
| Platform | будь-що, крім заголовків App/ |

Правила перевіряє [tools/check_layers.py](../tools/check_layers.py): він розбирає всі `#include` у трьох власних шарах і падає з номером рядка при порушенні. Ціль `layers` стоїть першою в `firmware/Makefile`, тому перевірка виконується перед кожною збіркою, локально і в CI:

```
$ make build
layers OK (18 files)
```

Порушення, наприклад `#include "stm32c0xx_hal.h"` у `Devices/mpu6050.c`, зупиняє збірку:

```
Devices/mpu6050.c:3: шар Devices не може включати "stm32c0xx_hal.h"
```

## 3. Інтерфейси шин

Драйвери отримують шину як структуру з вказівниками на функції і контекстом ([Devices/bus.h](../firmware/Devices/bus.h)):

```c
typedef struct {
    status_t (*write)(void *ctx, uint8_t addr, const uint8_t *data, uint16_t len);
    status_t (*read)(void *ctx, uint8_t addr, uint8_t *data, uint16_t len);
    void *ctx;
} i2c_bus_t;

typedef struct {
    status_t (*xfer)(void *ctx, const uint8_t *tx, uint8_t *rx, uint16_t n);
    void (*select)(void *ctx, int on);
    void *ctx;
} spi_bus_t;
```

Наслідки:

- драйвер MPU-6050 не знає, чи під ним I2C1 на C031, I2C1 на F411 чи mock у тесті;
- помилки шини мають один тип `status_t` (`ST_NACK`, `ST_TIMEOUT`, `ST_BUS`, `ST_ID`, `ST_RESP`, `ST_DATA`), і самотест друкує їх текстом через `status_str()`;
- перенесення на іншу плату – це новий `board.c`; Devices/ і App/ не змінюються.

`board_t` ([Platform/board.h](../firmware/Platform/board.h)) збирає все потрібне застосунку: `i2c`, `spi`, `pwm_pan`, `pwm_tilt`, `adc_pot`, `button`, `led`, `millis`, `sysclk_hz`.

## 4. Регенерація CubeMX

- У `main.c` власний код є лише в секціях `USER CODE`: `#include "app.h"` і виклик `app_main()`. Повторна генерація з `firmware.ioc` їх зберігає.
- CubeMX перезаписує `firmware/Projects/Makefile` при кожній генерації. Тому збірка йде через власний [firmware/Makefile](../firmware/Makefile), а згенерований ігнорується git.
- Перевірено: генерація з `firmware.ioc` у headless-режимі CubeMX 6.19 не змінює жодного файлу в Platform/, Devices/, App/.

## 5. Модулі HAL

Збираються лише 13 модулів зі списку `HAL_MODULES` у `firmware/Makefile`; у кожного є прямий виклик у нашому або згенерованому коді.

| Модуль | Що з нього викликається |
|---|---|
| `hal` | `HAL_Init`, `HAL_GetTick` (таймаути шин, `millis`), `HAL_Delay` |
| `hal_cortex` | налаштування SysTick 1 мс і NVIC |
| `hal_rcc` | `HAL_RCC_OscConfig`, `HAL_RCC_ClockConfig`: HSI48 → SYSCLK 48 МГц, затримка Flash 1 WS |
| `hal_rcc_ex` | `HAL_RCCEx_PeriphCLKConfig`: джерело такту I2C1, USART2, ADC |
| `hal_gpio` | SD_CS, MARK, LED, кнопка, альтернативні функції пінів |
| `hal_adc`, `hal_adc_ex` | потенціометр; `HAL_ADCEx_Calibration_Start` у `board_init` |
| `hal_i2c`, `hal_i2c_ex` | `MX_I2C1_Init`, `HAL_I2CEx_ConfigAnalogFilter`/`DigitalFilter`, читання `HAL_I2C_Master_Receive` (запис – напряму через регістри, див. журнал проблем) |
| `hal_spi` | `HAL_SPI_TransmitReceive` для microSD |
| `hal_tim`, `hal_tim_ex` | TIM3 PWM для двох SG90; `HAL_TIMEx_MasterConfigSynchronization` у `MX_TIM3_Init` |
| `hal_uart` | USART2 → VCP, `printf` через `__io_putchar` |

CubeMX вмикає в `stm32c0xx_hal_conf.h` ще `exti`, `dma`, `flash`, `pwr` та розширення `*_ex`. Їх прибрано зі збірки після перевірки: без них прошивка компонується без помилок і виходить байт-у-байт той самий `firmware.hex`. Функції, на які посилаються вимкнені модулі (наприклад, `HAL_DMA_Abort_IT` у шляхах переривання I2C/SPI/UART), ніхто не викликає, і `--gc-sections` прибирає їх разом із посиланнями.

## 6. Збірка

- Власний код (Core, Platform, Devices, App) збирається з `-Wall -Wextra -Werror`: будь-яке попередження ламає збірку.
- Код ST (Drivers, startup, syscalls) збирається з `-w`, бо його не редагуємо.
- `-Os`, `-ffunction-sections -fdata-sections`, `--gc-sections`, `nano.specs`.
- Розмір: text 26 448 B, Flash 26 628 B з 32 KB (81 %), RAM 3 384 B з 12 KB (28 %).

Float-версія `atan2f` з libm займала ~3.8 KB Flash (93 %). Її замінено цілочисловим atan2 у форматі Q15 з поліномом 45t − t(t−1)(14.02 + 3.79t); найбільша похибка 0.59° з округленням, що менше за мертву зону.

## 7. Зафіксовані версії

| Компонент | Версія | Як зафіксовано |
|---|---|---|
| STM32CubeC0 HAL | 1.4.1 | вендорено в `firmware/Drivers/` |
| CMSIS Device C0 | з пакета 1.4.1 | вендорено |
| Unity | 2.6.0 | вендорено в `tests/unity/` з `LICENSE.txt` |
| Базовий образ | `ubuntu:22.04` | `docker/Dockerfile` |
| arm-none-eabi-gcc | 10.3.1 (`15:10.3-2021.07-4`) | версія пакета в `apt-get install` |
| newlib | `3.3.0-1.3` | версія пакета |
| gcc хоста | 11.x (`4:11.2.0-1ubuntu1`) | версія пакета |
| gcovr | `5.0-2` | версія пакета |
| sigrok-cli | `0.7.2-1` | версія пакета |
| wokwi-cli | 0.29.1 | зовнішній інструмент, перевірено на цій версії |
| STM32CubeMX | 6.19 | лише для регенерації з `firmware.ioc` |

## 8. Тести на хості

`make test` збирає Devices/ і App/ звичайним gcc у тому ж Docker-образі разом із тестовими дублями:

| Дубль | Тип | Що робить |
|---|---|---|
| `mock_i2c` | mock | черга очікуваних транзакцій; кожен `write`/`read` звіряється за операцією, адресою, довжиною і байтами; невиконані очікування – провал тесту |
| `fake_sd` | fake | поведінкова модель SD-карти в режимі SPI: CMD0/8/55/41/58/16/17/24, CRC7, busy, v1/v2, SDHC, «мертва» карта |
| `fake_board` | fake | `board_t` з регістровою моделлю MPU-6050, лічильником байтів OLED, NACK на чужі адреси, ШІМ, АЦП, `millis` |

Поріг покриття рядків – 85 % (gcovr `--fail-under-line`), лише для Devices/ і App/. Фактично: 44 тести, 0 відмов; рядки 95.7 % (354/370), гілки 80.9 % (178/220). Усі файли, крім `sdcard.c`, покриті на 100 %. Непокриті 16 рядків `sdcard.c` – це однотипні повернення помилки в середині послідовності: `return s` після помилки шини на кожному кроці ініціалізації, неправильний R1 на CMD55/CMD58/CMD16 і таймаути токена й busy. Кожен клас помилки покрито хоча б одним тестом (немає карти – таймаут, неправильний R1 на CMD0, ACMD41 ніколи не готова, карта відхиляє запис, невідома відповідь при читанні). Обґрунтування порогу 85 %: нижче нього лишилася б непокритою ціла функція або клас помилок; вимога 100 % змусила б писати по тесту на кожне повторення того самого `return`, не перевіряючи нічого нового. `app_main()` – нескінченний цикл, виключений з покриття (`GCOVR_EXCL_START/STOP`) і перевіряється в Wokwi через `make flash`.

## 9. CI

[.github/workflows/ci.yml](../.github/workflows/ci.yml) запускається на кожен pull request і push у `main`: `make image` → `make build` (перевірка шарів, `-Werror`) → `make test` (тести і поріг покриття) → артефакти `firmware.elf`, `firmware.hex`, `coverage.txt`.
