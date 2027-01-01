# DPV pack sensor

A board that sits in the lead between a DPV's pack and its motor. It measures volts and amps, makes 5 V from the pack, and
carries a Waveshare ESP32-C6-LCD-1.3 display board on two 6-pin sockets. 54 x 45 mm, 2 layers, 2 oz copper, 1.6 mm.

**Not built or tested. Every figure below is calculated or from a datasheet. There is no firmware for it yet.** Hold the order
files in `jlc/` until the display board choice is final.

![Top](review/top.png)
![Back](review/bottom.png)

## Connections

| Ref | What | Pins |
|---|---|---|
| J1 | Pack, XT60PW-M (left) | + and -. The 3.2 mm holes also take 10 or 12 AWG wire |
| J2 | Motor, XT60PW-F (right) | + and - |
| J3, J4 | Display board, rows 22.86 mm apart, USB-C towards the top edge | 5V G 3V3 1 2 3, and 12 13 16 17 20 23 |
| J5 | Any other ESP32 (holes) | 5V, 3V3, GND, SDA, SCL |
| J6 | 125 kHz radio module, JST B5B-PH-K-S on the back, soldered by hand | 1 5V, 2 GND, 3 TX_A, 4 TX_B, 5 TX_EN |
| J7 | Second off switch or reed switch (holes) | Linked = off |

GPIO: SDA 1, SCL 2, TX_A 16, TX_B 17, TX_EN 20. GPIO 3 and 23 are free. 12 and 13 are USB and stay unused.

## How it works

- **Amps:** a 0.5 mΩ 6 W shunt in the negative lead, read by an INA226 at I2C address 0x40. Range 163 A, one step 5 mA. Motor
  current reads as a negative shunt voltage.
- **Volts:** 1 M over 330 k into the INA226's bus input, whose own 830 k counts as well. Multiply by about 5.24, then calibrate
  against a multimeter. One step is about 6.5 mV. 100 V puts 19 V on the chip, whose limit is 36 V.
- **5 V:** SCT2A10A, 4.5 to 100 V in, 0.6 A out, behind a 1 A 125 V fuse and 10 Ω. Set to 4.8 V, about 4.4 V after the diode.
  It starts at about 7 V.
- **Power switch:** SW1 pulls the converter's enable pin down. It turns off this board and the display, not the motor.

## Limits

- **The shunt is in the negative lead**, so this board must be the only negative connection between pack and motor.
- **Current:** the copper and shunt give off about 1.4 W at 30 A and 4 W at 50 A. Amass rates these XT60 connectors at 30 A
  (XT60PW-F) and 35 A (XT60PW-M), 60 A for short times. For long runs above 30 A, solder 10 AWG leads into the holes and a copper
  wire along the bare strips on the back.
- **Voltage:** the converter's absolute maximum is 105 V. The newest XT60PW-M sheet says 80 V DC.
- Coat or seal the board: parts of it, and the strips on the back, are at pack voltage.

## USB with the pack connected

- A diode stops USB feeding the converter. The 5 V is set below USB's, so a live USB port takes over and the pack feeds nothing
  into it. A clamp (D2) and the fuse limit the 5 V rail if the converter fails.
- Not covered: a USB port that is switched off. The display board joins its USB socket straight to its 5V pin, so the pack would
  feed about 4.4 V into it. Switch SW1 off first.
- Not covered: ground. A USB cable joins the PC's ground to pack negative. Use a USB isolator, or unplug the pack and the motor.

## Power drawn from a 50 V pack

| State | Power |
|---|---|
| Switch off | About 3 mW (64 µA), nearly all in the two dividers |
| Deep sleep, INA226 in power-down, backlight off | Estimated 10 to 20 mW. The display board's RGB LED chip and SD card have no published figure here, so measure it |

The display board's regulator takes 0.1 mA by itself (ME6217 datasheet).

## Building the files

`tools/design.py` holds every part, net and position. `tools/build.sh` draws the schematic, builds and routes the board;
`tools/fab.sh` writes the JLC files. Both need KiCad 9. Routing also needs numpy, scipy and numba.

Checks at this version: schematic rules 0 messages; board rules 0 electrical errors, 0 unconnected, 0 schematic mismatches, 0.6 mm
held around every 100 V net except inside the converter's own package. What is left in `review/drc.txt` is silkscreen, courtyards of
parts placed close together, and two track stubs inside pads. Footprints were compared with LCSC's for all 27 part types.

Before ordering: check in JLC's preview that pin 1 of U1 and U2, the XT60 directions and the ON side of SW1 match the silkscreen.
