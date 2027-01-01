"""Builds the board without signal tracks from the schematic's netlist and design.py.

usage: gen_pcb.py netlist.net out.kicad_pcb
"""
import sys, re, math, pcbnew
from pcbnew import FromMM, ToMM, VECTOR2I
from design import P, W, X0, Y0, YB as H, HV, TIES, CLAMP_TIES, MOUNT, WR, outline, XC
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
ds.m_MinResolvedSpokes = 1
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
    if ref == "U3": f.SetExcludedFromBOM(True); f.SetExcludedFromPosFiles(True)      # bought separately, soldered by hand
    b.Add(f)
    if ref in ("U3", "J5"): f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    f.SetPosition(mm(x, y)); f.SetOrientationDegrees(r)
    for p in f.Pads():
        if (ref, p.GetNumber()) in pinnet: p.SetNet(pinnet[(ref, p.GetNumber())])
        elif p.GetNumber(): print("no net", ref, p.GetNumber())
        if ref in SOLID: p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    f.Reference().SetVisible(False); f.Value().SetVisible(False)
    for g in list(f.GraphicalItems()):
        if g.GetClass() == "PCB_TEXT" and g.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS): f.Remove(g)
        elif ref in ("J3", "J4", "J7") and g.GetLayer() == pcbnew.F_SilkS: f.Remove(g)      # room for the pin names
def hole(ref, x, y, w, h):
    f = pcbnew.FOOTPRINT(b); f.SetReference(ref); f.SetFPID(pcbnew.LIB_ID("", "hole")); f.Reference().SetVisible(False); f.Value().SetVisible(False)
    f.SetAttributes(pcbnew.FP_BOARD_ONLY | pcbnew.FP_EXCLUDE_FROM_BOM | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
    p = pcbnew.PAD(f); p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH); p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
    if w != h: p.SetShape(pcbnew.PAD_SHAPE_OVAL); p.SetDrillShape(pcbnew.PAD_DRILL_SHAPE_OBLONG)
    else: p.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
    p.SetSize(VECTOR2I(FromMM(w), FromMM(h))); p.SetDrillSize(VECTOR2I(FromMM(w), FromMM(h))); f.Add(p); b.Add(f); f.SetPosition(mm(x, y))
for i, (x, y) in enumerate(TIES): hole(f"H{i+10}", x, y, 1.9, 2.2 if y < 10 else 1.6)
for i, (x, y) in enumerate(CLAMP_TIES): hole(f"H{i+20}", x, y, 1.5, 2.6)
for i, (x, y) in enumerate(MOUNT): hole(f"H{i+30}", x, y, 2.2, 2.2)

def line(x1, y1, x2, y2, layer=pcbnew.Edge_Cuts, w=0.05):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_SEGMENT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(layer); s.SetWidth(FromMM(w)); b.Add(s)
def edge(pts):      # closed outline with rounded corners
    ends = []
    for k, (x, y, r) in enumerate(pts):
        (a, b, _), (c, d, _) = pts[k - 1], pts[(k + 1) % len(pts)]
        u = ((a > x) - (a < x), (b > y) - (b < y)); v = ((c > x) - (c < x), (d > y) - (d < y)); q = r * (1 - math.sqrt(.5))
        p1, p2 = (x + u[0] * r, y + u[1] * r), (x + v[0] * r, y + v[1] * r); ends.append((p1, p2))
        s = pcbnew.PCB_SHAPE(b_, pcbnew.SHAPE_T_ARC); s.SetArcGeometry(mm(*p1), mm(x + (u[0] + v[0]) * q, y + (u[1] + v[1]) * q), mm(*p2)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.05)); b_.Add(s)
    for k in range(len(ends)): line(*ends[k - 1][1], *ends[k][0])
