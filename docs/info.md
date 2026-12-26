# DPV Dashboard

**A digital compass, and live battery and power readings from your DPV, on one screen in front of you.**

![The handset showing the horizon, heading and DPV battery](info/photo-attitude.jpg)

A small **sender** inside the DPV (underwater scooter) measures its battery. It radios the readings to a **handset** mounted on the
DPV, which adds its own compass, depth and dive time.

> **This is a prototype.** Don't rely on it for depth, time or range. Dive with your own computer and plan.

## What it tells you

| | |
|---|---|
| **Which way am I going?** | Digital compass, corrected for tilt. Lock a heading and an arrow shows the way back to it |
| **How much battery is left?** | DPV charge as a bar and a percentage |
| **How far can I still go?** | Estimated range at cruise and at full speed |
| **How hard is the motor working?** | Motor power %, volts, amps and watts |
| **Am I level?** | Roll and pitch, with an aircraft style horizon |
| **How deep, and how long?** | Depth, dive time and water temperature |
| **Is something wrong?** | Clear messages for low battery, lost signal or a failed sensor |

## See it move

The compass and the level bar follow the handset as it turns and tilts. The bar is white when level, red rolled left and
green rolled right.

![The handset being tilted, with its heading and level bar following](info/handset-moving.gif)

## Photos

**Beside a Shearwater dive computer**

![The handset's main page next to a Shearwater dive computer](info/photo-beside-computer.jpg)

At the surface the handset shows air pressure in millibars, here 1012, and changes to depth when a dive starts. This photo
was taken on earlier firmware, which labelled it PRESS instead of SURFACE.

**Loading new firmware**

![The handset showing firmware loading at 91%](info/photo-firmware.jpg)

After the first load by USB, updates go over [Wi-Fi](wifi.md), so the handset's housing stays closed.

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

## More

| | |
|---|---|
| [Build and setup guide](../README.md) | Wiring, loading firmware, and how every setting works |
| [Technical notes](technical.md) | Architecture, radio, range figures, test status and backlog |
| [Wi-Fi](wifi.md) | Updates and settings from a browser |
| [LoRa radio](lora.md) | Boards, wiring and range test |
| [Battery sensing](sender-sensing/README.md) | Wiring the sender to the DPV's battery |
| Printed parts | [Hull mount](../hardware/hull-mount/README.md) and [bezel](../hardware/bezel/README.md) |
