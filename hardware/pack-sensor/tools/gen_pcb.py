"""Builds the board without signal tracks from the schematic's netlist and design.py.

usage: gen_pcb.py netlist.net out.kicad_pcb
"""
import sys, re, math, pcbnew
from pcbnew import FromMM, ToMM, VECTOR2I
from design import P, W, X0, Y0, YB as H, HV, M2, M3, TIES, XC
net, out = sys.argv[1:3]
OX, OY = 100.0, 100.0
F, B = pcbnew.F_Cu, pcbnew.B_Cu
mm = lambda x, y: VECTOR2I(FromMM(round(OX + x, 4)), FromMM(round(OY + y, 4)))

def sexpr(t):
    st = [[]]
    for m in re.finditer(r'"((?:[^"\\]|\\.)*)"|([()])|([^\s()"]+)', t):
        if m[2] == "(": st.append([])
        elif m[2] == ")": x = st.pop(); st[-1].append(x)
        else: st[-1].append(m[1] if m[1] is not None else m[3])
    return st[0][0]
get = lambda n, k: next((x for x in n if isinstance(x, list) and x[0] == k), None)
alln = lambda n, k: [x for x in n if isinstance(x, list) and x[0] == k]
N = sexpr(open(net).read())
comps = {get(c, "ref")[1]: c for c in alln(get(N, "components"), "comp")}
assert set(comps) == set(P), set(comps) ^ set(P)

b = pcbnew.NewBoard(out); b.SetCopperLayerCount(2)
ds = b.GetDesignSettings(); ds.SetBoardThickness(FromMM(1.6))
ds.m_TrackMinWidth = FromMM(0.2); ds.m_ViasMinSize = FromMM(0.6); ds.m_MinThroughDrill = FromMM(0.3); ds.m_ViasMinAnnularWidth = FromMM(0.15)
ds.m_MinClearance = FromMM(0.18); ds.m_CopperEdgeClearance = FromMM(0.4); ds.m_HoleToHoleMin = FromMM(0.25); ds.m_HoleClearance = FromMM(0.25)
ds.SetAuxOrigin(mm(X0, H))
nc = ds.m_NetSettings.GetDefaultNetclass(); nc.SetClearance(FromMM(0.2)); nc.SetTrackWidth(FromMM(0.25)); nc.SetViaDiameter(FromMM(0.6)); nc.SetViaDrill(FromMM(0.3))
k = pcbnew.NETCLASS("HV"); k.SetClearance(FromMM(0.6)); k.SetTrackWidth(FromMM(0.5)); k.SetViaDiameter(FromMM(0.8)); k.SetViaDrill(FromMM(0.4))
ds.m_NetSettings.SetNetclass("HV", k)
for n in HV: ds.m_NetSettings.SetNetclassPatternAssignment(n, "HV")

pinnet = {}
for n in alln(get(N, "nets"), "net"):
    ni = pcbnew.NETINFO_ITEM(b, get(n, "name")[1]); b.Add(ni)
    for nd in alln(n, "node"): pinnet[(get(nd, "ref")[1], get(nd, "pin")[1])] = ni
io = pcbnew.PCB_IO_KICAD_SEXPR()
def load(lib, name): return io.FootprintLoad("pack-sensor.pretty" if lib == "pack-sensor" else f"/usr/share/kicad/footprints/{lib}.pretty", name)
SOLID = ("J1", "J2", "RS1", "U1")
for ref, (sym, fp, val, lcsc, nets, sch, (x, y, r)) in P.items():
    c = comps[ref]; lib, name = get(c, "footprint")[1].split(":"); f = load(lib, name)
    f.SetFPID(pcbnew.LIB_ID(lib, name)); f.SetReference(ref); f.SetValue(get(c, "value")[1]); f.SetPath(pcbnew.KIID_PATH("/" + get(c, "tstamps")[1]))
    if lcsc: f.SetField("LCSC", lcsc); f.GetFieldByName("LCSC").SetVisible(False)
    else: f.SetExcludedFromBOM(True); f.SetExcludedFromPosFiles(True)
    b.Add(f)
    f.SetPosition(mm(x, y)); f.SetOrientationDegrees(r)
    for p in f.Pads():
        if (ref, p.GetNumber()) in pinnet: p.SetNet(pinnet[(ref, p.GetNumber())])
        elif p.GetNumber(): print("no net", ref, p.GetNumber())
        if ref in SOLID: p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    f.Reference().SetVisible(False); f.Value().SetVisible(False)
    for g in list(f.GraphicalItems()):
        if g.GetClass() == "PCB_TEXT" and g.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS): f.Remove(g)
        elif ref in ("J7",) and g.GetLayer() == pcbnew.F_SilkS: f.Remove(g)      # room for the pin names
