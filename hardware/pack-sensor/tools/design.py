"""Single source for the pack sensor: parts, nets, schematic and board positions.

gen_sch.py draws the schematic from this. gen_pcb.py builds the board from the
netlist that KiCad exports from that schematic. x runs from X0 to W,
y down from Y0, seen from the top. The display board is soldered 5 mm above the top side with its
back facing this board and its USB-C socket towards the top edge.
"""
X0, W, Y0, YB = -4.4, 36.5, -1.0, 43.0    # left, right, top and bottom edge
WB, H = W - X0, YB - Y0                # board width and height
XC = 23.5                              # centre of the display board
HDR = (XC - 8.89, XC + 8.89)           # header rows, 17.78 mm apart (Waveshare drawing and STEP file)
HDR_Y = 17.22                          # first pin of each row
POSTS = [(XC + sx * dx, y) for dx, y in ((8.16, 8.30), (6.64, 40.30)) for sx in (-1, 1)]    # metal posts under the display: 2.5 mm spacers go here
TIES = [(x, y) for x in (-1.6, 34.8) for y in (8.3, 17.9)]    # cable tie slots: the + wire ties round the top edge
CLAMP_TIES = [(20.4, 40.8), (26.6, 40.8)]    # slots for a 2.5 mm tie round the clamp cable
MOUNT = [(x, y) for x in (-7.1, 38.4) for y in (8.3, 40.7)]      # M2 holes for a case: tabs on the left, the button strip on the right
WR = MOUNT[2][0] + 2.2                 # right edge of the button strip
def outline():
    """(x, y, corner radius), clockwise from the top left"""
    l, r = MOUNT[0][0] - 2.2, WR; a, b, c = 5.5, 11.1, 38.2      # tabs: a to b between the 50 A wires, c to the bottom edge
    return [(X0, Y0, .5), (W, Y0, .5), (W, a, 1), (r, a, 1.5), (r, YB, 1.5),
            (l, YB, 1.5), (l, c, 1.5), (X0, c, 1), (X0, b, 1), (l, b, 1.5), (l, a, 1.5), (X0, a, 1)]
HV = ["VPACK", "VF", "VIN", "SW", "BST"]  # up to 100 V from ground: 0.6 mm spacing

R, C = "Device:R", "Device:C"
R06, C06, C08 = "Resistor_SMD:R_0603_1608Metric", "Capacitor_SMD:C_0603_1608Metric", "Capacitor_SMD:C_0805_2012Metric"
C12 = "Capacitor_SMD:C_1210_3225Metric"
PINS = "Connector_PinHeader_2.54mm:PinHeader_1x09_P2.54mm_Vertical"

# ref: (symbol, footprint, value, LCSC, {pin: net}, (sheet x, y in 1.27 mm grid units), (board x, y, rotation))
P = {}
def part(ref, sym, fp, val, lcsc, nets, sch, pcb): P[ref] = (sym, fp, val, lcsc, nets, sch, pcb)
def two(ref, sym, fp, val, lcsc, a, b, sch, pcb): part(ref, sym, fp, val, lcsc, {"1": a, "2": b}, sch, pcb)

# --- 50 A path. Shunt in the negative lead: GND is the pack's negative
# Wires solder to large pads on the back: 1 = negative, 2 = positive
part("J1", "Connector_Generic:Conn_01x02", "pack-sensor:Wire_Pack_50A", "PACK WIRES", "", {"1": "GND", "2": "VPACK"}, (20, 30), (0, 0, 0))
part("J2", "Connector_Generic:Conn_01x02", "pack-sensor:Wire_Motor_50A", "MOTOR WIRES", "", {"1": "LOAD_N", "2": "VPACK"}, (20, 42), (0, 0, 0))
part("RS1", "Device:R_Shunt", "pack-sensor:Shunt_2512_Kelvin", "0.5mR 6W", "C469426", {"1": "GND", "2": "S_P", "3": "S_N", "4": "LOAD_N"}, (48, 36), (17.5, 13.3, 0))

