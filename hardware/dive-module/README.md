# Dive module (125 kHz version), PAUSED

Paused by Damien on 2026-12-25: a proof of concept with off-the-shelf LoRa 433 MHz parts comes first.
The radio part went on as its own board in `../radio-module`.
**Do not order from this folder. There are no JLC files yet and the review is not finished.**

One 18 x 29 mm, 4-layer, 1.0 mm board for both handset and DPV. It replaces the handset's Adafruit
LSM9DS1 board (33.4 x 20.4 mm) on the same four wires: 3V3, GND, SDA, SCL.

| Block | Parts |
|---|---|
| Charging | LM66100 ideal diode, MCP73831 1S charger at about 425 mA (needs a protected cell) |
| Motion | LSM6DSV16X gyro and accelerometer (I2C 0x6A), MMC5983MA compass (0x30) |
| Radio | AS3933 receiver with two 7.2 mH coils, DRV8837 transmitter driving an external antenna, DPV end only |
| Control | ATtiny1616, I2C device to the ESP32, programmed over UPDI |

`tools/design.py` is the single source. Everything else is generated from it.

## Done
- Schematic: KiCad 9 ERC, 0 errors (2 harmless warnings about grounded IMU pins).
- Board: fully routed. DRC 0 unconnected, 0 clearance errors, 0 shorts, 0 schematic mismatches.
  2 cosmetic notes: J2 has 2 thermal spokes, and U3's pin 1 mark is clipped.
- Every part's pads and pin numbers match JLC/LCSC's own footprint within 0.22 mm (`review/compare_footprints.py`).
  Rotation offsets for the placement file are in `review/jlc-rotation-offsets.json`.
- ATtiny alternate I2C and SPI pins confirmed against megaTinyCore's pin definitions.
- Hot-plug simulation (`review/hotplug_sim.py`): the cable spike could pass the LM66100's 6 V limit, so R1 is now
  1 ohm in series with the charge input.
- Cost cut from 21 part types to 15, with basic parts for the 10 uF, 100 nF, 4.7k, 4.7R and 1R.

## Unchecked
- Nothing has been built, powered or tested in water. Radio range of about 1 m is a calculation only.
- The rotation offsets have not been checked in JLC's placement preview. U1 (SC-70-6) is the one to look at first.
- Housing material: aluminium blocks 125 kHz, so the coils and antenna need plastic in front of them.
- Antenna price. C16 (4.7 nF) must match the antenna actually bought.
- The cost below is worked out from list prices, not a JLC quote.

## Left to do
1. Re-route with vias at least 0.30 mm (hole centre) from pads, so solder cannot run into them. The tools already ask for
   this, but the saved board was routed with 0.17 mm, and the re-route was stopped one spacing error short, near C1/R3/U1.
2. Panel of 5 boards with rails, about 98 x 70 mm (JLC Standard assembly needs 70 x 70 mm). Two panels make 10 boards.
   Keep break-off tabs away from the sensors and coils.
3. Export Gerbers, drill, BOM and placement files, and check them by reading them back.
4. Firmware: ATtiny (none written) and new ESP32 drivers for both sensors.

## Cost, 10 boards, US$ before shipping and GST (December 2026)
| Item | Cost |
|---|---|
| Parts, about $11.60 a board | 116 |
| Standard assembly: setup 25.56, stencil 8.21, 15 part types at 1.53, joints | 60 |
| Bare 4-layer boards (guess) | 10 to 25 |
| Possible fixture fee, part spares | 0 to 40 |
| **Total** | **about 190 to 240** |

Economic assembly is not possible with these sensors: JLC lists both as "Standard Only". The motion sensors that
qualify cost $6.90 to $22 each, which is more than the saving.

## Antenna (DPV end)
Premo KGEA-BFCWX-B-0345J, 345 uH potted, 103 x 20 x 9 mm, or a wound ferrite rod of the same inductance. It rings at about
145 V, so insulate the wires. Keep it at least 100 mm from the receive coils. The handset needs no extra antenna.

## Rebuilding (KiCad 9)
```
python3 tools/gen_sch.py .
kicad-cli sch export netlist -o dm.net dive-module.kicad_sch
python3 tools/gen_pcb.py dm.net unrouted.kicad_pcb
python3 tools/pcb_io.py dump unrouted.kicad_pcb board.json
python3 tools/route.py board.json routes.json 80        # needs numpy, numba, scipy
python3 tools/pcb_io.py load unrouted.kicad_pcb routes.json dive-module.kicad_pcb
```
`gen_*.py` and `pcb_io.py` need KiCad's own Python. Files in `review/` are one-off check scripts with paths from the
machine they ran on.
