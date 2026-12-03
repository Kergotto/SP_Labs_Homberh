# Motion-Mirroring Teleoperator (STM32, Wokwi)

Лабораторні роботи з курсу «Системне програмування вбудованих систем». Виконав Гомберг Кирило, ІО-35.

Плата: NUCLEO-C031C6 у симуляторі Wokwi (форма B). Тулчейн: arm-none-eabi-gcc у Docker. Код ініціалізації згенеровано STM32CubeMX і використовує HAL.

## Структура

| Шлях | Вміст |
|---|---|
| `docker/Dockerfile` | Образ тулчейну (ubuntu:22.04 + gcc-arm-none-eabi) |
| `firmware/` | Проєкт STM32CubeMX (`firmware.ioc`, `Core/`, `Drivers/`, `Makefile`) |
| `diagram.json`, `wokwi.toml` | Схема і конфігурація симулятора Wokwi |
| `docs/PRD.md` | Вимоги до продукту |
| `docs/hardware-components.md` | Компоненти, інтерфейси, піни з посиланнями на datasheet |
| `docs/report.md`, `docs/report.pdf` | Звіт лабораторної роботи |
| `Makefile` | Обгортка: `image`, `build`, `flash`, `monitor` |

## Збірка і запуск

```sh
make image      # один раз: зібрати Docker-образ stm32-build
make build      # компіляція в контейнері → firmware/build/firmware.elf
make flash      # Wokwi CLI: запуск симуляції з новим ELF, лог UART і VCD
make monitor    # інтерактивна консоль UART симулятора
```

Для `flash` і `monitor` потрібні [wokwi-cli](https://docs.wokwi.com/wokwi-ci/cli-installation) і змінна `WOKWI_CLI_TOKEN`. У VS Code симуляцію запускає `F1 → Wokwi: Start Simulator`.
