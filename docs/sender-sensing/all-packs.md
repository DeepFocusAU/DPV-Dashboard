# Sender powered by the pack it measures

One circuit for every DPV on the default list from 24 V nominal up, with a clamp-on current sensor and no 18650. The same
circuit works as a bench volt and amp meter. Build: `all_packs`. The firmware passes its PC tests. The circuit has not been
built or tested on hardware.

![Circuit](all-packs.svg)

## Range

| Pack | Low, under load | Full | On GPIO 39 |
|---|---|---|---|
| 24 V lead acid (12 cells) | 18 V | 29.4 V charging | 0.47 to 0.77 V |
| NiMH, 20 to 34 cells | 20 V | 48 V rested | 0.53 to 1.26 V |
| Lithium 6S to 12S | 18 V | 50.4 V | 0.47 to 1.32 V |
| Lithium 14S | 42 V | 58.8 V | 1.10 to 1.55 V |
| Lithium 16S (Logic Genesis 600 and 1240) | 48 V | 67.2 V | 1.26 to 1.77 V |

- The converter takes 9 to 90 V. After the 10 Ω resistor that is about 10.5 V at the pack, by calculation.
- The firmware shows a fault above 90 V, and NO VOLTAGE DETECTED under 10 V.
- The two 12 V DPVs on the list (SeaDoo GTI, Torpedo 2000) are outside the design: they can drop to 9 V under load.

## Parts

| Part | Value | Why |
|---|---|---|
| Converter | Mornsun K78U05-500R3G, 9 to 90 V in, 5 V 0.5 A out | Recom R-78HB5.0-0.5 also fits, but its limit is 72 V |
| Fuse | 1 A slow, rated 100 V DC or more, at the pack end | Protects the thin wire |
| Resistor | 10 Ω 3 W flameproof | Limits the surge when the pack is plugged in. The converter's maker does not allow live plugging without it |
| Capacitor | 47 µF 100 V electrolytic, at the converter input | Absorbs spikes. The maker requires it above 80 V |
| Capacitor | 22 µF 25 V ceramic, at the converter output | From its datasheet |
| Diode | 1N5819 | Stops USB feeding back into the converter |
| Volts | 100 kΩ and 2.7 kΩ, 1% metal film, and 100 nF | Joined before the 10 Ω, so its drop is not measured |
| Current | YHDC HSTS016L, 50 A, **3.3 V supply, 1.65 V ± 0.625 V** | The common 5 V version (2.5 V) is the wrong one |
| At GPIO 36 | 1 kΩ in series and 100 nF to GND | Filter |

Connect the thin positive wire on the DPV side of the pack plug, so that unplugging the pack turns the sender off. It
transmits all the time, at an estimated 0.5 to 1 W.

Take the 18650 out of the board. Unplug the pack before connecting USB: pack negative and USB ground are joined.

## Calibration

`zero` with the motor off, `volts` with a multimeter's reading, then run the motor. Type `flip` if amps are negative. The ring
may read 1 to 2 A out before `zero`, and less than 1 A counts as none.

## As a data logger

- **0 to 100 V:** the 2.7 kΩ divider puts 2.63 V on the input at 100 V, which is safe. The ESP32's own converter can't measure
  under about 6 V. An ADS1115 can, from 0 V, but the unit then needs its own supply, as it can't run itself under about 10.5 V or
  over 90 V.
- **Memory on the board:** 128 KB is set aside, about 4 hours at one reading a second of 8 bytes. Not written yet.
- **SD card:** this LoRa32 board has no slot. A 3.3 V microSD breakout can go on GPIO 17 (CLK), 23 (MOSI), 22 (MISO) and 13 (CS), which
  this firmware does not use. Not wired or written yet. Check the 3.3 V supply holds up while it writes.
- Above 60 V DC is a shock hazard. The unit is not isolated from what it measures.
