# DPV pack sensor

A board that sits in the lead between a DPV's pack and its motor. It measures volts and amps, makes 5 V from the pack, and
carries a Waveshare ESP32-S3-LCD-1.47B display board soldered on by its own pins, with a Ra-02 LoRa radio (433 MHz) on the back. Amps come from
the shunt on the board when the motor is wired through it, or from a clamp sensor (HSTS016L) that plugs in when it is not. Two buttons sit beside the
screen. The board is 49.9 x 44 mm over its four screw holes, 2 layers, 2 oz copper, 1.6 mm.

**Not built or tested. Every figure below is calculated or from a datasheet. There is no firmware for it yet.**
**Do not order yet** (Damien, 2027-01-01). Earlier versions: no buttons, commit 5dba41c. No screw tabs, clamp switch or current alert, commit d5e562e. No clamp input, commit 486e2bd. 65 x 46 mm with sockets, commit a0a3370. With XT60s on the
board: bd23cad for this display, 4139814 for the ESP32-C6-LCD-1.3.

![Top](review/top.png)
![Back](review/bottom.png)
![Assembled, from the 3D model of the display board](review/stack.png)

## Two uses

One board, two firmwares (Damien, 2027-01-02). Neither is written yet.

| | DPV Dashboard sender | Standalone data logger |
|---|---|---|
| Ra-02 LoRa radio | Fitted | Left off |
| Current | Shunt, or clamp | Shunt, or clamp |
| Output | To the handset | A new file on the SD card for each session, like an Eagle Tree eLogger V4 |
| Power | 24 V and up DPV packs | 7 to 100 V DC source, or USB |

**Leaving the Ra-02 off** affects nothing else: no other part uses its pins, and it is not in the order files anyway. Its pads can take extra sensors, such as
temperature or RPM: GPIO 7, 8, 9, 10, 11 and 44, with 3.3 V and GND. They are 3.3 V only, and have no protection or filtering.

What limits the logger with this hardware:

- **Sources below about 7 V** can't power it. It can still measure them while it runs from USB.
- **No clock battery.** The ESP32-S3 loses the time when power goes. Sessions can be numbered, but a date needs setting over Wi-Fi, Bluetooth or USB after each power-up.
- **Sudden power loss.** Nothing keeps it alive when the source is unplugged, so firmware has to save to the card every second or so, and the last moments are lost.
- **USB ground is the source's negative.** Reading the card over USB while the source is connected needs a USB isolator. Otherwise unplug the source first.
- **The card can't be taken out** once the display is soldered on. Files come off over USB or Wi-Fi.
- **The shunt is in the negative lead.** Use the clamp when the source and load share another ground, such as a vehicle chassis.
- **Current above 50 A** is for short bursts on the shunt. The 100 A clamp reads up to 150 A.

## Connections

| Ref | What | Pins |
|---|---|---|
| J1 | Pack wires, solder pads on the back | PACK +, PACK - |
| J2 | Motor wires, solder pads on the back | MOTOR +, MOTOR - |
| J3, J4 | Display board, rows 17.78 mm apart, USB-C towards the top edge | VBUS G 3V3 0 2 3 4 5 6, and TX RX BAT G 11 10 9 8 7 |
| U3 | Ra-02 LoRa radio, 16 castellated pads, 2.0 mm apart | See below |
| J5 | Clamp sensor, JST PH 4-pin (2.0 mm), on the back | R 3.3 V, B GND, Y output, W reference |
| J7 | Second off switch or reed switch (holes, optional) | Linked = off |

| Signal | GPIO |
|---|---|
| Meter SDA, SCL | 2, 4 |
| Clamp ADC (ADS1115, address 0x48) | Same two pins: 2, 4 |
| LoRa NSS, MOSI, MISO, SCK | 11, 10, 9, 8 |
| LoRa DIO0, RESET | 7, 44 (RX) |
| Buttons NEXT (SW2), SELECT (SW3), low = pressed | 3, 6 |
| Clamp supply switch | 43 (TX), low = on |
| Current alert from the INA226 | 5, low = alert |
| Free | 0 (the BOOT button) |

GPIO 1 reads the supply at the BAT pin through 200k/100k. The display board's motion sensor has its own I2C bus
(48, 47), and its interrupt pins are wired to GPIO 13 (INT1) and 12 (INT2). GPIO 3 is also read at start-up, but only to choose the debug port, and only if a
fuse in the chip has been burned for it, so holding NEXT at power-up does nothing.