def hole(ref, x, y, w, h):
    f = pcbnew.FOOTPRINT(b); f.SetReference(ref); f.SetFPID(pcbnew.LIB_ID("", "hole")); f.Reference().SetVisible(False); f.Value().SetVisible(False)
    f.SetAttributes(pcbnew.FP_BOARD_ONLY | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
    p = pcbnew.PAD(f); p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH); p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
    if w != h: p.SetShape(pcbnew.PAD_SHAPE_OVAL); p.SetDrillShape(pcbnew.PAD_DRILL_SHAPE_OBLONG)
    else: p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    p.SetSize(VECTOR2I(FromMM(w), FromMM(h))); p.SetDrillSize(VECTOR2I(FromMM(w), FromMM(h))); f.Add(p); b.Add(f); f.SetPosition(mm(x, y))
for i, (x, y) in enumerate(M2): hole(f"H{i+1}", x, y, 2.4, 2.4)
for i, (x, y) in enumerate(M3): hole(f"H{i+5}", x, y, 3.2, 3.2)

for i, (x, y) in enumerate(TIES): hole(f"H{i+10}", x, y, 3.0, 2.4 if y < 10 else 1.6)

def line(x1, y1, x2, y2, layer=pcbnew.Edge_Cuts, w=0.05):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_SEGMENT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(layer); s.SetWidth(FromMM(w)); b.Add(s)
def arc(cx, cy, a, r=0.5):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_ARC); pt = lambda d: mm(cx + r * math.cos(math.radians(d)), cy + r * math.sin(math.radians(d)))
    s.SetArcGeometry(pt(a), pt(a + 45), pt(a + 90)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.05)); b.Add(s)
q = 0.5
line(X0 + q, Y0, W - q, Y0); line(W, Y0 + q, W, H - q); line(W - q, H, X0 + q, H); line(X0, H - q, X0, Y0 + q)
arc(X0 + q, Y0 + q, 180); arc(W - q, Y0 + q, 270); arc(W - q, H - q, 0); arc(X0 + q, H - q, 90)

