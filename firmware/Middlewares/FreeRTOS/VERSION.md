# FreeRTOS-Kernel

- Версія: V11.1.0
- Джерело: https://github.com/FreeRTOS/FreeRTOS-Kernel, тег `V11.1.0`, коміт `dbf70559b27d39c1fdb68dfb9a32140b6a6777a0`
- Скопійовано без змін: `tasks.c`, `queue.c`, `list.c`, `include/`, `portable/GCC/ARM_CM0/`, `portable/MemMang/heap_1.c`, `LICENSE.md` (MIT)
- Не використовуються: `timers.c`, `event_groups.c`, `stream_buffer.c`, `croutine.c`, інші порти та схеми heap
- Налаштування – `firmware/Os/FreeRTOSConfig.h`; перейменування обробників порту і обгортки критичних секцій – `firmware/Makefile`, `firmware/Os/os.c`
