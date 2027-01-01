# DPV Dashboard: technical notes

How it is built, what has been tested and what is planned. For what it does, see the [info page](info.md).
To wire, load and set it up, see the [README](../README.md).

[Architecture](#architecture) · [LoRa workaround](#lora-is-a-workaround-for-testing) · [Range figures](#range-figures) ·
[Display](#display) · [Power saving](#power-saving-remove-the-motion-sensors-led) · [Test status](#test-status) · [Backlog](#backlog)

## Architecture

![Sender, radio link and handset](info/architecture.svg)

- **Sender:** the current sensor and voltage divider go through a converter to the ESP32, which counts the energy and sends a 16 byte
  reading once a second. This is the 12S version for the Cuda. A simpler version uses the ESP32's own inputs, see
  [sender sensing](sender-sensing/README.md).
- **Handset:** checks each reading, then combines it with its own depth and motion sensors. Charge, range, motor power and alarms are all
  worked out here, so the sender stays simple.
- **Separate sensor wires:** the depth and motion sensors have an I2C bus each, so a fault on one can't take down the other.
- **Radio:** the reading is the same over LoRa and Bluetooth, and is small enough for a slow low frequency link later.
- **Motor control:** the DPV's trigger and motor speed run on their own Arduino Nano. The dashboard can't affect them.

Wiring: [handset](handset-d32pro.svg), [real pin positions](handset-d32pro-pins.svg), [12S sender](sender-sensing/cuda-12s.md),
[LoRa](lora.md). Printed parts: [hull mount](../hardware/hull-mount/README.md), [bezel](../hardware/bezel/README.md).

## LoRa is a workaround for testing

**LoRa at 433 MHz is not the final radio.** It was chosen to test the whole system with parts already owned, before paying for
a custom board. Salt water absorbs it, so it can only cross a short gap.

| | |
|---|---|
| Calculated range in the sea | About 10 to 20 cm |
| In air, closed alloy Cuda hull, 60 cm away | 95 to 100% of readings heard, on Normal range |
| First water test, Normal range | Some signal, with drops that came and went |
| Long range | 100% heard on the bench in air. Not tested in water |

What that means for now:

- Use it with the handset mounted on the DPV, close to the sender's antenna. It is not suitable for a wrist handset.
- Aluminium blocks 433 MHz. What gets out of an alloy hull comes through its gaps and plastic parts, so a plastic hull should do better.
- Long range (Settings > DPV > Radio range) gains only about 1.5 cm in the sea, and updates every 5 seconds instead of 1.
- When the signal goes, DPV figures are replaced by NO DPV SIGNAL: after 5 seconds on Normal, or 16 on Long.

**On the backlog:** a lower frequency magnetic link, which sea water weakens far less. A 125 kHz board has been drawn, calculated to
reach about 1 m, and is paused on the branch
[`claude/project-thread-v0cnc4`](https://github.com/DeepFocusAU/DPV-Dashboard/tree/claude/project-thread-v0cnc4/hardware/dive-module).
38 kHz is to be compared again. An alloy hull also weakens these, so its coil would go outside.

## Range figures

Range is the energy left divided by the Wh used per 100 m. Those Wh per 100 m depend on the diver, equipment and speed, so
**the range shown is only a guide until they are your own**.

| | |
|---|---|
| **Now** | Choosing a DPV loads a benchmark diver's figures. 22 of the 36 are from the Tahoe Benchmark (2009 and 2011 tests, 2011 report), 6 are estimated from it, and 8 use the maker's figures. |
| **Now, by hand** | You can type in your own Wh per 100 m, cruise watts and max watts, for single and doubles: Settings > DPV > Single or Doubles, or the web page. They are saved for each DPV. This has not been checked against a real swim. |
| **Backlog** | Range calibration: the handset measures your figures on a timed or measured run and saves them, so you don't have to work them out. |

To work them out by hand: note USED Wh on the DPV power page, swim a measured distance at cruise, and divide the Wh used by the
distance in hundreds of metres. The figures and their sources are in [DPV-Defaults-Master.xlsx](DPV-Defaults-Master.xlsx), which also has a
range calculator.

## Display

A 2.0" IPS screen (MSP2008), brighter than the Shearwater Petrel 2's but with a smaller area.

| | This handset | Shearwater Petrel 2 |
|---|---|---|
| Type | [2.0" IPS LCD](https://www.lcdwiki.com/2.0inch_IPS_Module) | [2.4" LCD](https://www.sublub.nl/files/Perdix-vs-Petrel-2-comparison_6301260719079.pdf) |
| Pixels | 320 x 240 | 320 x 240 (QVGA) |
| Picture area | 40.8 x 30.6 mm | About 49 x 37 mm, worked out from 2.4" |
| Rated brightness | 340 cd/m² | No published figure found |

- The area is about 30% smaller than the Petrel 2's.
- "Brighter" is Damien's own comparison, not a measurement, as no brightness figure was found for the Petrel 2.
- **It is still hard to read in full sun.** In the first water test it was not bright enough there, and small for ageing eyes. The figures
  have been made larger since. A brighter screen is on the backlog.

## Power saving: remove the motion sensor's LED

The power LED on the handset's LSM9DS1 (9-DOF) board stays lit in deep sleep. The D32 Pro keeps its 3.3 V
supply on while asleep, and the LED runs straight from that supply, so the firmware can't switch it off. The
sensor itself is powered down by the firmware before sleep.

To save the battery, remove the LED or the resistor in series with it. Disconnect the battery and USB first.
The saving has not been measured.

## Test status

As of 26 December 2026.

| | |
|---|---|
| On real boards | All pages at about 19 frames a second, buttons, sleep and wake, depth and motion sensors, attitude zero, dive timing, LoRa and Bluetooth in air, and earlier firmware loaded over Wi-Fi. The newest firmware, 02c3b89, passed on the breadboard handset |
| Sender | Volts and amps checked against a multimeter and an ammeter: 16.2 to 16.4 A against 16.2 A |
| In water | One test, with LoRa on Normal range: drops, but some signal |
| Still to do | Long range in water, range against a real swim, heading after an attitude zero, the web page's new messages after a firmware load, sender updates over Wi-Fi, the 7S sender, hull mount strength |

## Backlog

| | |
|---|---|
| Low frequency radio | To replace LoRa, see [above](#lora-is-a-workaround-for-testing) |
| Range calibration | Measures each diver's own figures, see [above](#range-figures) |
| Brighter, larger screen | A 2.4" LCD of about 1000 to 1200 cd/m² is the largest that fits the housing |
| DPV gear on the handset | Read from the Nano, listening only. On the branch `claude/project-thread-jyjhku` |
| One board in the DPV | The sender's ESP32 takes over from the Nano |

## Remake the pictures

    pip install ziglang pillow
    python tools/info-page/make.py

This redraws the screens and the simulated dive from the current firmware. The architecture diagram is edited by hand,
and the photos and `handset-moving.gif` are of the prototype.
