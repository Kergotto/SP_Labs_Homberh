# Розпіновка і параметри шин: Motion-Mirroring Teleoperator

Плата NUCLEO-C031C6 (MB1717), форма B (Wokwi). Конфігурація пінів задана у [firmware/firmware.ioc](../firmware/firmware.ioc), підключення в симуляторі – у [diagram.json](../diagram.json). Номери сторінок – це сторінки PDF (`#page=N`).

| Позначення | Документ |
|---|---|
| [DS-C031] | [STM32C031x4/x6 Datasheet, DS13867](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf) |
| [RM0490] | [STM32C0x1 Reference manual, RM0490](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf) |
| [UM2953] | [STM32 Nucleo-64 boards (MB1717), UM2953](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf) |
| [MPU-PS], [MPU-RM] | [MPU-6050 Product Specification](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf), [Register Map](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf) |
| [SSD1306] | [SSD1306 Advance Information](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf) |
| [SD-PLS] | [SD Physical Layer Simplified Specification 6.00](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf) |

![Структурна схема підключення](lab_2/img/wiring.png)

## 1. Таблиця пінів

Усі сигнальні лінії – логіка 3.3 В (VDD = 3.3 В від регулятора U6). Усі I/O C031 толерантні до 5 В ([DS-C031 с.1](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=1), позначка FT – [с.31](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=31)).

