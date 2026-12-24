#!/bin/sh
# Tests the sender's battery sensor code on a PC. Needs g++.
cd "$(dirname "$0")" || exit 1
out=$(mktemp -d)
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -DDPV_BATTERY_SENSOR -Istubs -I../../lib/DpvBattery -I../../lib/DpvTelemetry \
  -I../../lib/DpvSim test.cpp ../../sender/src/BatterySource.cpp -o "$out/test" && "$out/test"
result=$?
rm -r "$out"
exit $result