# --- Pack volts to 5 V
two("F1", "Device:Fuse", "Fuse:Fuse_Littelfuse-NANO2-451_453", "1A 125V", "C3099", "VPACK", "VF", (90, 30), (-1.2, 39.05, 90))
two("R1", R, "Resistor_SMD:R_2512_6332Metric", "10R 1W", "C16861", "VF", "VIN", (102, 30), (-1.2, 32.1, 90))
two("C1", C, C12, "2.2uF 100V", "C86054", "VIN", "GND", (114, 30), (-1.45, 23.9, 90))
two("C2", C, C12, "2.2uF 100V", "C86054", "VIN", "GND", (126, 30), (1.55, 23.9, 90))
two("C3", C, C08, "100nF 100V", "C28233", "VIN", "GND", (138, 30), (4.0, 24.6, 90))
two("R2", R, "Resistor_SMD:R_0805_2012Metric", "2.2M", "C26113", "EN", "VF", (150, 30), (2.75, 35.8, 180))
two("R13", R, R06, "330k", "C23137", "EN", "GND", (162, 46), (4.2, 37.5, 0))
two("C14", C, C06, "100nF 50V", "C14663", "EN", "GND", (174, 46), (3.9, 34.2, 0))
part("SW1", "Switch:SW_SPDT", "Button_Switch_SMD:SW_SPDT_Shouhan_MSK12C02", "ON / OFF", "C431541", {"1": None, "2": "EN", "3": "GND"}, (164, 60), (10.1, 41.1, 0))
part("J7", "Connector_Generic:Conn_01x02", "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical", "link = off", "", {"1": "EN", "2": "GND"}, (150, 60), (32.55, 41.0, 90))
part("U1", "pack-sensor:SCT2A10A", "Package_SO:SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", "SCT2A10ASTER", "C2916528",
     {"1": "GND", "2": "VIN", "3": "EN", "4": "RT", "5": "FB", "6": None, "7": "BST", "8": "SW", "9": "GND"}, (174, 34), (5.8, 29.0, 0))
two("R3", R, R06, "510k", "C23192", "RT", "GND", (90, 46), (3.9, 32.7, 0))
two("C4", C, C06, "100nF 50V", "C14663", "BST", "SW", (102, 46), (10.6, 27.8, 90))
two("L1", "Device:L", "Inductor_SMD:L_Changjiang_FNR6045S", "47uH 1.3A", "C168087", "SW", "5V_BUCK", (114, 46), (8.3, 21.7, 90))
two("C5", C, C08, "22uF 25V", "C45783", "5V_BUCK", "GND", (126, 46), (12.4, 19.9, 90))
two("C6", C, C08, "22uF 25V", "C45783", "5V_BUCK", "GND", (138, 46), (2.9, 19.7, 180))
two("R4", R, R06, "2k", "C22975", "FB_DIV", "FB", (150, 46), (11.2, 31.5, 180))
two("R5", R, R06, "120k", "C25808", "FB_DIV", "5V_BUCK", (90, 60), (11.2, 33.1, 180))
two("R6", R, R06, "24k", "C23352", "FB_DIV", "GND", (102, 60), (11.2, 36.3, 180))
two("C7", C, C06, "100pF 50V", "C14858", "FB_DIV", "5V_BUCK", (114, 60), (11.2, 34.7, 180))
two("D1", "Device:D_Schottky", "Diode_SMD:D_SOD-123", "B5819W", "C8598", "+5V", "5V_BUCK", (126, 60), (12.35, 24.3, 90))
two("D2", "Device:D_TVS", "Diode_SMD:D_SMA", "SMAJ5.0A", "C113952", "5V_BUCK", "GND", (182, 60), (7.6, 34.85, 90))
two("C8", C, C08, "22uF 25V", "C45783", "+5V", "GND", (138, 60), (18.0, 29.8, 0))

