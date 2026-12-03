# Апаратні компоненти: Motion-Mirroring Teleoperator

Форма виконання – B (симулятор Wokwi). Wokwi не моделює STM32F4. З плат STM32 він підтримує лише STM32C031, STM32L031 і STM32F103C8 ([список підтримуваних плат](https://docs.wokwi.com/getting-started/supported-hardware)). Тому цільова плата – **NUCLEO-C031C6** (Cortex-M0+, 48 МГц, 32 КБ Flash, 12 КБ RAM). Це та сама плата Nucleo-64 (MB1717), що й F411RE/F446RE, з тим самим розташуванням Arduino-роз'ємів.

Кожне твердження в таблицях посилається на сторінку PDF (номер сторінки у файлі, `#page=N`).

## Джерела

| Позначення | Документ |
|---|---|
| [DS-C031] | [STM32C031x4/x6 Datasheet, DS13867 Rev 4](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf) |
| [UM2953] | [STM32 Nucleo-64 boards (MB1717) User manual, UM2953 Rev 2](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf) |
| [MPU-PS] | [MPU-6000/MPU-6050 Product Specification Rev 3.1](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf) |
| [MPU-RM] | [MPU-6000/MPU-6050 Register Map and Descriptions Rev 4.0](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf) |
| [SSD1306] | [SSD1306 Advance Information Rev 1.1](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf) |
| [SG90] | [TowerPro SG90 datasheet](https://www.friendlywire.com/projects/ne555-servo-safe/SG90-datasheet.pdf) |
| [3386] | [Bourns 3386 Trimpot datasheet](https://www.bourns.com/docs/Product-Datasheets/3386.pdf) |
| [SD-PLS] | [SD Physical Layer Simplified Specification Version 6.00](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf) |

## Зведена таблиця

| Компонент | Інтерфейс | Адреса / режим | Живлення | Піни STM32 (Arduino) | Ідентифікація |
|---|---|---|---|---|---|
| MPU-6050 (GY-521) | I²C1 | 0x68 при AD0 = 0; Fast-mode до 400 кГц ([MPU-PS с.15](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf#page=15)) | VDD 2.375–3.46 В ([MPU-PS с.8](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf#page=8)); 3.9 мА gyro+accel+DMP ([MPU-PS с.14](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf#page=14)) | PB8 SCL (D15), PB9 SDA (D14) | WHO_AM_I (0x75) = 0x68 ([MPU-RM с.46](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=46)) |
| SSD1306 OLED 128×64 | I²C1 (та сама шина) | 0x3C при SA0 = 0 ([SSD1306 с.20](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=20)) | VDD 1.65–3.3 В для логіки ([SSD1306 с.6](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=6)); VCC панелі від вбудованого charge pump, команда 8Dh ([SSD1306 с.62](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=62)) | PB8, PB9 | Підтвердження ACK на адресу 0x3C; Display ON/OFF – AFh/AEh ([SSD1306 с.28](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=28)) |
| 2 × SG90 (pan / tilt) | PWM, TIM3 CH1/CH2 | Період ≈ 20 мс ([SG90 с.2](https://www.friendlywire.com/projects/ne555-servo-safe/SG90-datasheet.pdf#page=2)); 1.5 мс – середина, dead band 10 мкс ([SG90 с.1](https://www.friendlywire.com/projects/ne555-servo-safe/SG90-datasheet.pdf#page=1)) | 4.8 В ([SG90 с.1](https://www.friendlywire.com/projects/ne555-servo-safe/SG90-datasheet.pdf#page=1)) | PA6 TIM3_CH1 (D12), PA7 TIM3_CH2 (D11), AF1 ([DS-C031 с.35](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=35)) | – (вихід без зворотного зв'язку) |
| Потенціометр 10 кОм (Bourns 3386) | ADC1, канал IN0 | Діапазон 0…VREF+, VREF+ ≤ VDD ([DS-C031 с.70](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=70)) | 3.3 В від CN6-4 ([UM2953 с.14](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=14)); номінали та потужність ([3386 с.1](https://www.bourns.com/docs/Product-Datasheets/3386.pdf#page=1)) | PA0 ARD_A0_IN0 ([UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20)) | – |
| Кнопка MODE | GPIO input (pull-up, далі EXTI) | Активний рівень – 0 | – | PA10 (D2) ([UM2953 с.20](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=20)) | – |
| microSD (замість W25Q64) | SPI1, режим SPI карти | Карта переходить у SPI-режим, якщо під час CMD0 CS = 0 ([SD-PLS с.228](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=228)) | 2.7–3.6 В ([SD-PLS с.21](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=21)) | PB3 SCK (D3), PB4 MISO (D5), PB5 MOSI (D6), AF0; PB0 CS (D10) ([DS-C031 с.36](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=36)) | Відповідь R1 = 0x01 на CMD0 (глава 7, [SD-PLS с.227](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=227)) |
| USART2 → ST-LINK VCP | UART 115200 8N1 | – | – | PA2 TX, PA3 RX ([UM2953 с.21](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=21)); AF1 ([DS-C031 с.35](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=35)) | – |
| LED LD4 | GPIO output | – | – | PA5 ([UM2953 с.16](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=16)) | – |

## Деталі по компонентах

### MPU-6050
- Виводи модуля: SCL – pin 23, SDA – pin 24, INT – pin 12 ([MPU-PS с.21](https://cdn.sparkfun.com/datasheets/Components/General%20IC/PS-MPU-6000A.pdf#page=21)). INT не підключено: у ЛР 2 дані читаються опитуванням кожні 10 мс, переривання за готовністю даних – у наступних ЛР.
- Після скидання PWR_MGMT_1 (0x6B) = 0x40, тобто датчик спить ([MPU-RM с.8](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=8), [с.41](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=41)). Для старту вимірювань треба записати 0x00 (або CLKSEL = 1 – PLL від гіроскопа X).
- Дані: ACCEL_XOUT_H 0x3B ([MPU-RM с.30](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=30)), GYRO_XOUT_H 0x43 ([MPU-RM с.32](https://cdn.sparkfun.com/datasheets/Sensors/Accelerometers/RM-MPU-6000A.pdf#page=32)). Burst-читання 14 байтів з 0x3B дає accel, температуру і gyro за одну транзакцію.
- Модуль GY-521 має власний LDO, тому живлення від 3V3 Nucleo достатнє (3.9 мА).

### SSD1306
- Адреса 7-біт `0111100` = 0x3C ([SSD1306 с.19–20](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=19)).
- Мінімальна ініціалізація: AEh → налаштування → 8Dh 14h (charge pump) → AFh ([SSD1306 с.62](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf#page=62)).
- Ділить шину I²C1 з MPU-6050. Адреси не конфліктують (0x68 і 0x3C).

### SG90
- PWM 50 Гц: TIM3 тактується від 48 МГц, PSC = 47 → 1 МГц, ARR = 19999 → 20 мс. Значення CCR = ширина імпульсу в мкс. Центр – 1500.
- Живлення: 4.8–5 В. Струм у datasheet не вказано, тому сервоприводи живляться від 5 В, а не від 3V3. На реальній платі сумарне споживання від USB ST-LINK обмежене 500 мА ([UM2953 с.13](https://www.st.com/resource/en/user_manual/um2953-stm32-nucleo64-board-mb1717-stmicroelectronics.pdf#page=13)), тож для двох сервоприводів під навантаженням потрібне зовнішнє джерело 5 В.

### Потенціометр
- ADC 12 біт, VAIN від 0 до VREF+ ([DS-C031 с.70](https://www.st.com/resource/en/datasheet/stm32c031c6.pdf#page=70)). Положення задає «мертву зону» фільтра тремтіння 0–10°.

### microSD (SPI)
- Wokwi не має моделі W25Q64, але має `wokwi-microsd-card`, який працює по SPI. Тому журнал траєкторії пишеться на microSD. Інтерфейс той самий (SPI1, master), змінюється лише протокол команд.
- Ініціалізація: ≥ 74 такти при CS = 1, далі CMD0 при CS = 0 → R1 = 0x01, далі CMD8 ([SD-PLS с.228–229](https://academy.cba.mit.edu/classes/networking_communications/SD/SD.pdf#page=228)). На старті SPI ≤ 400 кГц: 48 МГц / 128 = 375 кГц.

## Розподіл пінів

Повна таблиця з AF, роз'ємами morpho, pull-up, бюджетом живлення і розрахунком шин – у [pinout.md](pinout.md).

| Пін | Функція | AF | Arduino |
|---|---|---|---|
| PA0 | ADC1_IN0 – потенціометр | analog | A0 |
| PA1 | MARK – часова мітка для логічного аналізатора (ЛР 2) | GPIO out | A1 |
| PA2 / PA3 | USART2 TX / RX – VCP | AF1 | – |
| PA5 | LD4 – heartbeat | GPIO out | D13 |
| PA6 / PA7 | TIM3_CH1 / CH2 – servo pan / tilt | AF1 | D12 / D11 |
| PA10 | Кнопка MODE | GPIO in, pull-up | D2 |
| PB0 | SD CS | GPIO out | D10 |
| PB3 / PB4 / PB5 | SPI1 SCK / MISO / MOSI | AF0 | D3 / D5 / D6 |
| PB8 / PB9 | I2C1 SCL / SDA | AF6 | D15 / D14 |

## Чому такий набір

- Чотири різні інтерфейси: I²C (IMU + дисплей), PWM (сервоприводи), ADC (потенціометр), SPI (microSD), плюс GPIO (кнопка). Вимога «3 датчики з різними інтерфейсами» виконана із запасом.
- Кожен компонент реалізує конкретну вимогу з [PRD.md](PRD.md): IMU – FR-01/02, сервоприводи – FR-03, потенціометр – FR-04, кнопка – FR-06, microSD – FR-07/08, OLED – FR-09.
