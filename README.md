# Motion-Mirroring Teleoperator (STM32, Wokwi)

Лабораторні роботи з курсу «Системне програмування вбудованих систем». Виконав Гомберг Кирило, ІО-35.

Плата: NUCLEO-C031C6 у симуляторі Wokwi (форма B). Тулчейн: arm-none-eabi-gcc у Docker. Код ініціалізації згенеровано STM32CubeMX і використовує HAL.

## Структура

| Шлях | Вміст |
|---|---|
| `docker/Dockerfile` | Образ тулчейну (ubuntu:22.04 + gcc-arm-none-eabi) |
| `firmware/` | Проєкт STM32CubeMX: `firmware.ioc`, `Core/`, `Drivers/`; `Projects/` – згенеровані CubeMX `Makefile`, startup і лінкер-скрипт |
| `diagram.json`, `wokwi.toml` | Схема і конфігурація симулятора Wokwi |
| `docs/PRD.md` | Вимоги до продукту |
| `docs/hardware-components.md` | Компоненти, інтерфейси, піни з посиланнями на datasheet |
| `docs/report.md`, `docs/report.pdf` | Звіт лабораторної роботи |
| `docs/screenshots/` | Скріншоти CubeMX, UART і логічного аналізатора |
| `tools/` | `vcdcrop.py` (вирізає вікно з VCD) і сесії PulseView з декодерами I²C/SPI |
| `Makefile` | Обгортка: `image`, `build`, `flash`, `monitor` |

## Збірка і запуск

```sh
make image      # один раз: зібрати Docker-образ stm32-build
make build      # компіляція в контейнері → firmware/Projects/build/firmware.elf
make flash      # Wokwi CLI: симуляція з новим ELF; PASS після «tick 3», FAIL на HAL_ERROR;
                # лог UART і VCD → firmware/Projects/build/{uart.log,logic.vcd}
make monitor    # інтерактивна консоль UART симулятора
```

Для `flash` і `monitor` потрібні [wokwi-cli](https://docs.wokwi.com/wokwi-ci/cli-installation) і токен Wokwi CI у змінній `WOKWI_CLI_TOKEN` або у файлі `~/.wokwi_token`. У VS Code симуляцію запускає `F1 → Wokwi: Start Simulator`.

## Логічний аналізатор

```sh
python3 tools/vcdcrop.py firmware/Projects/build/logic.vcd i2c.vcd 60.85 61.85   # вікно в мс
pulseview -i i2c.vcd -I vcd:downsample=10 -s tools/pulseview/i2c.pvs
```