# --- Meter chip
two("R7", R, R06, "10R", "C22859", "S_P", "IN_P", (30, 64), (16.7, 16.5, 270))
two("R8", R, R06, "10R", "C22859", "S_N", "IN_N", (42, 64), (18.3, 16.5, 270))
two("C10", C, C06, "100nF 50V", "C14663", "IN_P", "IN_N", (54, 64), (17.1, 18.65, 0))
part("U2", "Sensor_Energy:INA226", "Package_SO:VSSOP-10_3x3mm_P0.5mm", "INA226AIDGSR", "C49851",
     {"1": "GND", "2": "GND", "3": "ALERT", "4": "SDA", "5": "SCL", "6": "+3V3", "7": "GND", "8": "VDIV", "9": "IN_N", "10": "IN_P"}, (40, 90), (18.0, 22.3, 90))
two("C11", C, C06, "100nF 50V", "C14663", "+3V3", "GND", (62, 82), (21.8, 21.5, 0))
two("R10", R, "Resistor_SMD:R_1206_3216Metric", "1M", "C17927", "VDIV", "VPACK", (74, 82), (3.6, 41.55, 180))
two("R9", R, R06, "330k", "C23137", "VDIV", "GND", (62, 94), (21.8, 18.5, 0))
two("C12", C, C06, "100nF 50V", "C14663", "VDIV", "GND", (74, 94), (21.8, 20.0, 0))
two("R11", R, R06, "4.7k", "C23162", "SDA", "+3V3", (62, 106), (22.4, 22.9, 0))
two("R12", R, R06, "4.7k", "C23162", "SCL", "+3V3", (74, 106), (22.4, 24.3, 0))

# --- Display board, soldered on by its own pins (not fitted by JLC), seen from the top with USB-C up: VBUS row on the right.
# 5 V goes in at BAT, so nothing reaches the USB socket. Free: 0 (BOOT)
part("J3", "Connector_Generic:Conn_01x09", PINS, "VBUS G 3V3 0 2 3 4 5 6", "", {"1": None, "2": "GND", "3": "+3V3", "4": None, "5": "SDA", "6": "NEXT", "7": "SCL", "8": "ALERT", "9": "SELECT"}, (110, 90), (HDR[1], HDR_Y, 0))
part("J4", "Connector_Generic:Conn_01x09", PINS, "TX RX BAT G 11 10 9 8 7", "", {"1": "CL_OFF", "2": "LORA_RST", "3": "+5V", "4": "GND", "5": "LORA_NSS", "6": "LORA_MOSI", "7": "LORA_MISO", "8": "LORA_SCK", "9": "LORA_DIO0"}, (130, 90), (HDR[0], HDR_Y, 0))

# --- LoRa radio, Ai-Thinker Ra-02 (SX1278, 433 MHz), JLC fits it only with Standard assembly. On the back, so the antenna socket is at the left edge
part("U3", "pack-sensor:Ra-02", "pack-sensor:Ra-02_Hand", "Ra-02 433 MHz", "C90039",
     {"1": "GND", "2": "GND", "3": "+3V3", "4": "LORA_RST", "5": "LORA_DIO0", "6": None, "7": None, "8": None, "9": "GND", "10": None, "11": None,
      "12": "LORA_SCK", "13": "LORA_MISO", "14": "LORA_MOSI", "15": "LORA_NSS", "16": "GND"}, (176, 92), (4.6, 29.6, 270))
two("C9", C, C08, "22uF 25V", "C45783", "+3V3", "GND", (150, 106), (18.0, 32.0, 0))
two("C13", C, C06, "100nF 50V", "C14663", "+3V3", "GND", (162, 106), (18.0, 33.9, 0))

