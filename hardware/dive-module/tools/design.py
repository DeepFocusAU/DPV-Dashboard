"""Single source for the dive module: parts, nets, schematic and board positions.

gen_sch.py draws the schematic from this. gen_pcb.py builds the board from the
netlist that KiCad exports from that schematic, so a wiring slip in either one
shows up in KiCad's own ERC and schematic parity checks.
"""
W, H = 18.0, 29.0   # board, mm

R, C = "Device:R", "Device:C"
R04, C04, C06 = "Resistor_SMD:R_0402_1005Metric", "Capacitor_SMD:C_0402_1005Metric", "Capacitor_SMD:C_0603_1608Metric"
PAD_S, PAD_L = "dive-module:WirePad_0.8mm", "dive-module:WirePad_1.0mm"
PIN = "Connector:Conn_01x01_Pin"

# ref: (symbol, footprint, value, LCSC, {pin: net}, (sheet x, y in 1.27 mm grid units), (board x, y, rotation))
# A net of None is a deliberate no-connect.
P = {}
def part(ref, sym, fp, val, lcsc, nets, sch, pcb): P[ref] = (sym, fp, val, lcsc, nets, sch, pcb)

# --- Charging: ideal diode + 1S charger
part("J6", PIN, PAD_S, "CHG+", "", {"1": "CHG_IN"}, (20, 30), (1.35, 27.6, 0))
part("J7", PIN, PAD_S, "CHG-", "", {"1": "GND"}, (20, 38), (3.6, 27.6, 0))
part("R1", R, "Resistor_SMD:R_1206_3216Metric", "1R", "C17928", {"1": "CHG_IN", "2": "CHG_R"}, (36, 30), (2.9, 25.45, 0))   # damps the hot-plug spike; U1 is a 6 V part
part("C1", C, C04, "100nF", "C1525", {"1": "CHG_R", "2": "GND"}, (46, 36), (1.55, 21.85, 180))
part("R2", R, R04, "4.7k", "C25900", {"1": "CHG_IN", "2": "CHG_SENSE"}, (56, 30), (1.55, 23.83, 0))
part("R3", R, R04, "4.7k", "C25900", {"1": "CHG_SENSE", "2": "GND"}, (56, 42), (1.55, 22.85, 180))
part("U1", "Power_Management:LM66100DCK", "Package_TO_SOT_SMD:SOT-363_SC-70-6", "LM66100DCKR", "C2869734",
     {"1": "CHG_R", "2": "GND", "3": "CHG_5V", "4": None, "5": None, "6": "CHG_5V"}, (74, 34), (4.45, 22.3, 0))
part("C3", C, C06, "10uF", "C19702", {"1": "CHG_5V", "2": "GND"}, (90, 40), (4.2, 20.1, 0))
part("U2", "Battery_Management:MCP73831-2-OT", "Package_TO_SOT_SMD:SOT-23-5", "MCP73831T-2ACI/OT", "C424093",
     {"1": None, "2": "GND", "3": "VBAT", "4": "CHG_5V", "5": "PROG"}, (110, 36), (8.35, 22.2, 0))
part("R4", R, R04, "4.7k", "C25900", {"1": "PROG", "2": "GND"}, (98, 46), (8.2, 19.9, 180))
part("R8", R, R04, "4.7k", "C25900", {"1": "PROG", "2": "GND"}, (104, 46), (10.2, 19.9, 0))   # 2.35k with R4: 425 mA
part("C4", C, C06, "10uF", "C19702", {"1": "VBAT", "2": "GND"}, (126, 40), (9.5, 25.2, 0))
part("J8", PIN, PAD_L, "BAT+", "", {"1": "VBAT"}, (136, 30), (6.2, 27.4, 0))
part("J9", PIN, PAD_L, "BAT-", "", {"1": "GND"}, (136, 38), (8.9, 27.4, 0))

# --- Host connection
for i, (n, net) in enumerate([("3V3", "+3V3"), ("GND", "GND"), ("SDA", "SDA"), ("SCL", "SCL")]):
    part(f"J{i+1}", PIN, PAD_S, n, "", {"1": net}, (160, 28 + 6 * i), (1.35, 14.4 + 2.0 * i, 0))
part("R5", R, R04, "4.7k", "C25900", {"1": "+3V3", "2": "SDA"}, (176, 32), (3.6, 16.3, 90))
part("R6", R, R04, "4.7k", "C25900", {"1": "+3V3", "2": "SCL"}, (184, 32), (4.6, 16.3, 90))
part("C5", C, C06, "10uF", "C19702", {"1": "+3V3", "2": "GND"}, (194, 32), (4.4, 14.2, 0))

# --- Controller
part("U3", "MCU_Microchip_ATtiny:ATtiny1616-M", "Package_DFN_QFN:VQFN-20-1EP_3x3mm_P0.4mm_EP1.7x1.7mm", "ATTINY1616-MNR", "C507118",
     {"15": "LF_SCK", "16": "LF_MISO", "17": "LF_MOSI", "18": None, "4": "+3V3", "21": "GND", "3": "GND", "19": "UPDI",
      "20": "SDA", "1": "SCL", "2": "IMU_INT", "5": "TX_A", "6": "TX_B", "7": "TX_EN", "8": "CHG_SENSE",
      "14": "LF_WAKE", "13": "LF_CLK", "12": "LF_CS", "11": "LF_DAT", "10": None, "9": None}, (46, 84), (15.2, 9.2, 90))
part("C6", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (72, 72), (15.2, 11.95, 180))
part("TP1", "Connector:TestPoint", "TestPoint:TestPoint_Pad_D1.0mm", "UPDI", "", {"1": "UPDI"}, (72, 88), (13.2, 11.8, 0))

