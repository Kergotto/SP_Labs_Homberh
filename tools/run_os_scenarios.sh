#!/bin/sh
# ЛР4: усі сценарії ЛР3 і сценарії ОС (7.2) на прошивці з FreeRTOS → docs/metrics/lab4/
# кожен варіант ядра – окрема збірка; наприкінці відновлюється звичайна
set -e
export M=docs/metrics/lab4
make build
sh tools/run_scenarios.sh ${*:-s1_idle s2_nominal s3_worst s3_worst2 s_flood s_fail s_break s_power s_fr s_rec60 s_boot} \
  o_inv_sem o_inv_mutex o_stack o_starve o_heap o_bench
make build OS_STACK_CHECK=0
sh tools/run_scenarios.sh o_stack_nochk
make build OS_HEAP=4600
sh tools/run_scenarios.sh o_heap_boot
make build OS_TICK_HZ=100
sh tools/run_scenarios.sh s3_100hz
make build
