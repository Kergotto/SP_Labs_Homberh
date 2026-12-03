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
