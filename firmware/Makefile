# Власний Makefile: CubeMX при кожній генерації перезаписує Projects/Makefile
TARGET  = firmware
BUILD   = build
PREFIX  = arm-none-eabi-
CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
SIZE    = $(PREFIX)size

MCU  = -mcpu=cortex-m0plus -mthumb
DEFS = -DUSE_HAL_DRIVER -DSTM32C031xx
INC  = -ICore/Inc -IPlatform -IDevices -IApp \
       -IDrivers/STM32C0xx_HAL_Driver/Inc \
       -IDrivers/CMSIS/Device/ST/STM32C0xx/Include -IDrivers/CMSIS/Include

# лише модулі, функції яких реально викликаються (обґрунтування – docs/architecture.md)
HAL_MODULES = hal hal_cortex hal_rcc hal_rcc_ex hal_gpio hal_adc hal_adc_ex \
              hal_i2c hal_i2c_ex hal_spi hal_tim hal_tim_ex hal_uart

VENDOR_SRC = $(HAL_MODULES:%=Drivers/STM32C0xx_HAL_Driver/Src/stm32c0xx_%.c) \
             Core/Src/system_stm32c0xx.c Core/Src/syscalls.c Core/Src/sysmem.c
OWN_SRC    = Core/Src/main.c Core/Src/stm32c0xx_it.c Core/Src/stm32c0xx_hal_msp.c \
             $(wildcard Platform/*.c Devices/*.c App/*.c)

FW_REV ?= unknown
CFLAGS  = $(MCU) $(DEFS) $(INC) -std=gnu11 -Os -g -ffunction-sections -fdata-sections -MMD -MP -fstack-usage -fcallgraph-info=su
OWN_W   = -Wall -Wextra -Werror
VENDOR_W = -w
LDFLAGS = $(MCU) -specs=nano.specs -TProjects/STM32C031xx_FLASH.ld -lc -lm -lnosys \
          -Wl,-Map=$(BUILD)/$(TARGET).map,--cref -Wl,--gc-sections -Wl,--print-memory-usage

OWN_OBJ    = $(OWN_SRC:%.c=$(BUILD)/%.o)
VENDOR_C   = $(VENDOR_SRC:%.c=$(BUILD)/%.o)
VENDOR_OBJ = $(VENDOR_C) $(BUILD)/startup.o

.PHONY: all layers clean FORCE
all: layers $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).hex

layers:
	@python3 ../tools/check_layers.py .

# хеш змінюється без зміни файлу, тому version.o збирається щоразу
$(BUILD)/App/version.o: FORCE
$(BUILD)/App/version.o: CFLAGS += -DFW_REV=\"$(FW_REV)\"

$(OWN_OBJ): $(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) $(OWN_W) $< -o $@

$(VENDOR_C): $(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) $(VENDOR_W) $< -o $@

$(BUILD)/startup.o: Projects/startup_stm32c031xx.s
	@mkdir -p $(dir $@)
	$(CC) -c $(MCU) -x assembler-with-cpp $< -o $@

$(BUILD)/$(TARGET).elf: $(OWN_OBJ) $(VENDOR_OBJ)
	$(CC) $^ $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
