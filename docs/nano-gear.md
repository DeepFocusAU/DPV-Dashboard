# DPV gear on the handset (backlog)

Paused on 2026-12-25: motor power as a percentage is worked out from the battery sensor instead. The
Arduino Nano ([DPV.trigger](https://github.com/DeepFocusAU/DPV.trigger)) keeps running the motor, and the
sender only listens to its signal.

**State:** the gear is read, sent and drawn on the main page. The PC tests pass (`tools/gear-test/run.sh` and
`tools/ui-preview`). The sender firmware with it has **not been compiled**, and nothing has run on hardware.

**To resume:** build `heltec_v2_sensor` and `heltec_v3_sensor`, wire it as below, and check the gear in the
serial monitor with the propeller off.

## Wiring

| From | To |
|---|---|
| Nano D5 (the motor controller's signal) | 10k resistor, placed at the Nano end |
| Other end of the 10k | Sender pin 39 (Heltec V1 or V2) or 7 (V3), and 20k to the sender's GND |

- This turns 5 V into 3.3 V. With the 10k at the Nano end, a shorted wire can't pull the signal down.
- The sender's supply already joins the pack negative. On USB alone, join the two GNDs for the test.

## What the Nano sends

A pulse 50 times a second: 1500 us stopped, then 1650, 1750, 1825, 1885 and 2000 us for gears 1 to 5. These
are also in `lib/DpvGear/GearDecoder.h`, which must change with them. When stopped there is no gear to show,
as the Nano goes back to 4 after 1.55 s. Its unsmoothed output for an analogue ebike controller is not supported.
