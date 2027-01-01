#!/bin/sh
# Tests the sender's battery sensor code on a PC, with the ESP32's own pins, an ADS1115 and a clamp-on ring sensor. Needs g++.
cd "$(dirname "$0")" || exit 1
out=$(mktemp -d)
result=0
for option in -DESP32_PINS -DDPV_ADS1115 -DDPV_RING_SENSOR "-DDPV_ADS1115 -DDPV_RING_SENSOR"; do
echo "$option"
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -DDPV_BATTERY_SENSOR $option -Istubs -I../../lib/DpvBattery -I../../lib/DpvTelemetry \
  -I../../lib/DpvSim test.cpp ../../sender/src/BatterySource.cpp ../../sender/src/Ads1115.cpp -o "$out/test" && "$out/test" || result=1
done
rm -r "$out"
exit $result
