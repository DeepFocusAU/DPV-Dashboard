# Smaller handset board

A LOLIN32 Lite type board (49 x 25.5 mm) with an MSP2008 2.0" screen, in place of the D32 Pro (65 x 25.4 mm).
The pages, settings and sleep are the same. **This has been compiled, but not run on hardware.**

| Firmware | Radio |
|---|---|
| `lite_20` | Bluetooth |
| `lite_20_lora` | LoRa 433 MHz |

## Wiring

![Wiring diagram](lolin32-lite.svg)

The board has one 3V pin and one G pin, so all the 3V wires join there, and all the grounds.

| Part | Board pins |
|---|---|
| MSP2008 screen | SCL 18, SDA 23, CS 14, DC 27, RES 33, BLK 32, VCC 3V, GND |
| Depth and motion sensors | SDA 16, SCL 17, 3V, GND |
| NEXT button | 2 to 3V |
| SELECT button | 25 to 3V |
| Battery reading | 35, through the divider below |
| Ra-02 LoRa module, if used | SCK 18, MOSI 23, MISO 19, NSS 26, 3.3V to 3V, GND |

Compared with the D32 Pro only the sensors move, from 21 and 22. This board has no pin 21, and its LED is on 22.
The screen's SCL and SDA are SPI, and don't go to the sensors' SCL and SDA. It has no regulator: use 3V, never 5 V.
Connect RES and BLK too.

## Battery

- The D32 Pro has its own battery divider and this board doesn't. Fit 1 MΩ from battery + to pin 35, and 1 MΩ and
  100 nF from pin 35 to GND. It draws about 2 µA. Never connect the battery to pin 35 directly.
- Without the divider the handset's battery percentage means nothing.
- Check + and - with a meter before plugging in a cell, as the plug's polarity varies between suppliers.
- Use a cell with its own protection, as no over-discharge cut-off is listed for the board.

## Check on the first board

1. Pages show the right way up and in the right colours, and brightness changes in Settings.
2. Both sensors answer, and each button works.
3. The battery percentage agrees with a meter across the cell.
4. The current at the battery plug in deep sleep. Published tests of this type of board range from 0.1 mA to
   nearly 5 mA, and the high figure would empty a 3000 mAh cell in under a month.
5. It wakes with both buttons together, and not with one.