# --- Optional clamp sensor for when the motor is not wired through the board: YHDC HSTS016L, 3.3 V version
# (1.65 V +/- 0.625 V at rated amps, 12 mA). Read as output minus reference. The 100k resistors pull an empty socket to 0 V
part("J5", "Connector_Generic:Conn_01x04", "Connector_JST:JST_PH_S4B-PH-K_1x04_P2.00mm_Horizontal", "CLAMP HSTS016L 3.3V", "", {"1": "3V3_CL", "2": "GND", "3": "CL_OUT", "4": "CL_REF"}, (30, 126), (26.5, 29.6, 180))
two("R16", R, R06, "100k", "C25803", "CL_OUT", "GND", (46, 126), (25.5, 32.2, 0))
two("R17", R, R06, "100k", "C25803", "CL_REF", "GND", (58, 126), (21.8, 32.2, 0))
two("R14", R, R06, "1k", "C21190", "CL_OUT", "CL_A0", (70, 126), (29.6, 29.0, 0))
two("R15", R, R06, "1k", "C21190", "CL_REF", "CL_A1", (82, 126), (29.6, 30.6, 0))
two("C15", C, C06, "100nF 50V", "C14663", "CL_A0", "GND", (94, 126), (26.0, 27.2, 0))
two("C16", C, C06, "100nF 50V", "C14663", "CL_A1", "GND", (106, 126), (29.5, 27.2, 0))
part("U4", "Analog_ADC:ADS1115IDGS", "Package_SO:VSSOP-10_3x3mm_P0.5mm", "ADS1115IDGSR", "C37593",
     {"1": "GND", "2": None, "3": "GND", "4": "CL_A0", "5": "CL_A1", "6": "GND", "7": "GND", "8": "+3V3", "9": "SDA", "10": "SCL"}, (126, 126), (27.6, 23.4, 0))
two("C17", C, C06, "100nF 50V", "C14663", "+3V3", "GND", (146, 126), (27.6, 20.4, 0))

# --- Clamp supply switch: GPIO 44 low = on. R18 holds it off in sleep and at start-up. R19 and C18 slow the switching
part("Q1", "Transistor_FET:AO3401A", "Package_TO_SOT_SMD:SOT-23", "AO3401A", "C15127", {"1": "CL_G", "2": "+3V3", "3": "3V3_CL"}, (86, 110), (29.4, 33.4, 180))
two("R18", R, R06, "100k", "C25803", "+3V3", "CL_G", (98, 110), (25.5, 33.8, 0))
two("R19", R, R06, "10k", "C25804", "CL_G", "CL_OFF", (110, 110), (29.5, 35.6, 0))
two("C18", C, C06, "100nF 50V", "C14663", "+3V3", "CL_G", (122, 110), (25.5, 35.4, 0))
two("C19", C, C06, "100nF 50V", "C14663", "3V3_CL", "GND", (134, 110), (22.0, 33.9, 0))
# --- Current alert: the INA226 pulls GPIO 5 low to wake the ESP32-S3. R20 holds it high in sleep
two("R20", R, R06, "100k", "C25803", "ALERT", "+3V3", (190, 90), (29.5, 37.2, 180))

# --- Buttons beside the display, 10 mm tall: level with the screen. Press = low, pull-ups inside the ESP32-S3. GPIO 3 and 6 can wake it
for ref, net, y in (("SW2", "NEXT", 23.8), ("SW3", "SELECT", 33.5)):
    part(ref, "Switch:SW_Push", "pack-sensor:SW_TS-1002S_6x6", net, "C455120", {"1": net, "2": "GND"}, (150 if net == "NEXT" else 166, 90 if net == "NEXT" else 76), (37.2, y, 90))

FLAGS = {"GND": (20, 54), "VPACK": (30, 54), "VIN": (40, 54), "+5V": (50, 54), "+3V3": (60, 54), "LOAD_N": (70, 54)}
TITLES = [("Optional clamp sensor, I2C 0x48", 24, 114), ("50 A path (shunt in the negative lead)", 12, 20), ("Pack volts to 5 V, 0.6 A", 86, 20), ("Volts and amps meter, I2C 0x40", 24, 74), ("Display board, expansion and radio connectors", 104, 74)]
