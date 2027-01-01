# Wi-Fi: firmware updates and settings

The handset and the senders have a web page to load firmware and change settings, much like DecoPlayer's. Wi-Fi is off
until it is turned on, and turns off after 10 minutes without use.

## Set up, once

1. Copy `secrets.example.ini` to `secrets.ini` and fill in the home network. Git ignores it. A `dpv-secrets.ini` in
   your home folder works too, for builds from a copy of the project.
2. Load each board over USB. This first load divides the flash into two halves for firmware. Settings, pairing and
   calibration are kept.

Firmware files hold the Wi-Fi password from `secrets.ini`, so don't share them. Without `secrets.ini` a board makes its own
network until a home network is set on its page.

## Turn it on

| | |
|---|---|
| Handset | Settings > Handset > Wi-Fi. SELECT turns it off. Over USB: `w` |
| Sender, from the handset | Settings > DPV > DPV sender Wi-Fi, which shows On once the sender has it on. The same again turns it off |
| Sender, by itself | Hold the PRG button for 2 seconds, or type `wifi` over USB. The same again turns it off |

The board joins the home network. If it can't within 15 seconds, it makes its own, called DPV-handset- or DPV-sender-
and its id. Its screen shows the network, the address to open in a browser, and the page password.
"Wrong password?" there means the home network refused the saved password. Join the board's own network and correct it
on the page.

The page password is needed to change anything, and to join the board's own network. Each board makes its own at first.
**Write down the sender's before closing its housing**, or set one for all boards as `page_password` in `secrets.ini`.
It can be changed on the page.

Neither turns on while the handset is under water, and going below 0.5 m turns the handset's off. Wi-Fi does not pass through an
alloy hull or water, so an alloy DPV has to be open.

## Load firmware

Build it, then on the page choose the file and press Load:

    .pio/build/adafruit_20_lora/firmware.bin        (handset)
    sender/.pio/build/cuda_12s/firmware.bin         (sender)

Or from the PC, with `page_password` in `secrets.ini`:

    pio run -e adafruit_20_lora -t ota
    pio run -d sender -e cuda_12s -t ota --upload-port 192.168.1.57

- The old firmware keeps running until all of the new one has arrived and been checked. If it is interrupted, nothing changes.
- Firmware for another board is refused. A different build for the same board, such as Bluetooth in place of LoRa, or
  `cuda_12s` on the other DPV's sender, is allowed, but the page says so first.
- After a load the board turns Wi-Fi on again by itself, for 2 minutes if it isn't used, and the page then says which firmware
  runs. If the board doesn't answer within 90 seconds, the page says that it doesn't know.
- Leave the board on for 10 seconds afterwards. If the new firmware crashes or restarts before then, the board goes back to
  the old one. The page shows which version is running.
- The sender refuses while the motor is running, and the handset at 10% battery or less.

## Settings

The handset's page has everything in its settings menu, with the same limits. Only what you changed is sent. Choosing a DPV from
the list fills in its figures when saved. The compass is still calibrated on the handset, as it has to be turned. Attitude
zero can be set from the page: hold the DPV level for 2 seconds, then lift its nose about 30 degrees and hold it. The DPV's name can only be set here.

The sender's page shows live volts and amps, and has the calibration commands that otherwise need USB: zero, volts, amps, direction
and inputs, as well as the charge count and simulator.

## Test

`sh tools/web-page/run.sh 8080 handset` runs the page on a PC with the same code as the board.
