# LoRa 433 MHz proof of concept

Takes the place of Bluetooth between the sender and the handset, with the same data, once a second. It is
there to find out how far 433 MHz reaches under water before any money goes into a custom board.

**Never power a LoRa board without its antenna.** The sender transmits as soon as it starts, and sending
without an antenna can destroy the radio.

## Sender

A Heltec WiFi LoRa 32 or a clone. It must be the 433 MHz version, also sold as 470-510 MHz: the 868/915 MHz
one has the wrong parts for this. The chip decides the firmware:

| LoRa chip | Main chip | Board | Firmware |
|---|---|---|---|
| SX1276 or SX1278 | ESP32 | V1, V2 | `heltec_v2` |
| SX1262 | ESP32-S3 | V3 | `heltec_v3` |

The board in use is an early LoRa32 with 4 MB of flash, marked 20170815, the same as in the Lost and Found
trackers. It uses `heltec_v2`, whose radio, OLED and button pins match those trackers. Don't use a Heltec V2 board
setting from elsewhere: it assumes 8 MB, and the board then restarts over and over.

It needs no wiring. It starts with its simulator on, and transmits all the time.

The screen turns off 5 minutes after the last press of the PRG button, and the sender keeps transmitting. A press
turns the screen on again, and another changes the page. The other button is RST, which restarts the board.

| Page | Shows |
|---|---|
| Readings | Volts and amps, energy and temperature, number of the last reading |
| Radio | Readings sent and failed, minutes since starting, strength of the last command from the handset |

The top line of both has the sender id and SIM, LIVE, NO SENSR if the sensor module does not answer,
NO VOLTS if it reads under 10 V, or NO RADIO if the LoRa chip is not working.

## Handset

An Ai-Thinker Ra-02 (SX1278, 433 MHz, 3.3 V) on a blue "LoRa-02" breakout. It works with either sender. RST and
all the DIO pins stay unconnected, as the handset asks it over SPI whether anything has arrived.

| Marked on the breakout | D32 Pro pin | Wire | |
|---|---|---|---|
| 3.3V | 3V | Orange | Not 5 V |
| GND | GND | Grey | Any one of them |
| SCK | 18 | Yellow | Shared with the screen |
| MISO | 34 | Green | Was 19, which the depth sensor now uses. On a LOLIN32 Lite it is still 19 |
| MOSI | 23 | Blue | Shared with the screen |
| NSS | 26 | Purple | |

Leave the D32 Pro's microSD slot empty, as it uses the same wires as the screen, LoRa module and depth sensor.

The LoRa firmware has one more page, after the DPV power page. Settings and pairing work as with
Bluetooth.

| | |
|---|---|
| SIGNAL dBm | Strength of the last reading. Nearer 0 is stronger, and about -125 is the limit |
| SNR dB | Strength above the noise. About -12 is the limit |
| HEARD, LAST 20 s | Readings that arrived, out of those sent |
| SILENT FOR | Time since the last reading |

NO RADIO means the module does not answer: check its wires. While this page is open the handset does not
sleep or turn its screen off, so change page after a test. The same figures go to USB.

## Two DPVs

Each DPV has its own sender, with its own id, shown on the top line of its screen. The handset uses one at a time:

1. Hold the handset next to the DPV you will use. Pairing takes the strongest.
2. Settings > DPV > Pair DPV. After 5 seconds check that the id is the one on that sender's screen.
3. Enter that DPV's battery and motor settings once. They are kept for each id, and come back when you pair it again.

What the handset shows then only ever comes from the paired DPV. If it is not paired and hears two, it shows
2 DPVs HEARD: PAIR ONE and no DPV figures. Senders that hear each other take turns, so they don't
drown each other out.

## Range test

1. In air, 1 m apart, HEARD should be 100% within half a minute. If not, fix that first.
2. Note the readings with both units in their housings and still in air.
3. Use the sea, or 35 g of salt per litre. Fresh water reaches many times further and says nothing about the sea.
4. Put both units, and all of both antennas, at least 30 cm under water. Keep them that far from the surface, the bottom and
   the walls too, or the signal can go around through the air.
5. Hold each distance for 30 seconds and write down SIGNAL and HEARD: 5, 10, 15, 20, 30, 50 and 100 cm.
6. Repeat the furthest one that worked with one unit turned 90 degrees.
7. Mount both on the DPV as they will be used, and repeat there. This is the result that counts.

It passes if HEARD stays at 95% or more at the mounted distance and SIGNAL is at least 10 dB above the
-125 limit. Expect about 10 to 20 cm in the sea: salt water takes 550 to 630 dB off each metre at 433 MHz,
and the link has about 140 dB to spend before antenna losses. That is a calculation, which this test is there to check.

## Radio settings

433.92 MHz, 125 kHz bandwidth, spreading factor 9, coding rate 4/5, 10 dBm, in `lib/DpvLora/DpvLora.h`.
Both ends must match. Australia's class licence for low interference potential devices allows 25 mW (14 dBm) EIRP from
433.05 to 434.79 MHz, including the antenna's gain. More power hardly helps in the sea, where 6 dB is about 1 cm.

## Reserved sender pins

For the battery sensor: GPIO 36 for current and GPIO 39 for pack volts. Both are on the header of the 20170815
board, and neither is used by the radio, screen or button. See `docs/sender-sensing/README.md`.
