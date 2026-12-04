#!/bin/sh
# Декодування всіх записів docs/captures/*.vcd через sigrok-cli → *.txt (анотації) і *.timing.txt (виміри)
cd docs/captures || exit 1
for f in *.vcd; do
  b=${f%.vcd}
  case $b in
    i2c_*) dec="-P i2c:scl=SCL:sda=SDA -A i2c=start:repeat-start:stop:ack:nack:address-read:address-write:data-read:data-write"; ds=10 ;;
    spi_*) dec="-P spi:clk=SCK:mosi=MOSI:miso=MISO:cs=SD_CS:cpol=0:cpha=0,sdcard_spi -A spi=mosi-data:miso-data,sdcard_spi=cmd-reply"; ds=10 ;;
    uart_*) dec="-P uart:rx=UART_TX:baudrate=115200:format=ascii -A uart=rx-data"; ds=100 ;;
    pwm_*) dec="-P pwm:data=PWM_PAN"; ds=100 ;;
    adc_*) dec="-P pwm:data=MARK"; ds=10 ;;
    *) continue ;;
  esac
  # shellcheck disable=SC2086
  sigrok-cli -i "$f" -I vcd:downsample=$ds --protocol-decoder-samplenum $dec > "$b.txt" 2>&1
  python3 ../../tools/vcd_measure.py "$f" > "$b.timing.txt"
  echo "$b: $(wc -l < "$b.txt") annotation lines (samplerate $((1000 / ds)) MHz)"
done
