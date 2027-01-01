# 125 kHz radio module, revision B

One 32.5 x 16.4 mm, 2-layer board that can send or receive. The left half is the receiver (handset), the right half the
transmitter (DPV). The halves share no copper, so for the handset the board can be cut along the dashed line to 19 x 16.4 mm.
**PARKED on 1 January 2027: do not order.** Damien chose LoRa 433 MHz on the 50 A sensor board instead, so that board no longer has a
connector for this module. Revision B below is complete and its order files pass their checks, so it can be picked up again. Before
ordering it would need:
- a 5-pin connector back on the sensor board, or another 5 V supply and three free GPIOs at the DPV end
- connectors fitted by JLC on the parts side, as Damien does not want to solder pins. B9B-PH-K-S, B5B-PH-K-S and, for the antenna,
  B2B-XH-A are all accepted for Economic assembly. Revision B has them hand soldered on the back.

**Not built or tested yet.** There is no firmware for it yet either.

![Top and bottom](board-top-bottom.png)

Revision B takes JST PH connectors (2.0 mm pitch) on the back. Revision A had plain wire holes: don't order it.

## Ordering from JLCPCB
Files are in `jlc/`.
1. Upload `radio-module-gerbers.zip`. 2 layers, 1.6 mm, 1 oz, green, lead-free HASL, single PCB (not a panel), 10 pieces.
2. Turn on PCB Assembly: **Economic**, top side, 10 pieces. Leave "Confirm Parts Placement" on.
3. Upload `radio-module-BOM.csv` and `radio-module-CPL.csv`.
4. In the placement preview check that the pin 1 dot of U1 (bottom right corner) and U2 (top right corner) match the
   printed triangles.

C8 and the connectors are left empty on purpose. The 50 A sensor board is a separate design in the same checkout: it needs 2 oz
copper, and a mixed panel costs one extra US$8.18 setup per design, the same as ordering it separately.

## Connectors, on the back
Not fitted by JLC, which keeps the order single sided and Economic. Put them in from the back and solder on the front.
Bare wires fit the same holes.

| Place | Top entry | Side entry | Cable housing |
|---|---|---|---|
| J1, handset, 9 pins | B9B-PH-K-S (LCSC C157968) | S9B-PH-K-S (C157912) | PHR-9 |
| J2, DPV, 5 pins | B5B-PH-K-S (C157993) | S5B-PH-K-S | PHR-5 |

Pin 1 is the square pad, 3V or 5V. The printed outline on the back is for the top entry type. Ready-made PH cables come both
straight and reversed, and the wire colours vary: check with a meter that 5V goes to 5V before powering up.

## Receiver, J1, on the handset's LOLIN D32 Pro
These pins are a proposal. They assume the Ra-02 LoRa module has been removed.

| Pin | Signal | D32 Pro pin |
|---|---|---|
| 3V | 3.3 V (2.4 to 3.6 V) | 3V |
| G | GND | GND |
| CL | CL_DAT, recovered bit clock | 5 (also the board's LED) |
| DA | DAT, received data | 39 (VN) |
| WK | WAKE, goes high when a signal arrives | 36 (VP) |
| CS | Chip select, active **high** | 26 |
| CK | SPI clock | 18, shared with the screen |
| DI | MOSI, into the board | 23, shared with the screen |
| DO | MISO, out of the board | 34 |

SPI is mode 1, up to 6 MHz. If a wire must go, leave out CL: the ESP32 can recover the bit timing from DAT.

## Transmitter, J2 (pins as agreed with the 50 A sensor board before its connector was removed)
| Pin | Signal | ESP32-S3-LCD-1.47B pin |
|---|---|---|
| 5V | 4.3 to 5.5 V, about 0.15 A averaged over a burst at 4.4 V (calculated) | 5V |
| GND | GND | GND |
| TA, TB | 125 kHz square waves in opposite phase, 3.3 V | two free ones, see below |
| EN | High to send. Off when low or not connected | one free one, see below |

GPIO 11, 10 and 9 were planned for this, but the sensor board now uses them for LoRa. GPIO 3, 5, 43 and 44 are free.

Send in bursts only. R2 dissipates about 1.3 W while the carrier is on, so it must not be left on.

## Antenna (one per DPV, on A1 and A2)
- Needs 345 uH to resonate with C6 (4.7 nF). Example: Premo KGEA-BFCWX-B-0345J, 103 x 20 x 9 mm.
  Seen at EUR 10 in Premo's own shop, and US$15 plus US$60 freight through DigiKey.
- Or wind one on a ferrite rod and adjust the turns to 345 uH with an LCR meter.
- A1 reaches about 140 V peak. Insulate both wires and the antenna before it goes near water.
- Keep it at least 100 mm from the receiver. Delrin and plastic let 125 kHz through, so the handset and a plastic DPV hull are
  fine with everything inside. 3 mm of aluminium cuts it by about 90 dB (calculated), so on an alloy hull such as the Cuda the
  antenna must go outside, sealed, with its wires through a gland. The board stays inside.
- Outside an alloy hull, lay the rod along the hull, not pointing at it, with a 10 to 20 mm plastic spacer. Metal nearby lowers the
  inductance, so tune it in place.
- If the antenna measures low, add a 1206 C0G 630 V capacitor at C8. A few percent can also be corrected by changing the
  transmit frequency in firmware.
- The handset needs no external antenna.

The receiver has two coils at right angles, both in the plane of the board, so it is deaf to a field straight through the board.
LFZ and G on the back take a third coil (7.2 mH with 200 pF across it) if that turns out to matter.

## Cost for 10 (list prices seen 1 January 2027, US$, before freight and GST)
| Item | US$ |
|---|---|
| Parts, AS3933 being 32 of it | 47 |
| Economic setup 8.18, stencil 1.53, 4 extended parts at 3.07, soldering and placement check | 23 |
| Bare boards (estimate) | 2 to 5 |
| X-ray of U2, if JLC applies it (1.64 each) | 0 to 16 |
| **Total** | **72 to 91** |

Basic parts are used wherever one exists. Extended: U1, U2, the coils and C6.

## Checks done
- KiCad 9 ERC: 0 errors. DRC: 0 unconnected, 0 schematic mismatches, 1 minor note (the ground pad of J1 joins the front
  ground area by one spoke; the back ground area connects it fully).
- `review/verify_order_files.py` reads the exported files back. Each part is put at its listed position and rotation using JLC/LCSC's
  own footprint: every pin number lands on the right pad, within 0.19 mm.
- Transmit current and voltage: `review/transmit_current.py`. Calculated only.
- Range is a calculation of about 1 m in seawater. It needs a water test.

## Rebuilding
As for `../dive-module`: edit `tools/design.py`, then run `gen_sch.py`, `gen_pcb.py`, `pcb_io.py dump`, `route.py`, `pcb_io.py load` and
`export_jlc.py`. Scripts in `review/` are one-off checks with paths from the machine they ran on.
