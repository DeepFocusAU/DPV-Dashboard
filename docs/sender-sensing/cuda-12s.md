# 12S sender for the DiveX Cuda

The existing test rig: an early LoRa32 board, an ACS758 board, an ADS1115 converter module and two resistors, with its
own 5 V supply. Build `cuda_12s`. The converter and sensor have been checked on the bench, but not with a battery
pack or a motor.

## Wiring

| From | To |
|---|---|
| ADS1115 V | ESP32 **3.3**, not 5V |
| Sensor VCC | ESP32 **5V** |
| ADS1115 G and sensor GND | ESP32 GND |
| ADS1115 SCL (blue) | ESP32 15, shared with the screen |
| ADS1115 SDA (yellow) | ESP32 4, shared with the screen |
| Sensor OU1 | 10 kΩ, then ADS1115 A0 |
| ADS1115 A0 | 10 kΩ, then GND |
| Middle of the 100 kΩ and 5.5 kΩ | ADS1115 A1 |
| 100 kΩ | Battery positive to the middle |
| 5.5 kΩ | The middle to GND |
| Battery negative | GND |
| 5 V supply | The board's USB socket |

This sensor board does not work at 3.3 V: OU1 gave 0.5 V instead of 1.65 V. At 5 V it gives the correct 2.5 V. The two
10 kΩ resistors halve that, because the converter runs on 3.3 V. Keep the converter on 3.3 V, as it would otherwise put 5 V
on the ESP32's 3.3 V pins.

On the 18650 alone the 5V pin gives only 3.4 V. The current sensor does not work on that, and the sender could show about
50 A with the motor off. Power the board with 5 V through its USB socket, such as from a USB power bank, and leave the
18650 out. For good, a 5 V boost module on the 18650 can feed the 5V pin.

A full 12S pack (50.4 V) puts 2.6 V on the converter, inside its 3.3 V supply. This rig is not for 14S.

Before it goes in the DPV, put a 1 A fuse for at least 60 V DC where the thin battery positive wire starts.

## First start

1. Battery pack off. Connect USB, with the LoRa antenna on, and type `ads`. It shows the four inputs. The one near 1250 mV
   is the sensor, and the one near 0 is the volts.
2. If they are the other way round from the labels it prints, type `inputs 1 0`.
3. Motor off: type `zero`, and wait 10 seconds.
4. Connect the pack, with the motor still off. Type `volts` and what a multimeter shows, such as `volts 45.2`.
5. Run the motor. If amps show negative, type `flip`.

On the handset, pair the sender and set Battery cells to 12.