def zone(layers, netname, pts, prio, name, rule=False, clr=0.25):
    z = pcbnew.ZONE(b); o = z.Outline(); o.NewOutline()
    for x, y in pts: v = mm(x, y); o.Append(v.x, v.y)
    ls = pcbnew.LSET()
    for l in layers: ls.AddLayer(l)
    z.SetLayerSet(ls); z.SetZoneName(name)
    if rule:
        z.SetIsRuleArea(True); z.SetDoNotAllowCopperPour(True); z.SetDoNotAllowTracks(rule == "all"); z.SetDoNotAllowVias(rule == "all"); z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False)
    else:
        z.SetNet(b.FindNet(netname)); z.SetLocalClearance(FromMM(clr)); z.SetMinThickness(FromMM(0.25)); z.SetThermalReliefGap(FromMM(0.25)); z.SetThermalReliefSpokeWidth(FromMM(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL); z.SetAssignedPriority(prio); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    b.Add(z)
box = lambda x1, y1, x2, y2: [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]
zone((F, B), "VPACK", box(9.0, Y0 + 0.5, W - 4.4, 7.7), 5, "VPACK 50 A")
zone((F, B), "LOAD_N", box(26.7, 8.6, W - 4.4, 16.3), 4, "LOAD_N 50 A", clr=0.4)
zone((F, B), "GND", box(X0 + 0.5, Y0 + 0.5, W - 0.5, H - 0.5), 0, "GND")
zone((F,), None, box(23.3, 9.5, 26.7, 17.0), 0, "sense gap", rule="pour")
zone((F,), None, box(-7.6, 19.7, -4.6, 22.7), 0, "antenna hole", rule="all")      # the Ra-02 has a bare antenna hole here underneath
for x, y in M2 + M3:
    r = 2.35 if (x, y) in M2 else 3.2
    zone((F, B), None, [(x + r * math.cos(a * math.pi / 8), y + r * math.sin(a * math.pi / 8) * 1.1) for a in range(16)], 0, "screw head", rule="all")

for x, y in TIES: zone((F, B), None, box(x - 1.95, y - (1.65 if y < 10 else 1.25), x + 1.95, y + (1.65 if y < 10 else 1.25)), 0, "cable tie", rule="all")

def rect(x1, y1, x2, y2, netname):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_RECT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(F); s.SetWidth(0); s.SetFilled(True); s.SetNet(b.FindNet(netname)); b.Add(s)
def track(pts, netname, w, l=F):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(b); t.SetStart(mm(x1, y1)); t.SetEnd(mm(x2, y2)); t.SetWidth(FromMM(w)); t.SetLayer(l); t.SetNet(b.FindNet(netname)); b.Add(t)
vias = []
def via(x, y, netname, d=0.6, h=0.3):
    v = pcbnew.PCB_VIA(b); v.SetPosition(mm(x, y)); v.SetWidth(FromMM(d)); v.SetDrill(FromMM(h)); v.SetNet(b.FindNet(netname)); b.Add(v); vias.append((x, y, netname, d / 2))
rect(49.0, 5.3, 50.5, 5.9, "VPACK"); rect(49.9, 5.3, 50.5, 18.6, "VPACK")
rect(48.0, 18.85, 50.5, 19.35, "VPACK")
rect(50.0, 24.3, 52.8, 27.0, "VF")
rect(48.9, 28.4, 53.1, 35.7, "VIN"); rect(47.3, 34.5, 53.1, 35.7, "VIN"); rect(46.7, 30.42, 49.2, 31.2, "VIN"); rect(44.5, 30.4, 47.0, 30.87, "VIN")
rect(37.95, 31.61, 39.9, 36.0, "SW"); rect(36.9, 31.61, 38.2, 32.1, "SW")
rect(43.0, 35.1, 46.6, 36.2, "5V_BUCK"); rect(43.0, 38.5, 46.6, 39.6, "5V_BUCK")
def bare(x1, y1, x2, y2):      # bare copper underneath, for solder or a copper wire above 30 A
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_RECT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(pcbnew.B_Mask); s.SetWidth(0); s.SetFilled(True); b.Add(s)
bare(22.5, -1.0, 27.5, 4.0)
# sense leads leave the shunt between its pads
track([(23.65, 12.4), (24.2, 12.95), (24.2, 14.7)], "S_P", 0.3); track([(26.35, 12.4), (25.8, 12.95), (25.8, 14.7)], "S_N", 0.3)
# current sharing between the two copper layers beside the shunt
for i in range(4):
    for j in range(5):
        via(18.0 + i * 1.0, 11.25 + j * 0.95, "GND", 0.8, 0.4); via(29.0 + i * 1.0, 11.25 + j * 0.95, "LOAD_N", 0.8, 0.4)
for dx in (-0.58, 0, 0.58):
    for dy in (-1.2, 0, 1.2): via(42.5 + dx, 30.0 + dy, "GND", 0.6, 0.3)

# --- via from every surface ground pad to the bottom ground pour
pads = [p for f in b.GetFootprints() for p in f.Pads()]
def prect(p):
    q = p.GetBoundingBox(); return ToMM(q.GetLeft()) - OX, ToMM(q.GetTop()) - OY, ToMM(q.GetRight()) - OX, ToMM(q.GetBottom()) - OY
R_ = [(p.GetNetname(), prect(p), p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD) for p in pads]
for s in b.GetDrawings():
    if s.GetClass() == "PCB_SHAPE" and s.GetLayer() == F:
        q = s.GetBoundingBox(); R_.append((s.GetNetname(), (ToMM(q.GetLeft()) - OX, ToMM(q.GetTop()) - OY, ToMM(q.GetRight()) - OX, ToMM(q.GetBottom()) - OY), True))
R_.append(("VPACK", (9.0, Y0, W - 4.4, 7.7), False)); R_.append(("LOAD_N", (26.7, 8.6, W - 4.4, 16.3), False)); R_.append(("VPACK", (49.9, 5, 50.5, 19), True))
drect = lambda x, y, r: math.hypot(max(r[0] - x, 0, x - r[2]), max(r[1] - y, 0, y - r[3]))
def ok_via(x, y, rad=0.3):
    if not (X0 + rad + 0.45 <= x <= W - rad - 0.45 and Y0 + rad + 0.45 <= y <= H - rad - 0.45): return False
    if any(math.hypot(x - u, y - v) < 3.5 for u, v in M2 + M3) or (-8.1 < x < -4.1 and 19.3 < y < 23.1): return False
    if any(abs(x - u) < 2.4 and abs(y - v) < 2.0 for u, v in TIES): return False
    if any(math.hypot(x - u, y - v) < 0.65 for u, v, n, d in vias): return False
    for n, r, smd in R_:
        d = drect(x, y, r)
        if n == "GND":
            if d < (0.35 if smd else 0.4): return False
        elif d < rad + (0.62 if n in HV else 0.25): return False
    return True
missed = []
for (n, r, smd), p in zip(R_, pads):
    if n != "GND" or not smd or p.GetParentFootprint().GetReference() in ("RS1",) or (p.GetParentFootprint().GetReference(), p.GetNumber()) == ("U1", "9"): continue
    cx, cy = (r[0] + r[2]) / 2, (r[1] + r[3]) / 2; best = None
    for k in range(6, 52):
        for a in range(0, 360, 15):
            x, y = cx + 0.05 * k * math.cos(math.radians(a)), cy + 0.05 * k * math.sin(math.radians(a))
            if ok_via(x, y) and all(nn == "GND" or drect(cx + (x - cx) * t / 10, cy + (y - cy) * t / 10, rr) > 0.15 + (0.62 if nn in HV else 0.22) for nn, rr, _ in R_ for t in range(11)): best = (x, y); break
        if best: break
    if best: via(*best, "GND"); track([(cx, cy), best], "GND", 0.3)
    else: missed.append((p.GetParentFootprint().GetReference(), p.GetNumber()))
print("vias:", len(vias), "ground pads without own via:", missed)

def text(s, x, y, layer=pcbnew.F_SilkS, size=0.9, rot=0, just=None):
    t = pcbnew.PCB_TEXT(b); t.SetText(s); t.SetPosition(mm(x, y)); t.SetLayer(layer); t.SetTextSize(VECTOR2I(FromMM(size), FromMM(size)))
    t.SetTextThickness(FromMM(size * 0.16)); t.SetMirrored(layer == pcbnew.B_SilkS); t.SetTextAngleDegrees(rot); b.Add(t)
T, K = pcbnew.F_SilkS, pcbnew.B_SilkS
text("PACK +", 7, 6.2, K, 1.2); text("PACK -", 7, 8.1, K, 1.2); text("MOTOR +", 39.5, 6.2, K, 1.2); text("MOTOR -", 39.5, 8.1, K, 1.2)
for l in (T, K):
    text("LINK=OFF", 44.77, 20.95, l, 0.8); text("ON", 20.9, 37.3, l, 1); text("OFF", 26.3, 37.3, l, 1); text("POWER", 23.5, 35.6, l, 0.9)
text("DISPLAY USB THIS SIDE", 23.5, Y0 + 1.5, T, 0.9)
for i, (l, r) in enumerate(zip(("TX", "RX", "BAT", "GND", "11", "10", "9", "8", "7"), ("VBUS", "GND", "3V3", "0", "2", "3", "4", "5", "6"))):
    text(l, 17.0, 17.22 + 2.54 * i, K, 0.9); text(r, 34.9 if i else 35.3, 17.22 + 2.54 * i, K, 0.9)
text("Fit LoRa antenna before power", -0.8, 15.2, T, 0.8); text("ANT", -6.1, 21.2, T, 0.8)
text("DPV pack", XC, 21, K, 1.1); text("sensor rev D", XC, 23, K, 0.9); text("2027-01", XC, 24.8, K, 0.9); text("100 V, 50 A", XC, 28.4, K, 0.9); text("I2C 0x40", XC, 30.2, K, 0.9); text("shunt in -", XC, 32, K, 0.9)
b.BuildListOfNets(); b.SynchronizeNetsAndNetClasses(True); pcbnew.SaveBoard(out, b)
print("board:", len(b.GetFootprints()), "footprints")