Firmware must print over USB, not over the serial port on pins 43 and 44. The chip's own start-up text goes out on pin 43 as well, which switches a
plugged-in clamp on and off for a moment. That is harmless.

## How it works

- **Amps:** a 0.5 mΩ 6 W shunt in the negative lead, read by an INA226 at I2C address 0x40. Range 163 A, one step 5 mA. Motor
  current reads as a negative shunt voltage.
- **Volts:** 1 M over 330 k into the INA226's bus input, whose own 830 k counts as well. Multiply by about 5.24, then calibrate
  against a multimeter. One step is about 6.5 mV. 100 V puts 19 V on the chip, whose limit is 36 V.
- **5 V:** SCT2A10A, 4.5 to 100 V in, 0.6 A out, behind a 1 A 125 V fuse and 10 Ω. Set to 4.8 V, about 4.4 V after the diode.
  It starts at about 7 V. It feeds the display board's BAT pin, as a battery would. The VBUS pin is not connected.
- **Power switch:** SW1 pulls the converter's enable pin down. It turns off this board and the display, not the motor.

- **Clamp supply switch:** Q1 (AO3401A) feeds pin R of the clamp socket. It is off at start-up and in sleep until GPIO 43 goes low. It loses about 1 mV at the
  clamp's 12 mA (calculated). Firmware should wait for the clamp to settle after turning it on: YHDC gives no time for that, so measure it.
- **Buttons:** XUNPU TS-1002S, 6 x 6 mm and 10 mm tall, so their tops are level with the screen. Each connects its pin to ground. Turn on the ESP32-S3's own
  pull-ups, in sleep too. Fitted by JLC.
- **Current alert:** the INA226's alert pin pulls GPIO 5 low when the shunt current passes a limit set by firmware. It works only with the motor wired through this board.

## Sleep between dives (planned, no firmware yet)

GPIO 3, 5, 6, 12 and 13 can all wake the ESP32-S3 from deep sleep.

- **Sleep** after about 10 minutes without motor current or movement. Screen, radio, clamp and ESP32-S3 go off.
- **Wake on movement:** the motion sensor's interrupt, nearly at once.
- **Wake on motor current:** the alert, nearly at once, if the motor is wired through the board. With a clamp, a timer wakes the chip about every 5 s,
  turns the clamp on, takes one reading (over about 1 A counts as running) and turns it off again.
- **Wake on a button:** NEXT or SELECT, nearly at once.
- **After waking** with no motor current for 2 minutes and no more movement, sleep again. It can't tell water from a car boot, so transport will wake it.
- The handset shows no signal while the board sleeps.

## 50 A wiring

| Wire | Heat at 50 A, per metre of wire | Use |
|---|---|---|
| 8 AWG silicone | 5.2 W | 50 A continuous |
| 10 AWG silicone | 8.2 W | Short leads, bursts of 50 A |

| Connector on the leads | Continuous | Burst |
|---|---|---|
| XT60, 12 AWG | 30 A | 60 A |
| XT90, 10 AWG | 45 A | 90 A |
| XT120, 8 AWG | 60 A | 120 A |

