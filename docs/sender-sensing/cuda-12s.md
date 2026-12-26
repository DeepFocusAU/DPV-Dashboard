# 12S sender for the DiveX Cuda

The existing test rig: an early LoRa32 board, an ACS758 board, an ADS1115 converter module and two resistors, with the
ESP32 on its own 18650. Build `cuda_12s` for LoRa, or `cuda_12s_ble`
for Bluetooth. Both use the same saved calibration. On the bench with a 34 cell NiMH pack it showed 16.2 to 16.4 A
against 16.2 A on an ammeter. It has since run closed up in the Cuda, over LoRa.

## Wiring

| From | To |
|---|---|
| ADS1115 V | ESP32 **3.3**, not 5V |
| Sensor VCC | 5 V boost module OUT+, not the ESP32's 5V pin |
| Boost module IN+ | 18650 positive |
| Boost module IN− and OUT− | ESP32 GND |
| ADS1115 G and sensor GND | ESP32 GND |
| ADS1115 SCL (blue) | ESP32 15, shared with the screen |
| ADS1115 SDA (yellow) | ESP32 4, shared with the screen |
| Sensor OU1 | 10 kΩ, then ADS1115 A0 |
| ADS1115 A0 | 10 kΩ, then GND |
| Middle of the 100 kΩ and 5.5 kΩ | ADS1115 A1 |
| 100 kΩ | Battery positive to the middle |
| 5.5 kΩ | The middle to GND |
| Battery negative | GND |
| 18650 | The board's battery socket |

This sensor board does not work at 3.3 V: OU1 gave 0.5 V instead of 1.65 V. At 5 V it gives the correct 2.5 V. The two
10 kΩ resistors halve that, because the converter runs on 3.3 V. Keep the converter on 3.3 V, as it would otherwise put 5 V
on the ESP32's 3.3 V pins.

The 18650 cannot run this sensor directly: the 5V pin gave 3.4 V with a flat cell, and a full cell is only 4.2 V. The sender
could then show about 50 A with the motor off. The boost module gives the sensor a steady 5 V. Keep its output off the 5V
pin, which also feeds the board's 18650 charger. On a module with links A and B, both must be open for 5 V. Measure its
output before connecting the sensor. It draws from the 18650 all the time, so take the cell out after use or fit a switch.

A full 12S pack (50.4 V) puts 2.6 V on the converter, inside its 3.3 V supply. This rig is not for 14S.

Before it goes in the DPV, put a 1 A fuse for at least 60 V DC where the thin battery positive wire starts.

## First start

1. Battery pack off. Connect USB, with the LoRa antenna on, and type `ads`. It shows the four inputs. The one near 1250 mV
   is the sensor, and the one near 0 is the volts.
2. If they are the other way round from the labels it prints, type `inputs 1 0`.
3. Motor off: type `zero`, and wait 10 seconds.
4. Connect the pack, with the motor still off. Type `volts` and what a multimeter shows, such as `volts 45.2`.
5. Run the motor or another load. If amps show negative, type `flip`.
6. With an ammeter in series and a steady load of at least 3 A, type `amps` and what it shows, such as `amps 8.4`. A larger
   current gives a better result.

On the handset, pair the sender and set Battery cells to 12.