b_ = b; edge(outline())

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
zone((B,), "VPACK", box(X0 + 0.5, Y0 + 0.5, W - 0.5, 7.7), 5, "VPACK 50 A")
# on top, pack positive stays clear of the display board's USB shell and metal posts
zone((F,), "VPACK", [(X0 + 0.5, Y0 + 0.5), (W - 0.5, Y0 + 0.5), (W - 0.5, 3.7), (12.4, 3.7), (12.4, 7.7), (X0 + 0.5, 7.7)], 5, "VPACK 50 A top")
zone((F, B), "LOAD_N", box(19.2, 8.6, W - 0.5, 17.4), 4, "LOAD_N 50 A", clr=0.4)
zone((F, B), "GND", [(X0 + 0.5, Y0 + 0.5), (W - 0.5, Y0 + 0.5), (W - 0.5, 18.2), (WR - 0.5, 18.2), (WR - 0.5, 38.4), (W - 0.5, 38.4), (W - 0.5, H - 0.5), (X0 + 0.5, H - 0.5)], 0, "GND")
for y1, y2 in ((Y0, 18.2), (38.4, H)): zone((F, B), None, box(W - 0.35, y1, WR, y2), 0, "screw head", rule="all")
zone((F,), None, box(15.8, 10.4, 19.2, 17.9), 0, "sense gap", rule="pour")
zone((B,), None, box(-2.7, 22.8, 0.3, 25.8), 0, "antenna hole", rule="all")      # the Ra-02 has a bare antenna hole here underneath
for x, y in TIES: zone((F, B), None, box(x - 1.4, y - (1.5 if y < 10 else 1.2), x + 1.4, y + (1.5 if y < 10 else 1.2)), 0, "cable tie", rule="all")
for x, y in CLAMP_TIES: zone((F, B), None, box(x - 1.1, y - 1.7, x + 1.1, y + 1.65), 0, "cable tie", rule="all")

def rect(x1, y1, x2, y2, netname):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_RECT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(F); s.SetWidth(0); s.SetFilled(True); s.SetNet(b.FindNet(netname)); b.Add(s)
def track(pts, netname, w, l=F):
    for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(b); t.SetStart(mm(x1, y1)); t.SetEnd(mm(x2, y2)); t.SetWidth(FromMM(w)); t.SetLayer(l); t.SetNet(b.FindNet(netname)); b.Add(t)
vias = []
def via(x, y, netname, d=0.6, h=0.3):
    v = pcbnew.PCB_VIA(b); v.SetPosition(mm(x, y)); v.SetWidth(FromMM(d)); v.SetDrill(FromMM(h)); v.SetNet(b.FindNet(netname)); b.Add(v); vias.append((x, y, netname, d / 2))
rect(-3.95, 7.0, -3.5, 42.0, "VPACK"); rect(-3.95, 40.6, 0.3, 42.0, "VPACK"); rect(0.2, 41.2, 2.5, 41.9, "VPACK")
rect(-2.8, 34.4, 0.4, 37.2, "VF"); rect(0.3, 35.5, 1.9, 36.1, "VF")
rect(-2.8, 24.9, 4.7, 26.1, "VIN"); rect(-2.8, 26.0, 0.5, 29.9, "VIN"); rect(0.4, 28.1, 2.6, 28.65, "VIN")
rect(7.7, 23.5, 9.9, 27.35, "SW"); rect(9.8, 26.6, 11.0, 27.35, "SW")
rect(10.9, 19.9, 13.1, 20.5, "5V_BUCK"); rect(11.75, 20.5, 13.0, 23.1, "5V_BUCK"); rect(3.5, 19.0, 6.0, 20.3, "5V_BUCK")
def bare(x1, y1, x2, y2):      # bare copper underneath, for solder or a copper wire above 30 A
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_RECT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(pcbnew.B_Mask); s.SetWidth(0); s.SetFilled(True); b.Add(s)
bare(15.0, 0.3, 18.0, 5.0)
# sense leads leave the shunt between its pads
track([(16.15, 13.3), (16.7, 13.85), (16.7, 15.6)], "S_P", 0.3); track([(18.85, 13.3), (18.3, 13.85), (18.3, 15.6)], "S_N", 0.3)
track([(14.61, 24.84), (17.0, 24.84)], "GND", 0.5)      # display ground pin to the meter's ground
# current sharing between the two copper layers beside the shunt
for j in range(6):
    for x in (11.6, 12.5, 13.4)[:3 if j < 5 else 2]: via(x, 11.35 + j * 0.95, "GND", 0.8, 0.4)
    for x in (21.5,): via(x, 11.35 + j * 0.95, "LOAD_N", 0.8, 0.4)