Connector ratings are from [Holybro's table](https://docs.holybro.com/power-module-and-pdb/power-module/connector-and-wire-rating). Amass's own
XT60 sheets agree with 30 A.

- Pads are 10 x 6 mm (pack -), 8.8 x 6 mm (motor -) and 10 x 6.3 mm (+) on the back, tied to both copper layers. Lay the stripped wire flat on the pad. Use an iron of 80 W or
  more with a wide tip, and tin pad and wire first.
- Tie each wire down through the slots before soldering. The + wire ties round the top edge.
- The board gives off about 1.7 W at 50 A: copper 0.5 W, shunt 1.25 W. At 30 A it is about 0.6 W. The board is small, so 50 A for long
  could warm it by roughly 40 °C in still air. That is a hand calculation, not a measurement, and a sealed housing is worse. The shunt is under the display.

## Two ways to measure amps

| | Motor wired through the board | Motor not wired through it |
|---|---|---|
| Measured by | The 0.5 mΩ shunt (INA226, 0x40) | HSTS016L clamp on J5 (ADS1115, 0x48) |
| PACK pads | 8 or 10 AWG | Thin wires, with a 1 A fuse at the pack end of the + wire |
| MOTOR pads | 8 or 10 AWG | Empty |
| Volts, power and radio | The same | The same |

**Clamp: YHDC HSTS016L with a 3.3 V supply and 1.65 V output.** The more common 5 V, 2.5 V version will not work. The 50 A and 100 A versions have the
same wires and output, so the rating is a firmware setting.

| | 50 A | 100 A |
|---|---|---|
| Measures up to | 75 A | 150 A |
| Output per amp | 12.5 mV | 6.25 mV |
| Zero offset, before zeroing (15 mV) | Up to 1.2 A | Up to 2.4 A |

- Close the clamp round one pack lead only, positive or negative. Put both through it and it reads zero.
- Output is on ADS1115 input A0 and reference on A1, so each can be read against ground or as a difference. Factory calibration is against ground.
- With nothing plugged in, 100 kΩ resistors hold both inputs at 0 V. A reference well below 1.65 V means no clamp. Nothing is harmed.
- The clamp takes up to 12 mA from the display board's 3.3 V.
- **Plug:** JST PHR-4 housing with SPH-002T contacts (24 to 30 AWG; the clamp's 0.2 mm² cores are about 24 AWG). In order: red, black, yellow, white,
  as marked on the board. The order of ready-made leads varies: check it, because swapping red and black can destroy the clamp. Cut the silver shield back and insulate it.
- **Tie:** the cable's jacket lies between the two slots at the board's edge, for one 2.5 mm tie. The slots have 4.7 mm between them; the cable's
  diameter is not in its datasheet, so measure it. The tie passes under the display, so fit it before the display or thread it through the gap.

## Limits

- **The shunt is in the negative lead**, so when the motor is wired through it, this board must be the only negative connection between pack and motor.
- **Voltage:** the converter's absolute maximum is 105 V.
- Coat or seal the board: the pads on the back are at pack voltage.

## LoRa radio

- The same Ra-02 (SX1278) as the handset. It can use the same driver and settings as the current sender. Nothing has been written for it here.
- **Never power the board without the antenna fitted.** The antenna socket is the small IPEX one at the module's corner next to pin 1, on the back at the board's
  left edge. The converter is on the other side of the same area, about 10 mm from that socket, with ground copper between them except for a few tracks.
  The effect of its noise on range has not been measured: compare range with the converter running and with USB power. Keep the antenna itself outside an alloy hull, away from the 50 A wires.
- **Which module to buy** (Ra-02 from AliExpress, soldered by hand). Check the seller's photos and drawing against this:

  | | Must be |
  |---|---|
  | Name on the metal can | Ra-02, 410 to 525 MHz. The chip is an SX1278 |
  | Outline | 17 x 16 mm, 3.2 mm high |
  | Pads | 16 half holes: 8 along each 17 mm side, 2.0 mm apart |
  | Antenna | IPEX socket on the module, in the corner next to pin 1 |
  | Pins 1 to 8, from the antenna corner | GND, GND, 3.3V, RESET, DIO0, DIO1, DIO2, DIO3 |
  | Pins 9 to 16, back up the other side | GND, DIO4, DIO5, SCK, MISO, MOSI, NSS, GND |

  **Do not fit a Ra-01.** It is the same size, but its pin 1 is the antenna and this board connects pin 1 to ground. Ra-01S, Ra-01SC and Ra-01H use
  other chips or bands. The blue "LoRa-02" board with 2.54 mm pins has a Ra-02 on it, but does not fit as it is.
- Hand soldering: the pads reach 1.7 mm past the module. Solder one corner, check that it sits square, then do the rest. Keep solder out of the
  small antenna hole under pin 2.
- 3.3 V supply: radio 0.105 A at full power, ESP32-S3 on Wi-Fi about 0.35 A, screen about 0.04 A. That is about 0.5 A of the 0.8 A that the
  display board's regulator allows (ME6217), and of the converter's 0.6 A.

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
| Deep sleep, backlight off. Keeping the INA226 on for the alert is about 1 mW of it | Estimated 10 to 20 mW. The display board's RGB LED chip and SD card have no published figure here, so measure it |

A clamp adds up to 12 mA at 3.3 V (about 40 mW) while GPIO 43 holds it on, and nothing worth counting when it is off.

The display board's regulator takes 0.1 mA by itself (ME6217 datasheet). Firmware must put its motion sensor and backlight to sleep too.

## Putting it together

| Height | mm |
|---|---|
| Display board, screen to the back of its PCB | 5.1 |
| Gap | 5.0 |
| This board | 1.6 |
| Ra-02 on the back | 3.2 |
| Clamp socket on the back | About 4.8 |
| 8 AWG wires on the back | About 6.4 |
| **Screen to the back of the wires** | **About 18.1** |

The gap is set by what is on the back of the display board: the USB socket is 3.2 mm high, the card slot 2.9 mm and the four metal posts 2.5 mm.
Put a 2.5 mm plastic or foam spacer, 4 mm across, under each metal post. That leaves room for a USB-C plug up to 6.5 mm thick, the most the USB standard allows, which reaches over
this board's top edge. In the 3D model the closest part is the shunt, 1.05 mm under the card slot, and a fitted card clears every part. No copper at pack voltage is on top under the USB socket.

1. Solder the clamp socket (J5, LCSC C157926) to the back if you want it, and trim its pins to about 1 mm on top. Solder the Ra-02 to the back and plug its antenna in. It can still be reached and replaced later.
2. Power the board from a current-limited 24 V supply and check for about 4.4 V between the BAT and GND holes.
3. Format the SD card, test it in the display board and leave it in. It can't be taken out once the display is soldered on.
4. Push the 9-pin strips into the display board from the back, with the pins no more than 1.5 mm through: the LCD is 2.8 mm above. Solder on the
   back, then pull the plastic strips off. Strips that came soldered with their pins pointing away from the screen also fit: the plastic is 2.5 mm high.
5. Put the four spacers on, set the display on this board with USB-C at the edge marked for it, and solder the pins on the back. Trim them.
6. Test everything, then tie down and solder the 50 A wires. On the back, pack voltage copper is over 9 mm from the nearest display pin.

### Screwing it into a case

Four 2.2 mm holes for M2 screws: two on tabs at the left, two in the button strip at the right. Positions seen from the top (display side), USB-C up. Zero is the
bottom left corner of the main part of the board, 4.9 mm in from the edge of the tabs:

| Hole | x mm | y mm |
|---|---|---|
| Top left, top right | -2.7, 42.8 | 34.7 |
| Bottom left, bottom right | -2.7, 42.8 | 2.3 |

- The holes are 45.5 mm apart across and 32.4 mm apart up the board. They are unplated, with no copper round them.
- Use screw heads and case posts up to 4.4 mm across. The nearest pack voltage copper is 1.1 mm from a 4 mm head, under solder mask. Coat the board or use nylon screws.
- The top tabs sit between the + and - wires on the back, with about 4.7 mm between 8 AWG wires. That is why the holes are M2: M2.5 heads and posts need wider tabs, about 1 mm more in width, and would touch those wires.
- The buttons are centred at x 41.6, y 19.2 (NEXT) and 9.5 (SELECT), with 3.5 mm round tops 10 mm above the board. They press 0.2 mm. A case needs a hole or a thin plunger over each, and must not rest on them.
- Posts behind the board must be taller than the wires, at least 6.5 mm. All four screws can be reached from the display side with the display fitted.
- Leave openings for: the wires at both sides, USB-C at the top, the switch at the bottom (it slides sideways and sticks out 1 mm), and the clamp cable at the bottom. The antenna lead leaves from the left side of the back.
- `review/board.step` is the bare board. The assembly with the display, wires and simple blocks for the parts is in the project files.

What stops it getting smaller: the radio (17 mm) has to sit beside the display's pins, and the 50 A pads need the top 17 mm.

## Building the files

`tools/design.py` holds every part, net and position. `tools/build.sh` draws the schematic, builds and routes the board;
`tools/fab.sh` writes the JLC files. The router's last argument is a seed: try others until
the board check shows 0 unconnected. Both need KiCad 9. Routing also needs numpy, scipy and numba.

Checks at this version: schematic rules 0 messages; board rules 0 electrical errors, 0 unconnected, 0 schematic mismatches, 0.6 mm
held around every 100 V net except inside the converter's own package. What is left in `review/drc.txt` is courtyards of parts placed close
together, four silkscreen notes, three header footprints with their outline removed, and one track stub inside a pad. Footprints were compared with LCSC's for every part type.

## Ordering

2 layers, 1.6 mm, **2 oz copper**, parts on the top side. Economic assembly. The Ra-02 (U3) is not in the order files
and its pads get no solder paste. The display pins (J3, J4) and the clamp socket (J5) are not in them either. Before ordering: check in JLC's preview that pin 1 of U1 and U2 and the ON side of SW1 match the
silkscreen.
