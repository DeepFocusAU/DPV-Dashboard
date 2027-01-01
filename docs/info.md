# DPV Dashboard

**Your DPV's battery, power and range, with a compass, depth and dive time, on one screen in front of you.**

## Summary

- **What it is:** a small sender inside the DPV (underwater scooter) measures its battery and radios the readings to a handset
  mounted on the DPV. The handset adds its own compass, depth and dive time.
- **What it shows:** charge, estimated range, motor power, heading, roll and pitch, depth, time and temperature.
- **Where it's up to:** a working prototype, tested on the bench and once in the water.
- **Main limit:** the radio only crosses a short gap in sea water, so the signal can drop out. A longer reaching radio is planned.

> **Don't rely on it for depth, time or range.** Dive with your own computer and plan.

<img src="info/photo-attitude.jpg" width="420" alt="The handset showing the horizon, heading and DPV battery"> <img src="info/handset-moving.gif" width="332" alt="The handset being tilted, with its heading and level bar following">

*The prototype. Right: the heading and level bar follow the handset as it turns and tilts.*

**Jump to:** [What it tells you](#what-it-tells-you) · [The four pages](#the-four-pages) · [How it works](#how-it-works) ·
[Good to know](#good-to-know) · [Photos](#more-photos) · [Guides](#guides)

## What it tells you

| Question | On the screen |
|---|---|
| **Which way am I going?** | Digital compass, corrected for tilt. Lock a heading and an arrow shows the way back to it |
| **How much battery is left?** | DPV charge as a bar and a percentage |
| **How far can I still go?** | Estimated range at cruise and at full speed |
| **How hard is the motor working?** | Motor power %, volts, amps and watts |
| **Am I level?** | Roll and pitch, with an aircraft style horizon |
| **How deep, and how long?** | Depth, dive time and water temperature |
| **Is something wrong?** | Clear messages for low battery, lost signal or a failed sensor |

## The four pages

Press **MOVE** to change page and **ENTER** to choose. These pictures are drawn by the handset's own screen code, with example values.

### Main: everything at a glance

![Main page with callouts](info/main.png)

### Compass: hold a heading

![Compass page with callouts](info/compass.png)

### Attitude: stay level

![Attitude page with callouts](info/attitude.png)

### DPV power: battery and range

![DPV power page with callouts](info/power.png)

<details>
<summary><b>Alarms and messages</b></summary>

![Alarm screens](info/alarms.png)

</details>

<details>
<summary><b>Settings, radio and Wi-Fi screens</b></summary>

![Settings, radio and Wi-Fi screens](info/settings.png)

</details>

<details>
<summary><b>Watch a simulated dive</b></summary>

![A simulated dive through every page](info/simulated-dive.gif)

Every figure is made up, and time runs up to 6 times faster. To see it on a handset, choose
Settings > Handset > Simulator > Full, **never in the water**.

</details>

## How it works

![Sender, radio link and handset](info/architecture.svg)

1. The **sender** measures the DPV's volts and amps, and counts the energy used.
2. It **radios** a reading to the handset, normally once a second.
3. The **handset** works out charge, range and motor power, and shows them with its own compass and depth readings.

The dashboard is separate from the DPV's trigger and motor control, and can't affect them.

## Good to know

- **The radio only crosses a short gap in sea water**, about 10 to 20 cm by calculation, so the handset is mounted on the DPV
  close to the sender. In the first water test the signal came and went. A longer reaching radio is [planned](technical.md#backlog).
- **Range is a guide** until you enter your own figures. A list of 36 DPVs gives you a starting point.
- **The screen is hard to read in full sun.** A brighter one is planned.
- **It works without a DPV too.** Compass mode hides the DPV readings.

<details>
<summary><b>Full feature list</b></summary>

**Dive**

- Depth, water temperature, and air pressure at the surface, for salt or fresh water
- Bottom time by Shearwater's rules: starts at 0.9 m, pauses above 0.5 m, with an End dive delay of 20 seconds to 10 minutes
- Surface time after a dive, in green
- Metric or imperial

**Navigation**

- Tilt corrected compass, as a full rose or a strip
- Heading lock, with an arrow and degrees for the way to turn
- Roll and pitch, as a bar on the main page and as an aircraft style horizon
- Attitude zero with a nose lift, so the handset works out how it is mounted
- Compass mode, for use without a DPV

**DPV**

- Battery charge, volts, amps, watts, and Wh left and used
- Motor power as a percentage of the DPV's max watts
- Range left at cruise and at full speed, for single or doubles
- List of 36 DPVs that fills in battery and range figures, each of which can be changed
- Several DPVs, each with its own name, sender and saved settings
- Signal bars, and clear alarms for a lost signal, no sensor, no voltage and low battery

**Handset**

- Two buttons: NEXT changes page or moves, SELECT chooses. The bezel calls them MOVE and ENTER
- Sleeps after 5 minutes without movement, but never during a dive. Both buttons together wake it
- Web page over Wi-Fi to load firmware and change settings, off under water
- Simulator modes for testing without sensors, a sender or either

**Sender**

- Measures volts and up to 50 A in either direction, calibrated over USB or Wi-Fi
- Keeps the energy count when it is turned off
- Its own small screen for readings, radio and Wi-Fi

</details>

## More photos

<img src="info/photo-beside-computer.jpg" width="640" alt="The handset's main page next to a Shearwater dive computer">

*Beside a Shearwater dive computer. At the surface the handset shows air pressure in millibars, here 1012, and changes to depth
when a dive starts. Taken on earlier firmware, which labelled it PRESS instead of SURFACE.*

<img src="info/photo-firmware.jpg" width="400" alt="The handset showing firmware loading at 91%">

*Loading new firmware. After the first load by USB, updates go over [Wi-Fi](wifi.md), so the housing stays closed.*

## Guides

| Guide | What is in it |
|---|---|
| [Build and setup guide](../README.md) | Wiring, loading firmware, and how every setting works |
| [Technical notes](technical.md) | Architecture, radio, range figures, test status and backlog |
| [Wi-Fi](wifi.md) | Updates and settings from a browser |
| [LoRa radio](lora.md) | Boards, wiring and range test |
| [Battery sensing](sender-sensing/README.md) | Wiring the sender to the DPV's battery |
| Printed parts | [Hull mount](../hardware/hull-mount/README.md) and [bezel](../hardware/bezel/README.md) |
