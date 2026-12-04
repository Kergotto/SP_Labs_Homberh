#!/bin/sh
# Відтворювані записи аналізатора: Wokwi детермінований, тому вікна з tools/captures.txt стабільні.
# Кожен запис – транзакція самотесту, який виконується після кожного скидання (або кнопкою MODE).
set -e
OUT=firmware/build
CAP=docs/captures
SIM=${SIM:-1500}
WOKWI=${WOKWI:-$(command -v wokwi-cli || echo "$HOME/.wokwi/bin/wokwi-cli")}
WOKWI_CLI_TOKEN=${WOKWI_CLI_TOKEN:-$(cat "$HOME/.wokwi_token")}
export WOKWI_CLI_TOKEN

sim() {
  # без --expect-text симуляція завершується за таймаутом з кодом 42
  "$WOKWI" . --diagram-file "$1" --timeout "$SIM" --vcd-file "$2" --serial-log-file "$3" >/dev/null 2>&1 || [ $? -eq 42 ]
}

python3 tools/probe_setup.py diagram.json $OUT/diagram_timing.json
sim diagram.json $OUT/bus.vcd $OUT/bus_uart.log
sim $OUT/diagram_timing.json $OUT/timing.vcd $OUT/timing_uart.log

mkdir -p $CAP
grep -v '^#' tools/captures.txt | while read -r name src t0 t1 rest; do
  [ -n "$name" ] && python3 tools/vcdcrop.py "$OUT/$src.vcd" "$CAP/$name.vcd" "$t0" "$t1"
done
cp $OUT/bus_uart.log $CAP/uart_bus_run.log
cp $OUT/timing_uart.log $CAP/uart_timing_run.log
docker run --rm -v "$PWD":/workspace -w /workspace --user "$(id -u):$(id -g)" stm32-build sh tools/decode_captures.sh
