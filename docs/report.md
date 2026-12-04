# Звіт з лабораторної роботи №1

**Дисципліна:** Системне програмування вбудованих систем  
**Тема:** Налаштування середовища розробки та bring-up STM32-платформи  
**Проєкт:** Motion-Mirroring Teleoperator (форма B, Wokwi)  
**Виконав:** Гомберг Кирило Вячеславович, ІО-35, номер у списку 3, залікова книжка 3503  
**Перевірив:** Гордієнко Нікіта Юрійович

PDF-версія з титульним аркушем: [report.pdf](report.pdf).

**Репозиторій:** https://github.com/Kergotto/SP_Labs_Homberh  
**Pull request:** https://github.com/Kergotto/SP_Labs_Homberh/pull/1

## 1 Мета лабораторної роботи

На старті мета виглядала як «поставити тулчейн і отримати hello по UART». У процесі вона уточнилася так:

- зібрати відтворюваний конвеєр: `make build` компілює прошивку в Docker-контейнері, `make flash` запускає її в симуляторі Wokwi і сам вирішує, пройшов запуск чи ні, `make monitor` відкриває UART;
- згенерувати ініціалізацію всієї периферії проєкту (USART2, I²C1, SPI1, ADC1, TIM3 PWM, GPIO) у STM32CubeMX на рівні HAL і довести по UART, що кожна ініціалізація повертає HAL_OK;
- переконатися логічним аналізатором, що шини I²C і SPI справді працюють, а не лише повертають HAL_OK, і що пристрої відповідають (WHO_AM_I MPU-6050, ACK дисплея, R1 картки microSD);
- дослідити компоненти за datasheet і сформулювати PRD проєкту Motion-Mirroring Teleoperator (проєкт 6 з каталогу).

Головне уточнення наприкінці: HAL_OK не означає, що транзакція правильна. Одну помилку (на шину йшла не та адреса регістра) показав лише логічний аналізатор, хоча всі виклики HAL повертали HAL_OK (проблема 7).

## 2 Вихідні дані

Роботу виконано індивідуально за формою B (симулятор Wokwi), тому таблиці розподілу обов'язків немає. Wokwi не моделює STM32F4: з плат STM32 він підтримує лише C031, L031 і F103 (див. [12]). Тому цільова плата – NUCLEO-C031C6 (Cortex-M0+, 48 МГц, 32 КБ Flash, 12 КБ RAM). Це та сама плата Nucleo-64 (MB1717), що й F411RE, з тим самим розташуванням роз'ємів Arduino, тож у ЛР з реальним залізом схема переноситься без змін. W25Q64 у Wokwi теж немає, його замінено картою microSD на тій самій шині SPI.

Таблиця 1 – Компоненти схеми Wokwi і їх підключення

| Компонент | Інтерфейс | Піни STM32 (Arduino) | Призначення в проєкті |
|---|---|---|---|
| MPU-6050 | I²C1, 0x68 | PB8 SCL (D15), PB9 SDA (D14) | Нахил кисті оператора (FR-01, FR-02) |
| SSD1306 OLED | I²C1, 0x3C | PB8, PB9 | Режим, кути, стан SD (FR-09) |
| 2 × сервопривід | TIM3 CH1/CH2 PWM | PA6 (D12), PA7 (D11) | Пан-тілт платформа (FR-03) |
| Потенціометр | ADC1 IN0 | PA0 (A0) | Мертва зона 0–10° (FR-04) |
| Кнопка MODE | GPIO, pull-up | PA10 (D2) | LIVE / RECORD / PLAYBACK (FR-06) |
| microSD | SPI1 + CS | PB3 SCK, PB4 MISO, PB5 MOSI, PB0 CS | Запис траєкторії (FR-07, FR-08) |
| ST-LINK VCP | USART2 115200 8N1 | PA2 TX, PA3 RX | Лог і команди (FR-10) |
| Логічний аналізатор | 8 каналів | D0–D7: SCL, SDA, SCK, MOSI, SD_CS, PWM_PAN, UART_TX, LED | Перевірка шин, запис у VCD |