| Пін MCU | Сигнал | Периферія / AF | Arduino | Morpho | Пристрій, вивід | Напруга | Pull-up / pull-down | Джерело |
|---|---|---|---|---|---|---|---|---|
| PB8 | I2C1_SCL | I2C1, AF6, open-drain | D15 | CN10-3 | MPU-6050 SCL, SSD1306 SCL | 3.3 В | на модулях GY-521 і OLED (паралельно) | [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36), [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PB9 | I2C1_SDA | I2C1, AF6, open-drain | D14 | CN10-5 | MPU-6050 SDA, SSD1306 SDA | 3.3 В | на модулях | [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36), [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PB3 | SPI1_SCK | SPI1, AF0, push-pull | D3 | CN10-31 | microSD SCK | 3.3 В | немає | [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36) |
| PB4 | SPI1_MISO | SPI1, AF0, вхід | D5 | CN10-27 | microSD DO | 3.3 В | на модулі SD (типово 10 кОм) | [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36) |
| PB5 | SPI1_MOSI | SPI1, AF0, push-pull | D6 | CN10-25 | microSD DI | 3.3 В | немає | [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36) |
| PB0 | SD_CS | GPIO out, push-pull, у спокої 1 | D10 | CN10-17 | microSD CS | 3.3 В | немає | [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PA6 | PWM_PAN | TIM3_CH1, AF1 | D12 | CN10-13 | SG90 pan, оранжевий (PWM) | 3.3 В | немає | [DS-C031 с.35](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=35) |
| PA7 | PWM_TILT | TIM3_CH2, AF1 | D11 | CN10-15 | SG90 tilt, оранжевий (PWM) | 3.3 В | немає | [DS-C031 с.35](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=35) |
| PA0 | POT | ADC1_IN0, analog | A0 | CN7-28 | потенціометр, движок (SIG) | 0…3.3 В | немає | [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PA10 | BTN | GPIO in | D2 | CN10-33 | кнопка MODE, другий вивід на GND | 3.3 В | внутрішній pull-up RPU 25–55 кОм ([DS-C031 с.65](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=65)) | [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PA1 | MARK | GPIO out (часова мітка для аналізатора) | A1 | CN7-30 | щуп аналізатора | 3.3 В | немає | [UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20) |
| PA2 / PA3 | USART2 TX / RX | USART2, AF1 | – | – (VCP через SB27/SB32) | ST-LINK VCP | 3.3 В | немає | [UM2953 с.16](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=16) |
| PA5 | LED | GPIO out | D13 | CN10-11 | LD4 на платі | 3.3 В | немає | [UM2953 с.16](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=16) |

Не займаються: PA13/PA14 (SWD), PF0/PF1 (OSC), PA9/PA11/PA12.

**Суперечність у UM2953.** Таблиця Arduino-роз'єму ([с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20)) дає D15 = PB8 = SCL, D14 = PB9 = SDA. Таблиця призначення I/O ([с.22](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=22)) підписує PB8 як ARD_D14_I2C_SDA, а PB9 як ARD_D15_I2C_SCL. Арбітр – таблиця альтернативних функцій [DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36): AF6 на PB8 – I2C1_SCL, на PB9 – I2C1_SDA. Аналізатор підтвердив: тактовий сигнал іде по PB8.

## 2. Адреси та ідентифікатори

| Шина | Пристрій | Адреса / вибір | Як перевіряється | Очікується | Отримано (Wokwi) |
|---|---|---|---|---|---|
| I2C1 | MPU-6050 | 0x68 (AD0 = GND) | WHO_AM_I, рег. 0x75 ([MPU-RM с.46](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=46)) | 0x68 | 0x68 |
| I2C1 | SSD1306 | 0x3C (SA0 = 0) ([SSD1306 с.20](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=20)) | ACK на адресу + 25 байт ініціалізації + 8 сторінок | ACK | ACK, 8/8 сторінок |
| I2C1 | – | 0x3D | негативний тест: нікого немає | NACK | NACK |
| SPI1 | microSD | CS = PB0 | CMD0 → R1, CMD8 0x1AA → ехо, CMD58 → OCR ([SD-PLS с.228](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=228)) | R1 0x01, ехо 0x1AA, CCS у OCR | 0x01, `01 00 00 01 AA`, OCR 0xC0FF8000 (SDHC) |
| TIM3 | 2 × SG90 | CH1 / CH2 | зворотне читання CCR | 1000 / 2000 / 1500 мкс | 1000, 2000 / 1500 |
| ADC1 | потенціометр | IN0 | значення ≠ помилка | 0…4095 | 1201 (967 мВ) |

Адреси на I2C1 не перетинаються: 0x68 і 0x3C.

## 3. Бюджет живлення

Шина 3V3 живиться від U6 (LDL112PV33R); сумарний струм плати і шилда має бути менше 500 мА ([UM2953 с.14](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=14)). USB ST-LINK дає 500 мА після енумерації ([UM2953 с.13](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=13)).

| Споживач | Шина | Типово, мА | Пік, мА | Джерело |
|---|---|---|---|---|
| STM32C031 @ 48 МГц, Run | 3V3 | 3.5 | 4.9 | [DS-C031 с.45](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=45) |
| MPU-6050, gyro + accel | 3V3 | 3.9 | 3.9 | [MPU-PS с.14](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf#page=14) |
| SSD1306, логіка | 3V3 | 0.43 | 0.78 | [SSD1306 с.48](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=48) |
| SSD1306, панель через charge pump | 3V3 | ≈ 10 | ≈ 20 | оцінка для модуля 128×64, усі пікселі світяться |
| microSD, SPI | 3V3 | ≈ 20 | 100 | максимум 0.36 Вт при 3.6 В ([SD-PLS с.36](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=36)) |
| Потенціометр 10 кОм | 3V3 | 0.33 | 0.33 | 3.3 В / 10 кОм |
| **Разом 3V3** | | **≈ 38** | **≈ 130** | ліміт 500 мА, запас > 3× |
| 2 × SG90 | окреме 5 В | – | струм у datasheet не вказано | живити від джерела 5 В ≥ 2 А, спільна земля |

Сервоприводи не підключаються до 3V3 і не живляться від USB: старт двох SG90 під навантаженням дає кидок струму, який перевищує 500 мА USB. У Wokwi вони підключені до 5V Nucleo, бо модель не рахує струм.

## 4. Параметри шин і розрахунок з дерева тактування

SYSCLK = HSI48 / 1 = 48 МГц, HCLK = PCLK = 48 МГц. I2C1 тактується від PCLK (`RCC_I2C1CLKSOURCE_PCLK1`).

| Шина | Налаштування | Розрахунок | Виміряно аналізатором | Відхилення |
|---|---|---|---|---|
| I2C1 | TIMINGR = 0x00303D5B: PRESC 0, SCLDEL 3, SDADEL 0, SCLH 61, SCLL 91 | t = (SCLL+1 + SCLH+1)·(PRESC+1)/48 МГц + tSYNC1 + tSYNC2 ([RM0490 с.684](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=684), регістр – [с.742](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=742)) = 154 · 20.83 нс + ≈ 0.1–0.3 мкс ≈ 3.3–3.5 мкс → **≈ 290–300 кГц** | 10.00 мкс → **100.0 кГц**, high 5.00 мкс | Wokwi ігнорує TIMINGR (див. нижче) |
| SPI1 | master, mode 0 (CPOL 0, CPHA 1edge), 8 біт, NSS soft, BR = /128 | 48 МГц / 128 = **375 кГц** ([RM0490 с.877](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=877)); ≤ 400 кГц на етапі ініціалізації SD ([SD-PLS с.228](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=228)) | 2.67 мкс → **373.8 кГц** | −0.3 % (дискретизація 10 нс) |
| USART2 | 115200 8N1, oversampling 16 | BRR = 48 000 000 / 115 200 = 416.67 → 417 → **115 107 біт/с**, −0.08 % ([RM0490 с.763](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=763)) | біт 8.68 мкс → **115 274 біт/с** | +0.15 % (дискретизація 0.1 мкс) |
| TIM3 | PSC 47, ARR 19999, PWM mode 1 | 48 МГц / 48 = 1 МГц; період 20 000 тактів = **20 мс**; CCR = ширина в мкс | період **20.000 мс**, 1000 / 2000 / 1500 мкс | 0 |
| ADC1 | PCLK/4, 12 біт, 79.5 тактів вибірки | 12 МГц; tCONV = (79.5 + 12.5) / 12 МГц = **7.67 мкс** ([RM0490 с.303](https://www.st.com/resource/en/reference_manual/rm0490-stm32c0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf#page=303)) | імпульс MARK навколо Start/Poll/GetValue: **38.17 мкс** | решта – виклики HAL |

**I2C: розрахунок проти виміру.** CubeMX позначає I2C1 як Fast mode 400 кГц, але значення 0x00303D5B при 48 МГц дає лише ~300 кГц (сама сума SCLL + SCLH – 3.21 мкс, більше за 2.5 мкс періоду 400 кГц). Обидва пристрої допускають до 400 кГц, тому це безпечно. Модель I2C у Wokwi не використовує TIMINGR і завжди генерує 100 кГц. На залізі частоту SCL треба виміряти реальним аналізатором; з урахуванням часу наростання на pull-up вона буде ще трохи нижчою.

## 5. Конфлікти та їх розв'язання

- **TIM3 спільний для двох сервоприводів.** Один прескалер і один ARR на обидва канали – це нормально, обидва SG90 працюють на 50 Гц.
- **LD4 на PA5 = D13 = стандартний SCK Arduino.** SPI1 перенесено на PB3/PB4/PB5 (AF0), тому LED і SPI не конфліктують.
- **PA6/PA7 = стандартні MISO/MOSI Arduino.** Зайняті TIM3, тому SPI також не може бути на PA6/PA7.
- **I2C pull-up.** Резистори є на обох модулях і з'єднуються паралельно (наприклад, 4.7 кОм ‖ 4.7 кОм ≈ 2.35 кОм). Для 3.3 В і Fast mode це допустимо (струм ≈ 1.4 мА при 3 мА за специфікацією I2C), але на залізі номінали треба перевірити мультиметром.
- **DMA** не використовується: усі обміни короткі, а цикл 10 мс має запас. Якщо знадобиться, у C0 канали призначаються через DMAMUX, тож конфліктів запитів немає.
- **SWD (PA13/PA14) і BOOT0** не займаються, тому прошивка і налагодження на залізі лишаються доступними.

## 6. Відхилені варіанти

1. **SPI1 на PA5/PA6/PA7 (Arduino D13/D12/D11).** Це «класичне» розташування шилдів, але PA5 – світлодіод LD4, а PA6/PA7 – єдині канали TIM3, виведені на Arduino-роз'єм поруч. Довелося б переносити сервоприводи на TIM1 і втрачати heartbeat LED.
2. **I2C1 на PA9/PA10 або на A4/A5 через перемички.** PA10 зайнятий кнопкою, а варіант A4/A5 вимагає перепаювання solder bridges на платі. PB8/PB9 – штатні SCL/SDA Arduino (D15/D14), без змін на платі.
3. **Сервоприводи на TIM1.** TIM1 має більше каналів, але його вивід TIM1_CH2 на Arduino-роз'ємі – це PB3 (D3), який уже зайнятий SPI1_SCK ([DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36)). TIM3 з двома каналами повністю покриває задачу.
4. **Кнопка B1 на платі (PC13) замість зовнішньої.** Поведінка вбудованої кнопки в моделі Wokwi для C031 не задокументована, тому використано окрему кнопку на PA10.

## 7. Інструкція підключення (на реальному залізі)

1. Вимкнути живлення. З'єднати GND Nucleo (CN6-6/7) з GND усіх модулів, мінусом джерела 5 В сервоприводів і GND аналізатора.
2. MPU-6050 (GY-521): VCC → 3V3 (CN6-4), SCL → D15/PB8, SDA → D14/PB9, AD0 → GND (адреса 0x68).
3. SSD1306: VCC → 3V3, SCL → D15, SDA → D14 (паралельно з MPU-6050).
4. microSD: VCC → 3V3, CS → D10/PB0, SCK → D3/PB3, DI (MOSI) → D6/PB5, DO (MISO) → D5/PB4.
5. SG90 pan: сигнал → D12/PA6, tilt: сигнал → D11/PA7; червоний → +5 В зовнішнього джерела, коричневий → спільна GND.
6. Потенціометр: крайні виводи → 3V3 і GND, движок → A0/PA0.
7. Кнопка MODE: один вивід → D2/PA10, другий → GND (pull-up внутрішній).
8. Аналізатор (8 каналів): D0 SCL, D1 SDA, D2 SCK, D3 MOSI, D4 MISO, D5 SD_CS, D6 UART_TX (PA2), D7 PWM_PAN; для вимірювання ADC – варіант із MARK на PA1 (див. [captures/analysis.md](captures/analysis.md)).
9. Підключити USB ST-LINK, виконати `make flash` і перевірити рядок `SELFTEST END fail=0` у VCP.

## 8. Що не перевіряється в симуляторі

| Що | Чому Wokwi не показує | Як перевірити на залізі |
|---|---|---|
| Частота I2C з TIMINGR | модель завжди дає 100 кГц | аналізатор / осцилограф на SCL, очікувати ~290–300 кГц |
| Фронти, pull-up, ємність шини | ідеальні фронти 0 нс | осцилограф: час наростання SDA/SCL ≤ 300 нс (Fast mode) |
| Струм і просідання 3V3/5V | живлення не моделюється | амперметр у розриві 3V3 і 5 В сервоприводів, перевірка під навантаженням |
| Шум датчика, зміщення нуля | MPU-6050 віддає точні значення (0, 0, 16384) | статистика 1000 відліків у спокої, калібрування зміщення |
| Затримка карти SD (busy) і поведінка різних карт | у моделі ACMD41 готова з першої спроби, busy після запису завжди 1.84 мс | кілька реальних карт, лог кількості спроб ACMD41 і часу busy |
| Брязкіт кнопки | `bounce = 0` у diagram.json | аналізатор на PA10, перевірка 30 мс антибрязкоту |
