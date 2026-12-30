# DPV sender voltage and current sensing

For a clamp-on current sensor, 16S packs and no 18650, see [all-packs.md](all-packs.md).

Reads any pack from 24 V lead acid to 14S lithium (58.8 V full), up to about 56 A. Not yet tried on real hardware.

![Circuit](schematic.svg)

This is the version that uses the ESP32's own pins, built as `heltec_v2_sensor`. The 12S rig for the DiveX Cuda has an
ADS1115 converter module instead: see [cuda-12s.md](cuda-12s.md). Both send the same readings to the handset, and save
their calibration on the sender.

## Parts for one sender

- LoRa sender board with its 433 MHz antenna
- ACS758-050B sensor board, marked VCC, GND, OU1, OU2, IP+ and IP−, or a loose ACS758-050B (see below)
- 100 kΩ and 3.9 kΩ resistors, 1% metal film
- 100 nF ceramic capacitor, recommended

## Wiring

| From | To |
|---|---|
| Sensor VCC | Sender 3V3. Not 5V: the output could then go above what the pin can take |
| Sensor GND | Sender GND |
| Sensor OU1 | Sender GPIO 36 |
| Sensor OU2 | Nothing. Its amplifier needs at least 4.4 V |
| Sensor IP− | Battery positive, after the main fuse |
| Sensor IP+ | Motor controller positive |
| Battery positive | 100 kΩ, then sender GPIO 39. Put the resistor at the battery end |
| Sender GPIO 39 | 3.9 kΩ to GND, with the 100 nF across it |
| Battery negative | Sender GND |

Battery on IP− makes the output fall as motor current rises, from 1.65 V to 0.33 V at 50 A, where the ESP32 reads
well. The other way round, 50 A is 2.97 V, where it does not. `flip` is there for a sensor that can't be turned round.

The sensor terminals are at battery voltage: insulate them.

## Using a loose ACS758

Needs two more 100 nF ceramic capacitors and a 1 kΩ resistor. With the printing facing you and the three thin legs pointing down:

| Leg | To |
|---|---|
| Thin, left (VCC, beside the dot) | Sender 3V3 |
| Thin, middle (GND) | Sender GND |
| Thin, right (output) | 1 kΩ, then sender GPIO 36 |
| Wide, left (IP−) | Battery positive, after the main fuse |
| Wide, right (IP+) | Motor controller positive |

- Solder one 100 nF straight across VCC and GND at the sensor.
- Put the other from GPIO 36 to GND at the sender. It must be on the sender side of the 1 kΩ: the sensor can only drive
  10 nF directly.
- Solder the motor cables straight onto the wide legs. Do not run 50 A through stripboard or thin board copper.
- Tie both cables down so that nothing pulls on the legs, and insulate each wide leg.

## Calibration

Over USB, with the motor off. Type `sim off` first if the simulator is on.

1. `zero`, then wait 10 seconds. Expect about 1650 mV. About 400 mV means the sensor is the one-way U version, which this
   build does not support.
2. `volts 25.2`, with what a multimeter shows on the pack.
3. `amps 8.4`, with what an ammeter in series shows at a steady load of at least 3 A. The more current, the better.
4. `cal` shows what is saved, and `cal clear` goes back to the defaults.

## Limits

- Expect a few percent error in amps, and up to about 1 A of drift from hot to cold. Below 1 A reads as zero, so slow
  charging is not counted.
- The sensor maker only specifies accuracy at 5 V. At 3.3 V, compare it with a clamp meter.
- 50 A continuous on this small board in a sealed housing is not proven. Check the terminal temperature after a run.
- The resistors draw about 0.6 mA from a full 14S pack.

## Power for the sender

A USB power bank for the first test. To run from any of the packs, a Recom R-78HB5.0-0.5 (9 to 72 V in) to the 5V pin,
with a 10 Ω 3 W flameproof resistor and a 1 A 250 V fuse at the battery end, and an SMBJ60A clamp and 3.3 µF 100 V X7R capacitor at
its input. Never connect it and USB at the same time.