Обґрунтування кожного параметра з посиланням на сторінку datasheet – у [docs/hardware-components.md](https://github.com/Kergotto/SP_Labs_Homberh/blob/main/docs/hardware-components.md), вимоги до продукту – у [docs/PRD.md](https://github.com/Kergotto/SP_Labs_Homberh/blob/main/docs/PRD.md) (розділ 7).

Таблиця 2 – Середовище

| Інструмент | Версія / примітка |
|---|---|
| ОС хоста | Windows 10 + WSL2 Ubuntu 24.04 |
| Docker | 29.1.3, без sudo (користувач у групі docker) |
| Образ stm32-build | ubuntu:22.04 + gcc-arm-none-eabi 10.3.1 (15:10.3-2021.07-4), make, srecord |
| STM32CubeMX | 6.19.0 для Linux, пакет STM32CubeC0 FW 1.4.1 |
| Wokwi | розширення VS Code і wokwi-cli 0.29.1 (токен Wokwi CI) |
| Аналіз сигналів | Wokwi logic analyzer → VCD, PulseView 0.4 з декодерами I²C і SPI |

## 3 Процес виконання

### 3.1 Тулчейн у Docker і кореневий Makefile

Dockerfile повторює образ з методички (ubuntu:22.04, gcc-arm-none-eabi, newlib, srecord). Кореневий Makefile (лістинг 1, коміт [a840950](https://github.com/Kergotto/SP_Labs_Homberh/commit/a84095003effdde36fef627fcbb4e380d3c20111)) запускає `make` у контейнері від імені поточного користувача, тому файли в build/ належать користувачу, а не root. Ціль `flash` для форми B запускає wokwi-cli з новим ELF без GUI: тест проходить, коли в UART з'являється «tick 3», і падає на першому «HAL_ERROR». Лог UART і запис логічного аналізатора зберігаються в build/ (коміт [aae16e2](https://github.com/Kergotto/SP_Labs_Homberh/commit/aae16e2eacb2e923e4a7fbb403dc2f2554998268)). Ціль `monitor` відкриває інтерактивну консоль UART симулятора.

Лістинг 1 – Makefile (корінь репозиторію)

```makefile
IMAGE   ?= stm32-build
WOKWI   ?= $(shell command -v wokwi-cli || echo $(HOME)/.wokwi/bin/wokwi-cli)
SIM_MS  ?= 5000
FW       = firmware/Projects
OUT      = $(FW)/build

WOKWI_CLI_TOKEN ?= $(shell cat $(HOME)/.wokwi_token 2>/dev/null)
export WOKWI_CLI_TOKEN

.PHONY: all image build flash monitor clean

all: build

image:
	docker build -t $(IMAGE) docker/

build:
	docker run --rm -v $(PWD):/workspace -w /workspace \
		--user $$(id -u):$$(id -g) $(IMAGE) \
		make -C $(FW) all

# Форма B: «прошивка» = запуск симулятора Wokwi з новим ELF
flash: build
	$(WOKWI) . --timeout $(SIM_MS) --expect-text "tick 3" --fail-text HAL_ERROR \
		--serial-log-file $(OUT)/uart.log --vcd-file $(OUT)/logic.vcd

monitor:
	$(WOKWI) . --interactive --timeout 600000

clean:
	rm -rf $(OUT)
```

### 3.2 Проєкт STM32CubeMX

Конфігурацію збережено у `firmware/firmware.ioc` (коміт [ced7cad](https://github.com/Kergotto/SP_Labs_Homberh/commit/ced7cad293cd129a13f8ff8cf9358d32dff71a8b)). У Pinout підписано всі піни (рис. 1): I2C1 Fast Mode 400 кГц з підтяжками, SPI1 Full-Duplex Master з дільником 128 (375 кбіт/с, програмний NSS), ADC1 IN0, TIM3 з PSC = 47 і ARR = 19999 (1 МГц, період 20 мс; значення CCR дорівнює ширині імпульсу в мкс), USART2 115200 8N1, виходи LD4 і SD_CS, вхід BTN_MODE з підтяжкою. Toolchain – Makefile.

![Рисунок 1](screenshots/cubemx_pinout.png)

*Рисунок 1 – CubeMX Pinout: увімкнені піни STM32C031C6T6*

Clock Configuration (рис. 2): HSI48 → HSISYS /1 → SYSCLK 48 МГц, AHB і APB /1, тобто HCLK, PCLK і тактування таймерів, ADC та I2C1 – 48 МГц. Це максимум для STM32C031, тому PLL не потрібен. Значення 48 000 000 Гц прошивка сама виводить у перший рядок UART через HAL_RCC_GetSysClockFreq() (рис. 3).

![Рисунок 2](screenshots/cubemx_clock.png)

*Рисунок 2 – CubeMX Clock Configuration: SYSCLK = 48 МГц від HSI48*

CubeMX 6.19 у режимі Makefile кладе Makefile, startup і лінкер-скрипт у `firmware/Projects/` і не створює syscalls.c і sysmem.c (проблема 3), тому коренева ціль збирає `firmware/Projects` (коміт [b5c4826](https://github.com/Kergotto/SP_Labs_Homberh/commit/b5c482646f53d85baf5ad1891ad1fbf0f0dbc57b)). Код користувача записано лише всередині блоків USER CODE BEGIN/END: він зберігається під час повторної генерації. Для перегенерації без GUI CubeMX запускається скриптом (`config load firmware.ioc`, `project generate`, `exit`) з ключем -q. Розмір прошивки: text 24 236 Б + data 112 Б (74 % від 32 КБ Flash), RAM 2 208 Б.

### 3.3 Перший запуск: UART, HAL_OK і tick

Прошивка (коміт [d1b5f93](https://github.com/Kergotto/SP_Labs_Homberh/commit/d1b5f935bcbcd99940544aea3b6e0d7bc27d90fd)) перенаправляє printf у USART2 через __io_putchar, виводить hello з частотою SYSCLK і результат кожної ініціалізації. Кожна MX_*_Init, згенерована CubeMX, викликає Error_Handler, якщо HAL повернув не HAL_OK, тому до рядка «init:» прошивка доходить лише за успішних ініціалізацій; стан дескрипторів (huart2.gState, hi2c1.State тощо) це підтверджує. Далі перевіряються запуски (калібрування ADC, PWM на двох каналах) і пристрої на шинах. Раз на секунду в циклі читаються 6 байтів акселерометра і ADC, потенціометр задає імпульс пан-серво 1000–2000 мкс, LD4 перемикається.

![Рисунок 3](screenshots/uart_make_flash.png)

*Рисунок 3 – make flash: збірка в Docker, симуляція wokwi-cli, вивід UART і TEST PASSED*

Вивід на рис. 3: усі 9 ініціалізацій і запусків – HAL_OK, WHO_AM_I = 0x68, запис PWR_MGMT_1 (вихід MPU-6050 зі сну) – HAL_OK, дисплей відповідає ACK на 0x3C, картка на CMD0 відповідає R1 = 0x01 (idle, SPI-режим). У tick видно acc 0 0 16384: це 1 g по осі Z при діапазоні ±2 g (16384 LSB/g), тобто модель лежить горизонтально. tick 1, 2, 3 приходять з інтервалом 1000 мс (t = 61, 1060, 2060 мс).

### 3.4 Перевірка шин логічним аналізатором

Логічний аналізатор Wokwi підключено до SCL, SDA, SCK, MOSI, SD_CS, PWM_PAN, UART_TX і LD4. `make flash` зберігає запис у VCD, з якого скрипт `tools/vcdcrop.py` вирізає потрібне вікно, а PulseView декодує його декодерами I²C і SPI (сесії – у `tools/pulseview/`, коміт [773db05](https://github.com/Kergotto/SP_Labs_Homberh/commit/773db05db54e4f9e72391b65a87f769ffefa7615)). На оглядовому записі старту (рис. 4) видно всі лінії: UART передає звіт, на I²C – пачки транзакцій, PWM_PAN дає імпульс 1,5 мс з періодом 20 мс, наприкінці – обмін SPI з карткою.

![Рисунок 4](screenshots/logic_boot_overview.png)

*Рисунок 4 – Перші 56 мс після старту: I²C, UART, PWM і SPI*

Читання акселерометра в tick (рис. 5): START, адреса 0x68 на запис, байт 0x3B (ACCEL_XOUT_H), STOP; потім START, 0x68 на читання і 6 байтів 00 00 00 00 40 00 з NACK на останньому. 0x4000 = 16384 – те саме значення, що в UART. Такт SCL у записі – близько 100 кГц, а не 400 кГц з CubeMX: швидкість шини задає модель Wokwi. Частоту на реальній платі треба буде перевірити окремо.

![Рисунок 5](screenshots/logic_i2c_tick.png)

*Рисунок 5 – I²C: запис адреси регістра 0x3B і читання 6 байтів з MPU-6050*

Ініціалізація картки (рис. 6): 10 байтів 0xFF при SD_CS = 1 (80 тактів, потрібно ≥ 74), потім при SD_CS = 0 команда CMD0 40 00 00 00 00 95 і опитування відповіді байтами 0xFF. Сам R1 = 0x01 видно лише в UART, бо всі 8 каналів аналізатора зайняті, і MISO до нього не підключено.

![Рисунок 6](screenshots/logic_spi_cmd0.png)

*Рисунок 6 – SPI: 80 тактів з CS = 1 і CMD0 при CS = 0*

### 3.5 Журнал виконання

Роботу виконано 3 грудня 2026 р. у такій послідовності:

Таблиця 3 – Хронологія

| № | Що зроблено | Коміт |
|---|---|---|
| 1 | Встановлено Docker без sudo, wokwi-cli, CubeMX 6.19 (завантаження з сайту ST не працювало, архів отримано з сервера ST напряму) і пакет STM32CubeC0. Зібрано образ stm32-build, написано Makefile; відтворено проблему з --user (проблема 2) | [a840950](https://github.com/Kergotto/SP_Labs_Homberh/commit/a84095003effdde36fef627fcbb4e380d3c20111) |
| 2 | Досліджено компоненти, складено hardware-components.md і PRD; Wokwi не має F4 – обрано NUCLEO-C031C6 (проблема 1) | [c4ca853](https://github.com/Kergotto/SP_Labs_Homberh/commit/c4ca8535ea0252cab0fb7dd0ed390c50cea18946) |
| 3 | Намальовано схему Wokwi з логічним аналізатором | [d383295](https://github.com/Kergotto/SP_Labs_Homberh/commit/d3832957baab34f1b27b2d93cea2f201f6d8a1da) |
| 4 | Згенеровано проєкт CubeMX; виправлено структуру Projects/ і відсутні syscalls.c / sysmem.c (проблема 3) | [ced7cad](https://github.com/Kergotto/SP_Labs_Homberh/commit/ced7cad293cd129a13f8ff8cf9358d32dff71a8b), [b5c4826](https://github.com/Kergotto/SP_Labs_Homberh/commit/b5c482646f53d85baf5ad1891ad1fbf0f0dbc57b) |
| 5 | Отримано hello, tick і звіт HAL_OK по UART | [d1b5f93](https://github.com/Kergotto/SP_Labs_Homberh/commit/d1b5f935bcbcd99940544aea3b6e0d7bc27d90fd) |
| 6 | Виправлено назви пінів плати за wokwi-cli lint (проблема 4) | [bbe9564](https://github.com/Kergotto/SP_Labs_Homberh/commit/bbe9564cffa36675f618926c2d7147fa52367114) |
| 7 | Налагоджено I²C у моделі Wokwi: Mem_Read і передача кількох байтів (проблеми 5, 6) | [86424f1](https://github.com/Kergotto/SP_Labs_Homberh/commit/86424f1107e86d7c12b2b71ed11851cc02678c5d), [0004616](https://github.com/Kergotto/SP_Labs_Homberh/commit/0004616aac341dbbd929d10f9da9dd0e5417e469) |
| 8 | make flash дає PASS / FAIL замість коду 42 (проблема 8); LF для Makefile | [aae16e2](https://github.com/Kergotto/SP_Labs_Homberh/commit/aae16e2eacb2e923e4a7fbb403dc2f2554998268), [dae72c0](https://github.com/Kergotto/SP_Labs_Homberh/commit/dae72c0f0e4aa8d75fdd5abe1bacc842493f4bf5) |
| 9 | Логічним аналізатором знайдено неправильну адресу регістра (проблема 7) | [0560d4b](https://github.com/Kergotto/SP_Labs_Homberh/commit/0560d4b93bd6791e4c3a2d82f6bf251d5190124c) |
| 10 | Скріншоти, сесії PulseView, README, звіт | [773db05](https://github.com/Kergotto/SP_Labs_Homberh/commit/773db05db54e4f9e72391b65a87f769ffefa7615), [04e6199](https://github.com/Kergotto/SP_Labs_Homberh/commit/04e61997f65e725a5a277479ffb05cfbce2739fe), [986d2c4](https://github.com/Kergotto/SP_Labs_Homberh/commit/986d2c40e7fc6c69ce61e55e520a24d5fed02165) |

### 3.6 Проблеми та їх вирішення

#### Проблема 1: у Wokwi немає STM32F4

**Симптом.** Методичка розрахована на NUCLEO-F411RE / F446RE, але серед плат Wokwi їх немає.

**Причина.** Wokwi моделює лише STM32C031, STM32L031 і STM32F103 [12].

**Вирішення.** Обрано NUCLEO-C031C6: та сама плата Nucleo-64 MB1717, ті самі роз'єми й назви пінів Arduino, HAL того самого рівня (пакет STM32CubeC0). Відмінності, які треба враховувати: Cortex-M0+ без FPU (у MCU ключі -mcpu=cortex-m0plus без -mfpu), 32 КБ Flash, I²C нового типу з регістрами NBYTES / TXIS, а не старий I²C F4. Обґрунтування – у hardware-components.md ([c4ca853](https://github.com/Kergotto/SP_Labs_Homberh/commit/c4ca8535ea0252cab0fb7dd0ed390c50cea18946)).

#### Проблема 2: Makefile з методички запускає контейнер від root

**Симптом.** З рядком `--user $(id -u):$(id -g)` з методички збірка проходить, але після неї `make clean` на хості дає: rm: cannot remove 'firmware/Projects/build/stm32c0xx_hal_uart.d': Permission denied.

**Причина.** Make розкриває `$(id -u)` як свою змінну «id -u», якої немає, тобто як порожній рядок. До docker потрапляє `--user :`, і контейнер працює від root – саме те, від чого прапорець мав захищати. Щоб команду обчислила оболонка, знак $ треба подвоїти [14].

**Вирішення.** `--user $$(id -u):$$(id -g)` у кореневому Makefile ([a840950](https://github.com/Kergotto/SP_Labs_Homberh/commit/a84095003effdde36fef627fcbb4e380d3c20111)); файли в build/ тепер належать користувачу.

#### Проблема 3: CubeMX 6.19 генерує проєкт у Projects/ і губить syscalls.c, sysmem.c

**Симптом.** Makefile з'являється не в firmware/, а в firmware/Projects/ з шляхами ../Core, ../Drivers. Збірка падає: make: *** No rule to make target 'build/sysmem.o', needed by 'build/firmware.elf'. У журналі CubeMX: Projects../Core/Src/syscalls.c (No such file or directory).

**Причина.** У 6.19 Makefile-проєкт генерується в підкаталог Projects/, а шлях до syscalls.c і sysmem.c генератор складає без роздільника («Projects» + «../Core»), тому не може записати ці два файли, хоча вносить їх у C_SOURCES.

**Вирішення.** syscalls.c і sysmem.c узято з шаблону STM32CubeC0 (Projects/NUCLEO-C031C6/Templates), коренева ціль build викликає make -C firmware/Projects ([b5c4826](https://github.com/Kergotto/SP_Labs_Homberh/commit/b5c482646f53d85baf5ad1891ad1fbf0f0dbc57b)).

#### Проблема 4: неправильні назви пінів живлення в diagram.json

**Симптом.** Симулятор не з'єднує живлення, wokwi-cli lint: ✗ [invalid-pin] Invalid pin "3V3" for part "nucleo" (type: board-st-nucleo-c031c6) – так само для 5V і PB0, 8 помилок.

**Причина.** У моделі Nucleo піни, що є на кількох роз'ємах, мають суфікс: 3V3.1 / 3V3.2, 5V.1–5V.3, PB0.1 / PB0.2 (PB0 виведено на CN5 і CN10).

**Вирішення.** Назви замінено на 3V3.1, 5V.1, PB0.1 ([bbe9564](https://github.com/Kergotto/SP_Labs_Homberh/commit/bbe9564cffa36675f618926c2d7147fa52367114)); lint після цього показує 0 помилок.

#### Проблема 5: HAL_I2C_Mem_Read зависає в моделі Wokwi

**Симптом.** IsDeviceReady(0x68) – HAL_OK, але «MPU WHO_AM_I read HAL_ERROR, WHO_AM_I = 0x00», ErrorCode = 0x20 (HAL_I2C_ERROR_TIMEOUT), ISR = 0x8043; усі наступні звернення до I²C – HAL_BUSY.

**Причина.** Mem_Read передає адресу регістра в режимі SOFTEND і чекає TC, щоб дати повторний START на читання. ISR = 0x8043 – це BUSY, TC, TXIS, TXE: модель Wokwi виставила TC, але повторний START не виконала, і шина лишилася зайнятою (BUSY = 1).

**Вирішення.** Адреса регістра й читання розділені на дві транзакції зі STOP між ними: запис і HAL_I2C_Master_Receive ([86424f1](https://github.com/Kergotto/SP_Labs_Homberh/commit/86424f1107e86d7c12b2b71ed11851cc02678c5d)). MPU-6050 зберігає вказівник регістра між транзакціями, тому результат той самий: WHO_AM_I = 0x68.

#### Проблема 6: передача двох байтів по I²C закінчується тайм-аутом

**Симптом.** Після виправлення 5 запис PWR_MGMT_1 = 0 (2 байти) – HAL_ERROR, ISR = 0x8003, ErrorCode = 0x20, далі дисплей – HAL_BUSY.

**Причина.** HAL_I2C_Master_Transmit записує перший байт у TXDR ще до START (stm32c0xx_hal_i2c.c, рядок 1166). За ISR (TXIS = 1 одразу після START) і записом аналізатора модель Wokwi не зараховує цей байт і знову просить перший. HAL вважає, що 1 байт уже відправлено, тож другий байт іде на місце першого, а шина чекає ще один байт, який ніхто не пише.

**Вирішення.** Запис реалізовано на регістрах I2C1 без попереднього завантаження (лістинг 2): NBYTES + AUTOEND + START, байт пишеться лише на TXIS, кінець – за STOPF ([0004616](https://github.com/Kergotto/SP_Labs_Homberh/commit/0004616aac341dbbd929d10f9da9dd0e5417e469)).

#### Проблема 7: HAL_OK, але на шину йде не та адреса регістра

**Симптом.** Усі виклики – HAL_OK, проте в tick 1 прийшло acc 0 0 0, а з tick 2 – правильне 0 0 16384. По UART це схоже на «датчик ще не прокинувся». Декодування VCD показало інше: у першому читанні після START і 0xD0 на шину пішов байт 0x00 замість 0x3B.

**Причина.** Однобайтовий запис адреси регістра ще йшов через HAL_I2C_Master_Transmit з попереднім завантаженням TXDR. У TXDR лишився байт 0x00 від попереднього запису PWR_MGMT_1 = 0, і модель відправила його замість 0x3B, тобто в tick 1 читалися регістри 0x00–0x05. Для HAL транзакція пройшла успішно, тому помилки він не повертає.

**Вирішення.** Адреса регістра теж пишеться функцією i2c_write, яка перед START очищує TXDR (запис TXE в ISR) ([0560d4b](https://github.com/Kergotto/SP_Labs_Homberh/commit/0560d4b93bd6791e4c3a2d82f6bf251d5190124c)). Після цього аналізатор показує 0x3B (рис. 5), а UART – 16384.

#### Проблема 8: make flash завершується з помилкою навіть при правильній роботі

**Симптом.** wokwi-cli --timeout 5000 зупиняє симуляцію за тайм-аутом і повертає код 42, тому make flash завжди закінчувався помилкою.

**Причина.** Код 42 – штатний код тайм-ауту wokwi-cli (--timeout-exit-code). Без умови завершення CLI не знає, що прошивка працює правильно.

**Вирішення.** `--expect-text "tick 3"` завершує симуляцію з кодом 0 після трьох tick (≈ 2 с), а `--fail-text HAL_ERROR` – з помилкою при першій невдалій ініціалізації ([aae16e2](https://github.com/Kergotto/SP_Labs_Homberh/commit/aae16e2eacb2e923e4a7fbb403dc2f2554998268)). make flash тепер дає PASS / FAIL і придатний для CI.

Лістинг 2 – i2c_write, mpu_read, mpu_write (firmware/Core/Src/main.c)

```c
/* HAL_I2C_Master_Transmit завантажує TXDR ще до START, і модель Wokwi втрачає перший байт */
static HAL_StatusTypeDef i2c_write(uint16_t addr, const uint8_t *d, uint8_t n)
{
  uint32_t t0 = HAL_GetTick();

  if (I2C1->ISR & I2C_ISR_BUSY)
    return HAL_BUSY;
  I2C1->ISR = I2C_ISR_TXE;
  I2C1->CR2 = addr | (n << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND | I2C_CR2_START;
  while (!(I2C1->ISR & I2C_ISR_STOPF))
  {
    if (I2C1->ISR & I2C_ISR_TXIS)
      I2C1->TXDR = *d++;
    if (HAL_GetTick() - t0 > 10)
      return HAL_TIMEOUT;
  }
  uint32_t nack = I2C1->ISR & I2C_ISR_NACKF;
  I2C1->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
  return nack ? HAL_ERROR : HAL_OK;
}

/* HAL_I2C_Mem_Read (SOFTEND + повторний START) у Wokwi лишає ISR.BUSY = 1,
   тому адреса регістра і дані йдуть окремими транзакціями зі STOP */
static HAL_StatusTypeDef mpu_read(uint8_t reg, uint8_t *buf, uint16_t n)
{
  HAL_StatusTypeDef s = i2c_write(MPU_ADDR, &reg, 1);
  return s != HAL_OK ? s : HAL_I2C_Master_Receive(&hi2c1, MPU_ADDR, buf, n, 10);
}

static HAL_StatusTypeDef mpu_write(uint8_t reg, uint8_t val)
{
  uint8_t d[2] = {reg, val};
  return i2c_write(MPU_ADDR, d, 2);
}
```

## 4 Висновки

У роботі зібрано конвеєр, у якому одна команда make flash компілює прошивку в Docker, запускає її в Wokwi і перевіряє лог UART: результат відтворюється на будь-якій машині з Docker і wokwi-cli. Проєкт CubeMX ініціалізує всю периферію Motion-Mirroring Teleoperator; кожна ініціалізація повертає HAL_OK, MPU-6050, SSD1306 і microSD відповідають, а логічний аналізатор підтверджує трафік на I²C і SPI та PWM 50 Гц.

Що конкретно вивчено:

- як CubeMX будує дерево тактування (HSI48 → SYSCLK → AHB/APB → периферія) і як із нього отримати PSC / ARR таймера для PWM 50 Гц з кроком 1 мкс;
- що .ioc – це вихідний код конфігурації, а власний код треба писати лише в блоках USER CODE, щоб перегенерація його не стерла; CubeMX можна запускати скриптом без GUI;
- як працює I²C на STM32C0 (NBYTES, AUTOEND, TXIS, STOPF, TC) і як HAL будує на ньому Mem_Read з повторним START – без цього не вдалося б зрозуміти зависання в Wokwi;
- що HAL_OK означає лише «периферія виконала команду», а не «на шину пішли правильні дані» – перевіряти треба аналізатором (проблема 7);
- що в Makefile $ належить make, а для оболонки потрібне $$; що в схемі Wokwi назви пінів варто перевіряти wokwi-cli lint.

У ЛР 2 – драйвери датчиків: burst-читання 14 байтів MPU-6050 з частотою 100 Гц (FR-01), ініціалізація дисплея, відображення кута на сервоприводи, далі робота з SD. Транзакції I²C варто відразу перевести на переривання або DMA, щоб цикл 100 Гц не блокувався очікуванням шини.

Що зробив би інакше: перевірив би список плат Wokwi до вибору мікроконтролера, а логічний аналізатор підключив би з першого запуску. Помилку 7 він показав одразу, а по UART вона виглядала як правдоподібні нулі.

## 5 Матеріали та посилання

1. STMicroelectronics. STM32C031x4/x6 Datasheet, DS13867. <https://www.st.com/resource/en/datasheet/stm32c031c6.pdf>
2. STMicroelectronics. RM0490 Reference manual STM32C0x1 (розділ I2C). <https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf>
3. STMicroelectronics. UM2953 STM32 Nucleo-64 board (MB1717). <https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf>
4. STMicroelectronics. UM1718 STM32CubeMX for STM32 configuration and initialization C code generation (режим командного рядка). <https://www.st.com/resource/en/user_manual/um1718-stm32cubemx-for-stm32-configuration-and-initialization-c-code-generation-stmicroelectronics.pdf>
5. STMicroelectronics. STM32CubeC0 – HAL, LL і приклади для STM32C0. <https://github.com/STMicroelectronics/STM32CubeC0>
6. InvenSense. MPU-6000/MPU-6050 Product Specification Rev 3.1. <https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf>
7. InvenSense. MPU-6000/MPU-6050 Register Map and Descriptions Rev 4.0. <https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf>
8. Solomon Systech. SSD1306 Advance Information Rev 1.1. <https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf>
9. SD Association. SD Physical Layer Simplified Specification 6.00 (розділ 7, SPI mode). <https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf>
10. NXP. UM10204 I²C-bus specification and user manual. <https://www.nxp.com/docs/en/user-guide/UM10204.pdf>
11. TowerPro. SG90 datasheet. <https://www.friendlywire.com/projects/ne555-servo-safe/SG90-datasheet.pdf>
12. Wokwi. Supported hardware. <https://docs.wokwi.com/getting-started/supported-hardware>
13. Wokwi. CLI usage (--expect-text, --fail-text, --vcd-file, lint). <https://docs.wokwi.com/wokwi-ci/cli-usage>
14. GNU make manual. Basics of Variable References (знак $$). <https://www.gnu.org/software/make/manual/html_node/Reference.html>
15. Docker. docker container run, параметр --user. <https://docs.docker.com/reference/cli/docker/container/run/>
16. Wokwi. Logic Analyzer reference. <https://docs.wokwi.com/parts/wokwi-logic-analyzer>
17. sigrok. PulseView і декодер протоколу I²C. <https://sigrok.org/wiki/Protocol_decoder:I2c>

## 6 Відеозвіт

Відео (Google Drive): https://drive.google.com/file/d/1bj9Rh3VAkkbmAfTW9Amv1bFBgtcZPzsA/view?usp=sharing

Зміст: представлення (ім'я, курс, група); запуск make flash у терміналі з результатом TEST PASSED; симуляція у VS Code з Wokwi – вивід UART, обертання потенціометра змінює кут пан-серво, перемикання LD4; запис логічного аналізатора з декодованими I²C і SPI у PulseView.

## 7 PRD

PRD – окремий файл [docs/PRD.md](https://github.com/Kergotto/SP_Labs_Homberh/blob/main/docs/PRD.md) (коміт [c4ca853](https://github.com/Kergotto/SP_Labs_Homberh/commit/c4ca8535ea0252cab0fb7dd0ed390c50cea18946)). Він містить загальну ідею (керування пан-тілт платформою нахилом кисті з записом і відтворенням руху), 12 функціональних вимог FR-01…FR-12, таблицю датчиків з інтерфейсом, вимогою, яку кожен реалізує, і відкинутими альтернативами, а також план тестування: для кожної вимоги – тест у Wokwi і критерій проходження (часові вимоги вимірюються логічним аналізатором). Самотест FR-11 уже реалізовано в цій роботі: WHO_AM_I = 0x68, ACK OLED на 0x3C, R1 = 0x01 на CMD0.