for dx in (-0.58, 0, 0.58):
    for dy in (-1.2, 0, 1.2): via(5.8 + dx, 29.0 + dy, "GND", 0.6, 0.3)

# --- via from every surface ground pad to the bottom ground pour
pads = [p for f in b.GetFootprints() for p in f.Pads()]
def prect(p):
    q = p.GetBoundingBox(); return ToMM(q.GetLeft()) - OX, ToMM(q.GetTop()) - OY, ToMM(q.GetRight()) - OX, ToMM(q.GetBottom()) - OY
R_ = [(p.GetNetname(), prect(p), p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD) for p in pads]
for s in b.GetDrawings():
    if s.GetClass() == "PCB_SHAPE" and s.GetLayer() == F:
        q = s.GetBoundingBox(); R_.append((s.GetNetname(), (ToMM(q.GetLeft()) - OX, ToMM(q.GetTop()) - OY, ToMM(q.GetRight()) - OX, ToMM(q.GetBottom()) - OY), True))
R_.append(("VPACK", (X0, Y0, W, 7.7), False)); R_.append(("LOAD_N", (19.2, 8.6, W, 17.4), False))
drect = lambda x, y, r: math.hypot(max(r[0] - x, 0, x - r[2]), max(r[1] - y, 0, y - r[3]))
def ok_via(x, y, rad=0.3):
    if not (X0 + rad + 0.45 <= x <= (WR if 18.6 < y < 38 else W) - rad - 0.45 and Y0 + rad + 0.45 <= y <= H - rad - 0.45): return False
    if (-3.1 < x < 0.7 and 22.4 < y < 26.2): return False
    if any(abs(x - u) < 1.8 and abs(y - v) < 1.9 for u, v in TIES): return False
    if any(abs(x - u) < 1.5 and abs(y - v) < 2.1 for u, v in CLAMP_TIES): return False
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
text("PACK +", 5.5, 7.0, K, 1.0); text("PACK -", 5.5, 9.6, K, 1.0); text("MOTOR +", 23.5, 7.0, K, 1.0); text("MOTOR -", 23.5, 9.6, K, 1.0)
text("ON", 10.35, 37.7, T, 0.8); text("OFF", 12.5, 37.7, T, 0.8)
text("LINK=OFF", 32.6, 39.3, K, 0.8)
text("DISPLAY USB THIS SIDE", 23.5, 1.0, T, 0.9); text("Ra-02 on the back", 22.0, 37.7, T, 0.8)
text("NEXT", 38.5, 17.9, T, 0.8); text("SEL", 37.2, 29.7, T, 0.8)
for i, (l, r) in enumerate(zip(("TX", "RX", "BAT", "GND", "11", "10", "9", "8", "7"), ("VBUS", "GND", "3V3", "0", "2", "3", "4", "5", "6"))):
    text(l, 17.0, 17.22 + 2.54 * i, K, 0.8) if i else 0; text(r, 30.0, 17.22 + 2.54 * i, K, 0.8) if i else 0
text("DPV pack", 23.5, 20.2, K, 1); text("sensor rev H", 23.5, 22.0, K, 0.8); text("2027-01", 23.5, 23.6, K, 0.8)
text("100 V, 50 A", 23.5, 25.6, K, 0.8); 
text("CLAMP 3.3 V", 23.5, 38.4, K, 0.8)
for i, s in enumerate("RBYW"): text(s, 26.5 - 2 * i, 37.0, K, 0.9)      # wire colours: red, black, yellow, white
text("FIT ANTENNA", 2.6, 40.7, K, 0.8); text("BEFORE POWER", 2.6, 41.9, K, 0.8)
b.BuildListOfNets(); b.SynchronizeNetsAndNetClasses(True); pcbnew.SaveBoard(out, b)
print("board:", len(b.GetFootprints()), "footprints")
