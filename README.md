# DPV Dashboard

## [Start here: the info page, with a summary, photos and features](docs/info.md)

**Your DPV's battery, power and range, with a compass, depth and dive time, on one screen in front of you.**

<a href="docs/info.md"><img src="docs/info/photo-attitude.jpg" width="420" alt="The handset showing the horizon, heading and DPV battery"></a>

- **Compass** with heading lock, plus roll and pitch
- **DPV battery**: charge, volts, amps, watts and estimated range
- **Dive**: depth, time and water temperature
- **Alarms** for low battery, lost signal and failed sensors

**This is a prototype. Don't rely on it for depth, time or range: dive with your own computer and plan.**

The rest of this page is the build and setup guide. See also the [technical notes](docs/technical.md).

## What's in this repo

A sender unit inside the DPV broadcasts battery data to a handset, which adds depth, dive time,
heading and attitude. Bluetooth stands in for the final underwater radio during bench testing. A 433 MHz
LoRa link can take its place, as a proof of concept: see [docs/lora.md](docs/lora.md) for its boards,
wiring and range test.

| Folder | What it is |
|---|---|
| `/` (this project) | Handset firmware: LOLIN D32 Pro with an Adafruit 2.0" (ST7789) or LOLIN 2.4" (ILI9341) screen |
| `sender/` | Sender firmware: TENSTAR T-Display (ESP32, 16 MB), or a small ESP32-C3 board with a 0.42" OLED as a test sender, or a Heltec WiFi LoRa 32 for LoRa. Real battery readings need an ACS758 sensor and the `heltec_v2_sensor` build |
| `lib/` | Code shared by both, and the interface |
| `tools/web-page/` | Runs the boards' web page on a PC |
| `tools/ble-range-test/` | Logs Bluetooth range under water |
| `tools/info-page/` | Makes the info page's pictures from the handset's screen code |
| `hardware/` | Printed parts: hull mount and bezel |
| `tools/ui-preview/` | Runs the interface on a PC: checks and screenshots |
| `tools/dpv-list/` | Makes the DPV default list from the Excel file, at each build |
| `docs/DPV-Defaults-Master.xlsx` | The DPV default list. Add a DPV or change one here, then build |

## Handset wiring

| Part | D32 Pro pins |
|---|---|
| Adafruit 2.0" screen | SCK 18, MOSI 23, LCD CS 14, D/C 27, RESET 33, VIN 3.3 V, GND. Optional: BACKLIGHT 32 |
| or LOLIN 2.4" screen | TFT port cable, which uses the same pins |
| or MSP2008 2.0" screen | TFT port cable, see the diagram |
| NEXT button | GPIO 2 to GPIO 15 |
| SELECT button | GPIO 25 to GPIO 13 |
| Blue Robotics Bar30 | SDA (white) 19, SCL (green) 4, 3.3 V, GND. With the LOLIN 2.4" screen: SDA 21, SCL 22 |
| Adafruit LSM9DS1 | SDA 21, SCL 22, 3.3 V, GND |
| Ra-02 LoRa module, if used | See [docs/lora.md](docs/lora.md) |

![Wiring diagram](docs/handset-d32pro.svg)

Where the pins are on the board, and which ribbon wires to use:

![Pin positions](docs/handset-d32pro-pins.svg)

Every wire runs from a pin to a pin. The Bar30 has no pull-ups of its own, so it uses the two on GPIO 19 and 4 that
the D32 Pro has for its microSD slot. **Leave the slot empty.** The firmware holds GPIO 13 and 15 high for the
buttons, also in deep sleep, and a button wired to 3.3 V instead still works. This wiring works on the
prototype handset.

Without the BACKLIGHT wire the Adafruit screen works, but at full brightness only, and turning the screen
off blanks the picture and leaves the backlight on.

A smaller LOLIN32 Lite type board with an MSP2008 2.0" screen can take the place of the D32 Pro: see
[docs/lolin32-lite.md](docs/lolin32-lite.md). It has not been tried on hardware yet.

