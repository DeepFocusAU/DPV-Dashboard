# DPV pack sensor

A board that sits in the lead between a DPV's pack and its motor. It measures volts and amps, makes 5 V from the pack, and
carries a Waveshare ESP32-S3-LCD-1.47B display board on two 9-pin sockets. 54 x 46 mm, 2 layers, 2 oz copper, 1.6 mm.

**Not built or tested. Every figure below is calculated or from a datasheet. There is no firmware for it yet.**
The ESP32-C6-LCD-1.3 version is in commit 4139814.

![Top](review/top.png)
![Back](review/bottom.png)

## Connections

| Ref | What | Pins |
|---|---|---|
| J1 | Pack, XT60PW-M (left) | + and -. The 3.2 mm holes also take 10 or 12 AWG wire |
| J2 | Motor, XT60PW-F (right) | + and - |
| J3, J4 | Display board, rows 17.78 mm apart, USB-C towards the top edge | VBUS G 3V3 0 2 3 4 5 6, and TX RX BAT G 11 10 9 8 7 |
| J5 | Any other ESP32 (holes) | 5V, 3V3, GND, SDA, SCL |
| J6 | 125 kHz radio module, JST B5B-PH-K-S on the back, soldered by hand | 1 5V, 2 GND, 3 TX_A, 4 TX_B, 5 TX_EN |
| J7 | Second off switch or reed switch (holes) | Linked = off |

GPIO: SDA 2, SCL 4, TX_A 11, TX_B 10, TX_EN 9. The display board's own motion sensor is on a separate I2C bus (48, 47). GPIO 1
reads the supply at the BAT pin through 200k/100k. Free: 3, 5, 6, 7, 8, 43 (TX) and 44 (RX), with 0 as the BOOT button. That is enough to add
a LoRa module as well: SCK 5, MOSI 6, MISO 7, NSS 8, DIO0 44, RESET 43, with the log over USB. Nothing for LoRa is on this board.

## How it works

- **Amps:** a 0.5 mΩ 6 W shunt in the negative lead, read by an INA226 at I2C address 0x40. Range 163 A, one step 5 mA. Motor
  current reads as a negative shunt voltage.
- **Volts:** 1 M over 330 k into the INA226's bus input, whose own 830 k counts as well. Multiply by about 5.24, then calibrate
  against a multimeter. One step is about 6.5 mV. 100 V puts 19 V on the chip, whose limit is 36 V.
- **5 V:** SCT2A10A, 4.5 to 100 V in, 0.6 A out, behind a 1 A 125 V fuse and 10 Ω. Set to 4.8 V, about 4.4 V after the diode.
  It starts at about 7 V. It feeds the display board's BAT pin, as a battery would. The VBUS pin is not connected.
- **Power switch:** SW1 pulls the converter's enable pin down. It turns off this board and the display, not the motor.

## Limits

- **The shunt is in the negative lead**, so this board must be the only negative connection between pack and motor.
- **Current:** the copper and shunt give off about 1.4 W at 30 A and 4 W at 50 A. Amass rates these XT60 connectors at 30 A
  (XT60PW-F) and 35 A (XT60PW-M), 60 A for short times. For long runs above 30 A, solder 10 AWG leads into the holes and a copper
  wire along the bare strips on the back.
- **Voltage:** the converter's absolute maximum is 105 V. The newest XT60PW-M sheet says 80 V DC.
- Coat or seal the board: parts of it, and the strips on the back, are at pack voltage.

## USB with the pack connected

From Waveshare's schematic: USB reaches the display board's 3.3 V regulator through a diode, and the BAT pin reaches it through a
transistor that turns off while USB has power. So:

- The pack can't feed a USB port, whether the port is live, switched off or unplugged, apart from a little diode leakage. A live port runs the display board by itself.
- USB can't feed the converter: D1 blocks it. With the pack off, the display board's charger (ETA6098) puts about 4.2 V on the BAT pin, so
  USB also runs the radio. With the pack on, BAT is already above 4.2 V, so the charger has nothing to charge.
- The ETA6098 datasheet was not found. Its sister part, ETA6096, allows 6 V on the battery pins and draws 20 µA from them.
- D2 and the fuse limit the supply if the converter fails, to about 9 V. That can still destroy the display board.
- **Not covered: ground.** A USB cable joins the PC's ground to pack negative. Use a USB isolator, or unplug the pack and the motor.
- Never connect a lithium cell to this display board while it is on this board.

The USB-C socket goes to the ESP32-S3's own USB pins (19 and 20), so firmware can show the SD card as a USB drive.

## Power drawn from a 50 V pack

| State | Power |
|---|---|
| Switch off | About 3 mW (64 µA), nearly all in the two dividers |
| Deep sleep, INA226 in power-down, backlight off | Estimated 10 to 20 mW. The display board's RGB LED chip and SD card have no published figure here, so measure it |

The display board's regulator takes 0.1 mA by itself (ME6217 datasheet). Firmware must put its motion sensor and backlight to sleep too.

## Fitting the display board

Solder its pins on the component side, so the screen faces up. With 8.5 mm sockets the boards sit about 11 mm apart. Its four M2 nuts line up with
the 2.4 mm holes: 16.32 mm apart at the USB end, 13.28 mm at the other end, 32 mm between the ends.

## Building the files

`tools/design.py` holds every part, net and position. `tools/build.sh` draws the schematic, builds and routes the board;
`tools/fab.sh` writes the JLC files. Both need KiCad 9. Routing also needs numpy, scipy and numba.

Checks at this version: schematic rules 0 messages; board rules 0 electrical errors, 0 unconnected, 0 schematic mismatches, 0.6 mm
held around every 100 V net except inside the converter's own package. What is left in `review/drc.txt` is silkscreen, courtyards of
parts placed close together, and two track stubs inside pads. Footprints were compared with LCSC's for all 27 part types.

Before ordering: check in JLC's preview that pin 1 of U1 and U2, the XT60 directions and the ON side of SW1 match the silkscreen.
