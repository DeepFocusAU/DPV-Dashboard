"""Single source for the radio module: parts, nets, schematic and board positions.

One board, two independent halves: receiver on the left, transmitter on the right. They share no
copper, so a receiver-only board can be cut off along the line at x = CUT.
gen_sch.py draws the schematic from this. gen_pcb.py builds the board from the netlist KiCad exports
from that schematic, so a slip in either shows up in KiCad's ERC and schematic parity checks.
"""
W, H, CUT = 32.5, 16.4, 19.0   # mm

R, C = "Device:R", "Device:C"
R04, C04, C08 = "Resistor_SMD:R_0402_1005Metric", "Capacitor_SMD:C_0402_1005Metric", "Capacitor_SMD:C_0805_2012Metric"
R12, C12 = "Resistor_SMD:R_1206_3216Metric", "Capacitor_SMD:C_1206_3216Metric"
PAD_S, PAD_L = "radio-module:WirePad_0.8mm", "radio-module:WirePad_1.0mm"
PIN, TP = "Connector:Conn_01x01_Pin", "Connector:TestPoint"
COIL = "radio-module:L_TDK_B82450A"

# ref: (symbol, footprint, value, LCSC, {pin: net}, (sheet x, y in 1.27 mm grid units), (board x, y, rotation))
# A net of None is a deliberate no-connect.
P = {}
def part(ref, sym, fp, val, lcsc, nets, sch, pcb): P[ref] = (sym, fp, val, lcsc, nets, sch, pcb)

# --- Receiver, AS3933 at 125 kHz. Header J1 to J9, 2.0 mm pitch
for i, (n, net) in enumerate([("3V3", "+3V3"), ("GND", "GND"), ("CLK", "LF_CLK"), ("DAT", "LF_DAT"), ("WAKE", "LF_WAKE"),
                              ("CS", "LF_CS"), ("SCK", "LF_SCK"), ("MOSI", "LF_MOSI"), ("MISO", "LF_MISO")]):
    part(f"J{i+1}", PIN, PAD_S, n, "", {"1": net}, (20, 30 + 6 * i), (1.5 + 2.0 * i, 15.0, 0))
part("U1", "radio-module:AS3933-BTST", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", "AS3933-BTST", "C40571",
     {"1": "LF_CS", "2": "LF_SCK", "3": "LF_MOSI", "4": "LF_MISO", "5": "+3V3", "6": "GND", "7": "LF_Y", "8": "LF_Z",
      "9": "LF_X", "10": "GND", "11": "+3V3", "12": None, "13": "GND", "14": "LF_WAKE", "15": "LF_DAT", "16": "LF_CLK"},
     (52, 50), (9.6, 9.4, 180))
part("C1", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (74, 36), (15.2, 9.3, 0))
part("C2", C, C08, "10uF", "C15850", {"1": "+3V3", "2": "GND"}, (82, 36), (15.9, 11.0, 0))
part("R1", R, R04, "100k", "C25741", {"1": "LF_CS", "2": "GND"}, (90, 36), (15.2, 12.45, 0))   # keeps the chip deselected while the ESP32 boots
part("L1", "Device:L", COIL, "7.2mH", "C3285089", {"1": "LF_X", "2": "GND"}, (74, 56), (2.05, 6.9, 270))
part("C3", C, C04, "100pF C0G", "C1546", {"1": "LF_X", "2": "GND"}, (82, 56), (5.2, 5.6, 180))
part("C9", C, C04, "100pF C0G", "C1546", {"1": "LF_X", "2": "GND"}, (82, 71), (5.2, 4.6, 180))   # two basic 100 pF make the 200 pF tuning value
part("L2", "Device:L", COIL, "7.2mH", "C3285089", {"1": "LF_Y", "2": "GND"}, (92, 56), (11.4, 2.05, 180))
part("C4", C, C04, "100pF C0G", "C1546", {"1": "LF_Y", "2": "GND"}, (100, 56), (15.6, 5.6, 0))
part("C10", C, C04, "100pF C0G", "C1546", {"1": "LF_Y", "2": "GND"}, (100, 71), (15.6, 4.6, 0))
part("TP1", TP, "TestPoint:TestPoint_Pad_D1.0mm", "LFZ", "", {"1": "LF_Z"}, (74, 86), (14.8, 7.3, 0))
part("TP2", TP, "TestPoint:TestPoint_Pad_D1.0mm", "GND", "", {"1": "GND"}, (82, 88), (17.2, 7.3, 0))

# --- Transmitter, full bridge into R2 + C6 + antenna coil in series. Header J10 to J14, 2.54 mm pitch
for i, (n, net) in enumerate([("5V", "TX_5V"), ("GND", "TX_GND"), ("TXA", "TX_A"), ("TXB", "TX_B"), ("EN", "TX_EN")]):
    part(f"J{i+10}", PIN, PAD_L, n, "", {"1": net}, (126, 36 + 6 * i), (21.0 + 2.54 * i, 15.0, 0))
part("U2", "Driver_Motor:DRV8837", "Package_SON:WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm", "DRV8837DSGR", "C39159",
     {"6": "TX_B", "5": "TX_A", "7": "TX_EN", "8": "TX_5V", "1": "TX_5V", "4": "TX_GND", "9": "TX_GND", "2": "TX_OUT1", "3": "TX_OUT2"},
     (152, 58), (25.6, 9.9, 270))
part("C5", C, C08, "10uF", "C15850", {"1": "TX_5V", "2": "TX_GND"}, (152, 33), (29.6, 9.2, 0))
part("C7", C, C04, "100nF", "C1525", {"1": "TX_5V", "2": "TX_GND"}, (144, 33), (29.0, 11.0, 0))
part("R2", R, R12, "10R", "C17903", {"1": "TX_OUT2", "2": "TX_ANT2"}, (174, 42), (23.0, 5.2, 90))
part("C6", C, C12, "4.7nF C0G 630V", "C3872563", {"1": "TX_OUT1", "2": "TX_ANT1"}, (184, 42), (27.3, 5.2, 90))
part("C8", C, C12, "trim, not fitted", "", {"1": "TX_OUT1", "2": "TX_ANT1"}, (200, 42), (30.3, 5.2, 90))
part("J15", PIN, PAD_L, "ANT1", "", {"1": "TX_ANT1"}, (214, 62), (28.8, 1.6, 0))
part("J16", PIN, PAD_L, "ANT2", "", {"1": "TX_ANT2"}, (214, 70), (21.3, 1.6, 0))
DNP = {"C8"}

FLAGS = {"+3V3": (20, 86), "GND": (28, 86), "TX_5V": (126, 68), "TX_GND": (134, 68)}   # power enters here from outside
TITLES = [("RECEIVER, 125 kHz (handset)", 16, 14), ("TRANSMITTER, 125 kHz (DPV). External 345 uH antenna coil on ANT1 and ANT2", 122, 14)]
GROUNDS = {"GND": (0.35, CUT - 0.75), "TX_GND": (CUT + 0.75, W - 0.35)}   # x range of each ground pour
WIDE = {"TX_5V": .3, "TX_GND": .3, "TX_OUT1": .3, "TX_OUT2": .3, "TX_ANT1": .6, "TX_ANT2": .5, "GND": .25, "+3V3": .3}
CLEAR = {"TX_ANT1": 0.6}   # about 130 V peak to ground while sending
