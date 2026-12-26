# Third-party code and data

The [MIT licence](LICENSE) covers this project's own work. The parts below belong to others and keep their own licences.

## In this repository

| Part | Where | By | Licence |
|---|---|---|---|
| MS5837 depth sensor library, modified | `lib/DepthLib/` | Blue Robotics Inc. | MIT, in `MS5837.h` |
| Open Sans, as bitmaps | `lib/DpvUi/Fonts.cpp` | Steve Matteson, the Open Sans Project Authors | See below |
| tcMenu display code and generated menu files, from the old firmware and not used now | `src - Copy/` | [The Coders Corner](https://www.thecoderscorner.com) (Nutricherry LTD) | [Apache 2.0](licenses/Apache-2.0.txt) |

Open Sans was released under [Apache 2.0](licenses/Apache-2.0.txt), and later versions under the
[SIL Open Font License 1.1](licenses/OpenSans-OFL-1.1.txt). Which version the bitmaps were made from was not recorded, so both are here.

## Downloaded when building

PlatformIO fetches these. They are not in this repository, but firmware files contain them, so anyone sharing a firmware file
needs to follow their licences too.

| Library | Licence |
|---|---|
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Apache 2.0 |
| [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) | BSD |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | MIT |
| [Adafruit ILI9341](https://github.com/adafruit/Adafruit_ILI9341) | MIT |
| [Adafruit ST7735 and ST7789](https://github.com/adafruit/Adafruit-ST7735-Library) | MIT |
| [RadioLib](https://github.com/jgromes/RadioLib) | MIT |
| [U8g2](https://github.com/olikraus/u8g2) | BSD 2-clause, its fonts vary |
| [Arduino core for the ESP32](https://github.com/espressif/arduino-esp32) | LGPL 2.1 |

## DPV figures

The figures in `docs/DPV-Defaults-Master.xlsx` and the list built from it are not this project's own measurements:

- **Tahoe Benchmark**, 2011 report with the 2009 and 2011 tests: 22 of the 36 DPVs, some partly estimated. 6 more are estimated from it,
  scaled with the Submerge (Silent Submersion) specification sheet.
- **Dive Xtras**: published figures and performance charts for 8 DPVs, the BlackTips and the Cuda PTB, with some estimates.

The spreadsheet gives the source of each. Thanks to the benchmark's divers and authors. Product names belong to their
owners, and none of them endorse this project.
