# Motion-Mirroring Teleoperator (STM32, Wokwi)

Лабораторні роботи з курсу «Системне програмування вбудованих систем». Виконав Гомберг Кирило, ІО-35.

Плата: NUCLEO-C031C6 у симуляторі Wokwi (форма B). Тулчейн: arm-none-eabi-gcc у Docker. Код ініціалізації згенеровано STM32CubeMX і використовує HAL.

## Структура

| Шлях | Вміст |
|---|---|
| `docker/Dockerfile` | Образ тулчейну з фіксованими версіями: arm-none-eabi-gcc, gcc хоста, gcovr, sigrok-cli |
| `firmware/Core/`, `firmware/Drivers/`, `firmware/firmware.ioc` | Код CubeMX і HAL STM32CubeC0 1.4.1 |
| `firmware/Platform/` | `board.c` – єдиний власний шар, що працює з HAL |
| `firmware/Devices/` | Драйвери MPU-6050, SSD1306, microSD (SPI), SG90 |
| `firmware/App/` | Цикл 10 мс, самотест, математика телеоперації |
| `firmware/Makefile` | Збірка прошивки з `-Wall -Wextra -Werror` і перевіркою шарів |
| `tests/` | Хостові тести (Unity 2.6.0), mock і fake шин, поріг покриття |
| `diagram.json`, `wokwi.toml` | Схема і конфігурація симулятора Wokwi |
| `.github/workflows/ci.yml` | CI на кожен pull request: збірка і тести |
| `docs/PRD.md`, `docs/hardware-components.md` | Вимоги і компоненти (ЛР 1) |
| `docs/pinout.md` | Розпіновка, адреси, бюджет живлення, параметри шин, відхилені варіанти |
| `docs/architecture.md` | Шари, правила залежностей, модулі HAL, версії |
| `docs/captures/` | Записи аналізатора (VCD), декодування, виміри, [аналіз](docs/captures/analysis.md) |
| `docs/report.md`, `docs/lab2-report.md` | Звіти ЛР 1 і ЛР 2 (і PDF) |
| `tools/` | Перевірка шарів, запис і декодування аналізатора, сесії PulseView |

## Збірка і запуск

```sh
make image      # один раз: Docker-образ stm32-build
make build      # перевірка шарів + компіляція → firmware/build/firmware.elf
make flash      # Wokwi CLI: симуляція з новим ELF; PASS – рядок «SELFTEST END fail=0»,
                # FAIL – будь-який « FAIL »; лог UART і VCD → firmware/build/{uart.log,logic.vcd}
make test       # хостові тести і покриття (поріг 85 % рядків)
make capture    # записи аналізатора → docs/captures/ (*.vcd, *.txt, *.timing.txt)
make monitor    # інтерактивна консоль UART симулятора
make scenarios  # ЛР3: сценарії S1–S3 і 6.2 → docs/metrics/ (лог UART і підсумок VCD)
py -3 tools/long_run.py  # ЛР3: годинний прогін у симуляторі VS Code через RFC2217, без хвилин Wokwi CI
```

ЛР3: результати – [docs/metrics/results.md](docs/metrics/results.md), реєстр обмежень – [docs/limitations.md](docs/limitations.md), базова лінія для ЛР4 – [docs/baseline-lab4.md](docs/baseline-lab4.md), звіт – [docs/lab3-report.md](docs/lab3-report.md).

Для `flash`, `capture` і `monitor` потрібні [wokwi-cli](https://docs.wokwi.com/wokwi-ci/cli-installation) і токен Wokwi CI у змінній `WOKWI_CLI_TOKEN` або у файлі `~/.wokwi_token`. У VS Code симуляцію запускає `F1 → Wokwi: Start Simulator`.

## Самотест

Після кожного скидання і за кнопкою MODE прошивка друкує в UART рядки, які легко розібрати скриптом:

```
SELFTEST BEGIN
ST <пристрій> <PASS|FAIL> ключ=значення ...
SELFTEST END fail=0 pass=8
```

## Логічний аналізатор

Wokwi записує один аналізатор на 8 каналів, тому `make capture` запускає дві симуляції з різним підключенням щупів (`bus` – протоколи, `timing` – MARK і цикл 10 мс). Вікна записів задано в `tools/captures.txt`.

```sh
pulseview -i docs/captures/i2c_mpu6050_whoami.vcd -I vcd:downsample=10 -s tools/pulseview/i2c.pvs
pulseview -i docs/captures/spi_sd_init.vcd -I vcd:downsample=10 -s tools/pulseview/spi.pvs
```
