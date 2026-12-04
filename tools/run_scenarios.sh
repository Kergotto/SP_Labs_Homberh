#!/bin/sh
# запуск сценаріїв ЛР3/ЛР4: UART-лог і підсумок VCD → docs/metrics/, повний VCD → firmware/build/
# використання: [M=docs/metrics/lab4] sh tools/run_scenarios.sh [s1_idle s2_nominal ...]
set -e
W=${WOKWI:-$(command -v wokwi-cli || echo "$HOME/.wokwi/bin/wokwi-cli")}
B=firmware/build
M=${M:-docs/metrics}
mkdir -p $M
python3 tools/scenarios.py
python3 tools/probe_setup.py diagram.json $B/diagram_rt.json rt
python3 tools/probe_setup.py diagram.json $B/diagram_rtf.json rtf
NAMES=${*:-"s1_idle s2_nominal s3_worst s3_worst2 s_flood s_fail s_break s_power s_fr s_rec60 s_boot"}
for n in $NAMES; do
  echo "== $n"
  D=$B/diagram_rt.json
  [ $n = s_fail ] || [ $n = s_boot ] && D=$B/diagram_rtf.json
  # безкоштовний план Wokwi обриває сесію через 5 хв: 60-секундний запис – без VCD
  # результати попереднього прогону замінюються лише після успішного
  if [ $n = s_rec60 ]; then
    $W . --scenario tools/scenarios/$n.yaml --timeout 900000 --serial-log-file $B/$n.log -q \
      && mv $B/$n.log $M/$n.log || echo "rc=$? ($n)"
    continue
  fi
  rm -f $B/$n.vcd
  $W . --diagram-file $D --scenario tools/scenarios/$n.yaml --timeout 900000 \
    --serial-log-file $B/$n.log --vcd-file $B/$n.vcd -q \
    && mv $B/$n.log $M/$n.log && python3 tools/vcd_rt.py $B/$n.vcd > $M/$n.vcd.txt || echo "rc=$? ($n)"
done
