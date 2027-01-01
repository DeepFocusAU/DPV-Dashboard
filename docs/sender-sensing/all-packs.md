# Volt and amp sensor module, powered by the pack it measures

A separate module that plugs into any ESP32 board on four wires: 5 V, GND, SDA and SCL. It covers every DPV on the default
list from 24 V nominal up, with a clamp-on current sensor and no 18650. It can also be a data logger. The sender build is
`all_packs`. The firmware passes its PC tests. The module has not been built or tested.

A custom board with the current sensor on it, for the ESP32-S3-LCD-1.47B, is in [hardware/pack-sensor](../../hardware/pack-sensor/README.md).

![Circuit](all-packs.svg)

## Range

| Pack | Low, under load | Full | On ADS1115 A1 |
|---|---|---|---|
| 24 V lead acid (12 cells) | 18 V | 29.4 V charging | 0.47 to 0.77 V |
| NiMH, 20 to 34 cells | 20 V | 48 V rested | 0.53 to 1.26 V |
| Lithium 6S to 12S | 18 V | 50.4 V | 0.47 to 1.32 V |
| Lithium 14S | 42 V | 58.8 V | 1.10 to 1.55 V |
| Lithium 16S (Logic Genesis 600 and 1240) | 48 V | 67.2 V | 1.26 to 1.77 V |

- **Measures** 0 to 100 V: 100 V puts 2.63 V on the ADS1115. One step is about 5 mV of pack volts.
- **Runs itself** from about 10.5 V, by calculation (9 V converter and the drop in the 10 Ω resistor), to 90 V.
- This firmware shows a fault above 92 V, and NO VOLTAGE DETECTED under 10 V.
- The two 12 V DPVs on the list (SeaDoo GTI, Torpedo 2000) are outside the design: they can drop to 9 V under load.

## Converter to 5 V

| Part | Input | Output | For |
|---|---|---|---|
| Mornsun K78U05-500R3G, ready made, 3 pins | 9 to 90 V | 0.5 A | First build on stripboard |
| Recom R-78HB5.0-0.5, ready made, same pins | 9 to 72 V | 0.5 A | Only 5 V to spare on a full 16S pack |
| XLSEMI XL7015E1, chip | 5 to 80 V | 0.8 A | Cheapest |
| SCT SCT2A10A, chip | 4.5 to 100 V | 0.6 A | Custom board |
| TI LM5164, chip | 6 to 100 V | 1 A | Custom board |
| TI LM5169, chip | 6 to 120 V | 0.65 A | If 100 V must be measured and run from |

Chips need a coil, diode or feedback parts around them. Keep a 100 V chip to 90 V packs, to leave room for spikes.

## Other parts

| Part | Value | Why |
|---|---|---|
| Fuse | 1 A slow, rated 100 V DC or more, at the pack end | Protects the thin wire |
| Resistor | 10 Ω 3 W flameproof | Limits the surge when the pack is plugged in. The K78U05 must not be plugged in live without it |
| Capacitor | 47 µF 100 V electrolytic, at the converter input | Absorbs spikes. Required by Mornsun above 80 V |
| Capacitor | 22 µF 25 V ceramic, at the converter output | From the K78U05 datasheet |
| Diode | 1N5819 | Stops USB feeding back into the converter |
| 3.3 V regulator | Any small one for 5 V in, 100 mA | Runs the ADS1115 and ring, so I2C is at 3.3 V |
| ADC | ADS1115 | Same as the Cuda sender |
| Volts | 100 kΩ and 2.7 kΩ, 1% metal film, and 100 nF | Joined before the 10 Ω, so its drop is not measured |
| Current | YHDC HSTS016L, 50 A, **3.3 V supply, 1.65 V ± 0.625 V** | The common 5 V version (2.5 V) is the wrong one |
| At A0 | 1 kΩ in series and 100 nF to GND | Filter |

Connect the thin positive wire on the DPV side of the pack plug, so that unplugging the pack turns everything off. The sender
transmits all the time, at an estimated 0.5 to 1 W.

Take any 18650 out of the ESP32 board. Unplug the pack before connecting USB: pack negative and USB ground are joined. Above
60 V DC is a shock hazard, and the module is not isolated from what it measures.

## Calibration

`ads` shows both inputs. Type `zero` with the motor off, `volts` with a multimeter's reading, then run the motor and type `flip` if amps
are negative. The ring may read 1 to 2 A out before `zero`, and less than 1 A counts as none.

## Logging

Neither of these is written yet.

- **SD card:** the LoRa32 sender has no slot. A 3.3 V microSD breakout can go on GPIO 17 (CLK), 23 (MOSI), 22 (MISO) and 13 (CS), which
  this firmware does not use. Check the 3.3 V supply holds up while it writes.
- **On the ESP32:** 128 KB is set aside, about 4 hours at one 8 byte reading a second.
