IMAGE   ?= stm32-build
WOKWI   ?= $(shell command -v wokwi-cli || echo $(HOME)/.wokwi/bin/wokwi-cli)
SIM_MS  ?= 3000
OUT      = firmware/build
DOCKER   = docker run --rm -v $(CURDIR):/workspace -w /workspace --user $$(id -u):$$(id -g) $(IMAGE)

WOKWI_CLI_TOKEN ?= $(shell cat $(HOME)/.wokwi_token 2>/dev/null)
export WOKWI_CLI_TOKEN

.PHONY: all image build flash monitor test capture scenarios clean

all: build

image:
	docker build -t $(IMAGE) docker/

FW_REV := $(shell git describe --always --dirty --abbrev=7 2>/dev/null || echo unknown)

build:
	$(DOCKER) make -C firmware -j4 all FW_REV=$(FW_REV) $(foreach v,OS_TICK_HZ OS_HEAP OS_STACK_CHECK,$(if $($(v)),$(v)=$($(v))))

# Форма B: «прошивка» = запуск симулятора Wokwi з новим ELF; PASS – самотест без жодного FAIL
flash: build
	$(WOKWI) . --timeout $(SIM_MS) --expect-text "SELFTEST END fail=0" --fail-text " FAIL " \
		--serial-log-file $(OUT)/uart.log --vcd-file $(OUT)/logic.vcd

monitor:
	$(WOKWI) . --interactive --timeout 600000

test:
	$(DOCKER) make -C tests

# записи логічного аналізатора → docs/captures/ (два варіанти підключення щупів)
capture: build
	sh tools/capture.sh

# сценарії ЛР3 (S1–S3, відмови, точка зламу, 60-секундний запис) → docs/metrics/
scenarios: build
	sh tools/run_scenarios.sh

clean:
	rm -rf $(OUT) tests/build