# --- 125 kHz receiver
part("U4", "dive-module:AS3933-BTST", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", "AS3933-BTST", "C40571",
     {"1": "LF_CS", "2": "LF_SCK", "3": "LF_MOSI", "4": "LF_MISO", "5": "+3V3", "6": "GND", "7": "LF_Y", "8": "LF_Z",
      "9": "LF_X", "10": "GND", "11": "+3V3", "12": None, "13": "GND", "14": "LF_WAKE", "15": "LF_DAT", "16": "LF_CLK"},
     (110, 84), (8.7, 9.1, 180))
part("C7", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (130, 72), (10.8, 12.6, 0))
COIL = "dive-module:L_TDK_B82450A"
part("L1", "Device:L", COIL, "7.2mH", "C3285089", {"1": "LF_X", "2": "GND"}, (138, 88), (2.05, 6.6, 90))
part("C8", C, C04, "200pF C0G", "C325462", {"1": "LF_X", "2": "GND"}, (146, 88), (7.2, 5.2, 0))
part("L2", "Device:L", COIL, "7.2mH", "C3285089", {"1": "LF_Y", "2": "GND"}, (154, 88), (11.45, 2.35, 180))
part("C9", C, C04, "200pF C0G", "C325462", {"1": "LF_Y", "2": "GND"}, (162, 88), (10.6, 5.2, 180))
part("TP2", "Connector:TestPoint", "TestPoint:TestPoint_Pad_D1.0mm", "LFZ", "", {"1": "LF_Z"}, (172, 86), (13.0, 6.9, 0))
part("TP3", "Connector:TestPoint", "TestPoint:TestPoint_Pad_D1.0mm", "GND", "", {"1": "GND"}, (180, 86), (10.6, 6.9, 0))

# --- Motion sensors
part("U5", "Sensor_Motion:LSM6DSL", "Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y", "LSM6DSV16XTR", "C5267406",
     {"1": "GND", "2": "GND", "3": "GND", "14": "SDA", "13": "SCL", "12": "+3V3", "5": "+3V3", "6": "GND", "7": "GND",
      "8": "+3V3", "11": None, "10": None, "4": "IMU_INT", "9": None}, (46, 130), (9.5, 16.4, 0))
part("C10", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (68, 122), (9.5, 18.6, 0))
part("C11", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (76, 122), (12.2, 16.4, 90))
part("U6", "dive-module:MMC5983MA", "dive-module:MEMSIC_LGA-16_3x3mm_P0.5mm", "MMC5983MA", "C404329",
     {"1": "SCL", "16": "SDA", "4": "+3V3", "5": None, "15": None, "10": "MAG_CAP", "3": None, "6": None, "7": None, "8": None,
      "12": None, "14": None, "2": "+3V3", "13": "+3V3", "9": "GND", "11": "GND"}, (110, 130), (15.8, 15.9, 0))
part("C12", C, C06, "10uF", "C19702", {"1": "MAG_CAP", "2": "GND"}, (130, 132), (15.8, 18.5, 0))
part("C13", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (136, 122), (15.8, 13.6, 0))

# --- 125 kHz transmitter
part("U7", "Driver_Motor:DRV8837", "Package_SON:WSON-8-1EP_2x2mm_P0.5mm_EP0.9x1.6mm", "DRV8837DSGR", "C39159",
     {"6": "TX_A", "5": "TX_B", "7": "TX_EN", "8": "+3V3", "1": "VBAT", "4": "GND", "9": "GND", "2": "TX_OUT1", "3": "TX_OUT2"},
     (180, 130), (13.3, 21.3, 180))
part("C14", C, C06, "10uF", "C19702", {"1": "VBAT", "2": "GND"}, (164, 116), (12.05, 23.4, 180))
part("C15", C, C04, "100nF", "C1525", {"1": "+3V3", "2": "GND"}, (156, 116), (13.3, 19.3, 0))
part("R7", R, "Resistor_SMD:R_0805_2012Metric", "4.7R", "C17675", {"1": "TX_OUT2", "2": "TX_ANT2"}, (198, 122), (14.6, 25.0, 270))
part("C16", C, "Capacitor_SMD:C_1206_3216Metric", "4.7nF C0G 630V", "C3872563", {"1": "TX_OUT1", "2": "TX_ANT1"}, (206, 122), (16.7, 23.9, 270))
part("J10", PIN, PAD_S, "ANT1", "", {"1": "TX_ANT1"}, (212, 130), (16.6, 27.6, 0))
part("J11", PIN, PAD_S, "ANT2", "", {"1": "TX_ANT2"}, (212, 138), (14.2, 27.6, 0))

FLAGS = {"CHG_R": (46, 28), "GND": (28, 46), "+3V3": (202, 32)}   # power enters here from outside
TITLES = [("CHARGING: ideal diode + 1S 425 mA", 16, 18), ("HOST: 3V3 I2C, same four wires as the LSM9DS1 board", 154, 18),
          ("CONTROLLER: I2C device to the ESP32", 30, 58), ("125 kHz RECEIVER, two axes on board, third optional", 96, 58),
          ("GYRO + ACCEL  (0x6A)", 30, 108), ("COMPASS  (0x30)", 96, 108), ("125 kHz TRANSMITTER (antenna on DPV only)", 150, 104)]

# Trial placements: DM="U3=14.7,9.3,90;W=18" python ...
import os
for kv in filter(None, os.environ.get("DM", "").split(";")):
    k, v = kv.split("=")
    if k in ("W", "H"): globals()[k] = float(v)
    else: P[k] = P[k][:6] + (tuple(float(q) for q in v.split(",")),)
