# Хостові тести: звичайний gcc, без плати і без HAL
FW      = ../firmware
BUILD   = build
SRC     = $(wildcard $(FW)/Devices/*.c $(FW)/App/*.c)
TESTS   = $(wildcard test_*.c) $(wildcard doubles/*.c) unity/unity.c
CFLAGS  = -std=gnu11 -O0 -g -Wall -Wextra -Werror -I$(FW)/Devices -I$(FW)/App -I$(FW)/Platform -Iunity -Idoubles
COV     = --coverage
MIN_COV ?= 85

.PHONY: all run coverage clean
all: run coverage

$(BUILD)/tests: $(SRC) $(TESTS)
	@mkdir -p $(BUILD)
	gcc $(CFLAGS) $(COV) $(SRC) -x c $(filter-out unity/unity.c,$(TESTS)) -x none $(BUILD)/unity.o -o $@ -lm

$(BUILD)/unity.o: unity/unity.c
	@mkdir -p $(BUILD)
	gcc -std=gnu11 -O0 -g -c $< -o $@

$(BUILD)/tests: $(BUILD)/unity.o

run: $(BUILD)/tests
	find $(BUILD) -name '*.gcda' -delete
	./$(BUILD)/tests

# покриття лише власних шарів Devices/ і App/; app_main – нескінченний цикл, перевіряється в Wokwi
coverage: run
	gcovr -r .. --filter '\.\./firmware/(Devices|App)/' \
		--object-directory . --fail-under-line $(MIN_COV) --print-summary \
		--txt $(BUILD)/coverage.txt
	@cat $(BUILD)/coverage.txt

clean:
	rm -rf $(BUILD)
