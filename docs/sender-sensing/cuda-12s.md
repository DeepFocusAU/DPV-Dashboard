# 12S sender for the DiveX Cuda

The existing test rig: an early LoRa32 board, an ACS758 board, an ADS1115 converter module and two resistors, with the
ESP32 on its own 18650. Build `cuda_12s`. Checked from photos only, and not yet run.

## Wiring

| From | To |
|---|---|
| ADS1115 V and sensor VCC | ESP32 **3.3**, not 5V |
| ADS1115 G and sensor GND | ESP32 GND |
| ADS1115 SCL (blue) | ESP32 15, shared with the screen |
| ADS1115 SDA (yellow) | ESP32 4, shared with the screen |
| Sensor OU1 | One of ADS1115 A0 and A1 |
| Middle of the two resistors | The other of A0 and A1 |
| 100 kΩ | Battery positive to the middle |
| 5.6 kΩ | The middle to GND |
| Battery negative | GND |
| 18650 | The board's battery socket |

On the 18650, the 5V pin likely follows the cell as it runs down, and the sensor's zero would move with it. On USB it is
about 5 V, which the ADS1115 would put on the ESP32's 3.3 V pins.

A full 12S pack (50.4 V) puts 2.7 V on the converter, inside its 3.3 V supply. This rig is not for 14S.

Before it goes in the DPV, put a 1 A fuse for at least 60 V DC where the thin battery positive wire starts.

## First start

1. Battery pack off. Connect USB, with the LoRa antenna on, and type `ads`. It shows the four inputs. The one near 1650 mV
   is the sensor, and the one near 0 is the volts.
2. If they are the other way round from the labels it prints, type `inputs 1 0`.
3. Motor off: type `zero`, and wait 10 seconds.
4. Connect the pack, with the motor still off. Type `volts` and what a multimeter shows, such as `volts 45.2`.
5. Run the motor. If amps show negative, type `flip`.

On the handset, pair the sender and set Battery cells to 12.
