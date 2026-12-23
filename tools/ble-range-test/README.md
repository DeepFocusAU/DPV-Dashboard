# Bluetooth range test

Finds how far Bluetooth reaches through salt water. Uses the normal sender firmware, and a second
ESP32 running this logger in place of the handset. The logger saves to its own memory, because it
can't use USB under water.

    pio run -d sender -t upload
    pio run -d tools/ble-range-test -t upload       (LOLIN D32 Pro)
    pio run -d tools/ble-range-test -e devkit -t upload       (other ESP32 boards)

1. Seal each board, with a battery, in a plastic container. Weigh them down.
2. Mix salt water: 35 g of salt per litre. Fresh water gives a misleadingly long range.
3. Start a stopwatch as you switch on the logger. Its log counts seconds from then.
4. In air, 1 m apart, the logger's LED should blink once a second.
5. Submerge both at least 20 cm, and keep that far from the walls too, or the signal can go around
   through the air.
6. Hold each distance for 60 seconds and write down the time: 2, 5, 10, 15, 20, 30, 50 cm.
7. Repeat at the best distances with one unit turned 90 degrees.
8. Connect USB, open `pio device monitor -d tools/ble-range-test` and type `dump`. Connecting restarts
   the board and starts a new log, so `dump` shows the run before. `list` and `dump 3` show others.

Good is `lost` at 0 and `adverts` near 10 every second. If `adverts` falls below about 3, that
distance has no safety margin.