A Bar02 needs `DEPTH_MODEL` changed in `src/Sensors.cpp`. A Bar100 is not supported. How the LSM9DS1
lies in the housing is set with Settings > Handset > Sensor Y arrow: Forward if its printed Y arrow points away
from the driver, or Right, Back or Left, with the chip side up. Attitude zero with a nose lift finds it by itself,
for any side up.

## Load the firmware

    pio run -t upload                (handset with Adafruit 2.0" screen)
    pio run -e lolin_24 -t upload    (handset with LOLIN 2.4" screen)
    pio run -e lite_20 -t upload     (smaller handset: LOLIN32 Lite with MSP2008 screen)
    pio run -d sender -t upload      (sender, T-Display)
    pio run -d sender -e c3_oled -t upload    (test sender, ESP32-C3 with OLED)

For LoRa, both ends need the LoRa firmware. **Fit the antennas before powering either one.**

    pio run -e adafruit_20_lora -t upload     (handset)
    pio run -e lite_20_lora -t upload         (smaller handset)
    pio run -d sender -e heltec_v2 -t upload  (sender, Heltec V1 or V2 and clones)
    pio run -d sender -e heltec_v3 -t upload  (sender, Heltec V3 and clones)

    pio run -d sender -e heltec_v2_sensor -t upload  (the same, reading the DPV battery)
    pio run -d sender -e all_packs -t upload         (clamp-on current sensor, powered by any pack from 24 V to 16S)
    pio run -d sender -e cuda_12s -t upload          (the 12S rig with an ADS1115, for the DiveX Cuda)
    pio run -d sender -e cuda_12s_ble -t upload      (the same rig over Bluetooth, for a handset without LoRa)

`heltec_v2_sensor` reads an ACS758-050B current sensor board in the pack positive and a 100k and 3.9k divider
for the volts, on any pack from 24 V lead acid to 14S lithium. Wiring is in `docs/sender-sensing/README.md`. Calibrate it over USB before first use:
`zero` with the motor off, then `volts 25.2` with what a multimeter shows. `amps 8.4` does the same with an ammeter. `flip` swaps the direction if amps show
negative with the motor running. The energy count is saved, charging takes energy off it, and it is not counted
while the simulator is on. Less than 1 A counts as none. Pins, resistors and limits are build flags in
`sender/src/BatterySource.h`. Test the code on a PC with `tools/battery-meter-test/run.sh`.
`all_packs` is wired as in `docs/sender-sensing/all-packs.md`.
`cuda_12s` works the same way through an ADS1115 module: see `docs/sender-sensing/cuda-12s.md`.

The ESP32-C3 test sender starts with its simulator on. Its screen shows the state and sender id, volts and
amps, energy used and temperature, and the number of the last reading sent.

After the first load over USB, both can be loaded over Wi-Fi: see [docs/wifi.md](docs/wifi.md).

## Use

NEXT changes page. SELECT opens settings; there NEXT moves down (hold to repeat) and SELECT edits,
then saves. The DPV and Handset items open their own menus, as do Single and Doubles inside DPV (Simulator
is in Handset); in those, pressing SELECT twice on Back leaves
settings. Battery capacity, watts and Wh per 100 m are set a digit at a time: NEXT changes the
marked digit and SELECT goes to the next one, then saves. Settings close by themselves after a minute,
or 15 seconds during a dive. On the compass page SELECT locks the current heading instead, or clears it. The
other pages with a compass strip mark it in yellow, with an arrow at the end of the strip when it is out of view. With no
buttons wired, type `n` and `s` in the serial monitor.

The bars beside the handset battery are the strength of the DPV's signal, as on a phone. With LoRa each is 5 dB, see
[docs/lora.md](docs/lora.md). With Bluetooth each is 10 dB, and four is -65 dBm or better. Full makes them up, and Compass
mode has none, as its radio is off.

The handset goes into deep sleep after 5 minutes without movement or a button press. Change the time or
turn it off with Settings > Handset > Sleep when still. To wake it, press NEXT and SELECT together: both within
half a second, in either order, so piezo buttons that only pulse work. It then restarts on the main page.
It stays awake:

- while deeper than 0.3 m, and for 10 minutes after, so the dive times aren't lost
- while the motion sensor is missing or not answering
- if the depth sensor was working and stopped, as that may be during a dive
- while the Full simulator is on, which is at most 30 minutes after each start or wake

Settings > Simulator:

| Mode | DPV data | Depth, time and water temperature |
|---|---|---|
| Handset only | Whatever the sender sends | Made up |
| Sender only | Made up by the sender, sent over Bluetooth | Real |
| Both | Made up by the sender, sent over Bluetooth | Made up |
| Full | Made up by the handset, no sender needed | Made up |

Except in Full, heading and attitude are always real, and depth, time and temperature are only made up
until the depth sensor answers: after that they are real, and losing the sensor shows as a fault.

Full makes up everything, including heading, attitude and the handset battery, even with real sensors
connected. It repeats a 6 minute dive to 18 m and runs both batteries down in 10 to 15 minutes. It
stops by itself after 30 minutes, or if a connected depth sensor goes below 0.5 m or stops answering.
**Without a depth sensor it can't tell that it is under water, so never dive with Full on.**

**Simulated data is not marked on the screen**, except for an amber message in place of the DPV charge if made up DPV data is
still arriving when the real depth sensor is below 0.5 m. The simulator stops by itself if the
real depth sensor goes below 0.5 m.

In Compass mode nothing is asked of the sender, but the mode chosen comes back with Single or Doubles.

The last simulator mode chosen is saved, and used again after a restart or new firmware. A real dive
turns it off for good. If Full stops for another reason, it starts again with the next restart.

**Testing without a depth sensor:** choose Settings > Handset > Simulator > Handset only. Depth, dive time,
water temperature and surface pressure are then made up, and everything else stays real. The made up dive
repeats every 6 minutes: 10 s at the surface, 1 minute down to 18 m, 2.5 minutes there, 2 minutes up and 20 s
at the surface. The handset still goes to sleep when left still, which starts the dive again, so set Sleep
when still to Off for longer tests.

The handset remembers that a depth sensor has answered. If it doesn't answer after a later restart, that
shows as NO DEPTH SENSOR even if a simulator was on, and never as made up depth. After taking the sensor
out of a handset for bench tests, choose the simulator again.

If the depth sensor is lost during a dive, the dive time keeps counting. An alarm that starts during a
dive turns the screen back on.

NO DPV SIGNAL only shows after looking for the DPV for 5 seconds (16 with long range LoRa), when starting, pairing or leaving
Compass mode, and NO DEPTH SENSOR 1.5 seconds after starting. A failed depth reading is tried again for up to half a second before it is an alarm.

Reset charge count needs a second press, then shows whether the sender did it.

Dive times follow the rules of Shearwater computers:

- A dive starts at 0.9 m, their 1100 mbar at sea level. It is measured from the surface, so it is the same at altitude.
- Shallower than 0.5 m, bottom time stops and the time at the surface shows in its place, in green, as SURF TIME.
- Diving again within Settings > Handset > End dive delay carries on the same bottom time, without the time at the
  surface. After it, bottom time starts again from zero. The delay is 1 minute, and can be 20 seconds to 10 minutes.
- Between 0.5 and 0.9 m nothing changes, so waves don't switch it. Losing the depth sensor changes nothing either.
- A restart or deep sleep loses both times. If it restarts during a dive, bottom time starts again from zero.

Until a dive starts, and at the surface after it, pages show the depth sensor's pressure in millibar in place of depth, labelled SURFACE.

Zero depth is the air pressure measured in the first 10 seconds after a start or wake, so leave the
handset still and out of the water that long. It then follows the weather, down
by any amount but up by no more than 10 mbar, so that a very slow descent still counts as a dive. If the handset starts under
water, it uses the last air pressure it measured. The one case it can't recognise is starting while held
still less than about 0.7 m down: depth then reads too shallow by that much, until it comes up.

With Battery cells set, the battery percentage comes from the pack's volts after a minute with no current. While the
motor runs it stays at the last value, less the watt hours used since if Battery capacity is set too. It is rough for
NiMH, whose volts hardly change between about 30% and 80%, and wrong for LiFePO4. With only the capacity set, it counts
watt hours down from a full pack. With neither it shows `--`.

Settings > DPV > Default fills in the figures of a known DPV: choose its maker, then the model. It sets the battery and
the watts and Wh per 100 m in Single and Doubles. Only those settings are used afterwards, so change any of
them to suit you, such as your own Wh per 100 m measured over a swim. Choosing the DPV again puts the list's figures back.

Range is the Wh left over the Wh per 100 m for the dive mode, at cruise. AT MAX is the same at full speed, and needs the
cruise and max watts too: it takes the DPV's listed use at full speed, scaled by how your figures differ from the
list's, or without a listed DPV assumes that power rises with the cube of speed.

Battery cells is the type and its number of cells. The
volts on the power page turn red outside 3.0 to 4.25 V a lithium cell, 1.0 to 1.52 V a NiMH cell, or the lead acid limits. The motor bar is
the measured watts as a percentage of the max watts for the dive mode, which is best set to the watts the power page shows
at full speed. Until it is set, 100% is 50 A at the pack's present voltage. All of these are saved for each DPV, and change when you pair a different one. Units
switches between Metric and Stupid (feet and miles). Heading shows `--` until the compass is
calibrated: choose Compass, then turn the handset slowly through every direction for 30 seconds,
mounted as it will be used.

The DPV power page shows range, water temperature, volts, amps, watts, Wh left and used, and range at full speed.
Single or Doubles, which range depends on, is in settings only.

On the main page a thick bar leans the way the DPV does, so its right end is down when rolled right, and moves with
pitch behind an amber dot, up to 30 degrees. The dial on the attitude page shows the horizon instead, as in a plane. It is white within 5 degrees of level, red when rolled left and green when rolled right.

Settings > Handset > Attitude zero makes the way the handset is held now read as level, and finds which way is forward.
Zero with the handset in its final mount:

1. Choose Zero now and hold the DPV level and still for 2 seconds. It fails if the handset moves more than 10 degrees.
2. When it says "Lift nose, hold", lift the DPV's nose about 30 degrees, straight up, and hold it there for a second.
3. It says Done, and Sensor Y arrow says By zero, as that setting is then not used.

Each step is also in a bar at the top of every page, and the result for 6 seconds, as the zero can be started from the web
page too. If the nose isn't lifted 20 degrees within 20 seconds, only level is saved, and forward still comes from Sensor Y arrow, and the
setting reads "Set, no lift". A
setting 90 degrees off there swaps roll and pitch, and puts the heading 90 degrees out. SELECT also offers Remove and Cancel.
The zero corrects roll, pitch and the heading's tilt compensation and is saved in the handset. A crooked lift makes no
difference if the sensor is square to the DPV, or tilted only forward or only sideways. Tilted steeply both ways, heading and
roll were up to 18 degrees out in tests. The heading also needs a compass calibration done in that mount, away from metal.

The compass page has no DPV charge or signal bars. The DPV's line comes back at its bottom for any message about the DPV, such as NO
DPV SIGNAL, and at 10% charge or less.

A DPV can have a name of up to 12 characters, which the menu shows instead of its id. Set it on the handset's web page.

Settings > Dive mode is Single, Doubles or Compass. Compass is for use without a DPV: the power page,
charge, motor power, DPV alarms and DPV settings are hidden, the radio stops listening, and the main
page shows temperature in place of motor power. Saved DPV settings are kept.

Settings > Handset > Wi-Fi turns on a web page to load firmware and change every setting. Settings > DPV > DPV sender
Wi-Fi does the same for the sender. Wi-Fi is off otherwise. See [docs/wifi.md](docs/wifi.md).

## Not finished

- Firmware updates over Wi-Fi work on the prototype handset. They have not been tried on a sender.
- Voltage and current sensing works on the 12S sender (`cuda_12s`). `heltec_v2_sensor` has only been tested against a pretend sensor on a PC.
- The Bluetooth company id 0xFFFF is for testing only.
