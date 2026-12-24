"""Builds the unrouted board from the schematic's netlist and design.py placement.

usage: gen_pcb.py netlist.net out.kicad_pcb
"""
import sys, re, pcbnew
from pcbnew import FromMM, VECTOR2I
from design import P, W, H
net, out = sys.argv[1:3]
OX, OY = 100.0, 100.0
mm = lambda x, y: VECTOR2I(FromMM(OX + x), FromMM(OY + y))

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

b = pcbnew.NewBoard(out)
b.SetCopperLayerCount(4)
ds = b.GetDesignSettings()
ds.SetBoardThickness(FromMM(1.0))
ds.m_TrackMinWidth = FromMM(0.127); ds.m_ViasMinSize = FromMM(0.45); ds.m_MinThroughDrill = FromMM(0.25)
ds.m_MinClearance = FromMM(0.127); ds.m_CopperEdgeClearance = FromMM(0.3); ds.m_HoleToHoleMin = FromMM(0.25)
ds.m_HoleClearance = FromMM(0.2); ds.m_SolderMaskExpansion = FromMM(0.04)
ds.SetAuxOrigin(mm(0, H))
nc = ds.m_NetSettings.GetDefaultNetclass()
nc.SetClearance(FromMM(0.15)); nc.SetTrackWidth(FromMM(0.16)); nc.SetViaDiameter(FromMM(0.5)); nc.SetViaDrill(FromMM(0.3))
def klass(name, w, nets, clr=0.15):
    k = pcbnew.NETCLASS(name); k.SetClearance(FromMM(clr)); k.SetTrackWidth(FromMM(w)); k.SetViaDiameter(FromMM(0.6)); k.SetViaDrill(FromMM(0.3))
    ds.m_NetSettings.SetNetclass(name, k)
    for n in nets: ds.m_NetSettings.SetNetclassPatternAssignment(n, name)
klass("Power", 0.4, ["CHG_IN", "CHG_5V", "VBAT", "CHG_R"])
klass("Antenna", 0.4, ["TX_OUT1", "TX_OUT2", "TX_ANT1", "TX_ANT2"])

pinnet = {}
for n in alln(get(N, "nets"), "net"):
    name = get(n, "name")[1]
    ni = pcbnew.NETINFO_ITEM(b, name); b.Add(ni)
    for nd in alln(n, "node"): pinnet[(get(nd, "ref")[1], get(nd, "pin")[1])] = ni
io = pcbnew.PCB_IO_KICAD_SEXPR()
for ref, (sym, fp, val, lcsc, nets, sch, (x, y, r)) in P.items():
    c = comps[ref]
    lib, name = get(c, "footprint")[1].split(":")
    path = "dive-module.pretty" if lib == "dive-module" else f"/usr/share/kicad/footprints/{lib}.pretty"
    f = io.FootprintLoad(path, name)
    f.SetFPID(pcbnew.LIB_ID(lib, name)); f.SetReference(ref); f.SetValue(get(c, "value")[1])
    f.SetPath(pcbnew.KIID_PATH("/" + get(c, "tstamps")[1]))
    if lcsc: f.SetField("LCSC", lcsc); f.GetFieldByName("LCSC").SetVisible(False)
    if ref[0] == "J" or ref[:2] == "TP": f.SetExcludedFromBOM(True)
    b.Add(f)
    if ref[:2] == "TP": f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    f.SetPosition(mm(x, y)); f.SetOrientationDegrees(r)
    for p in f.Pads():
        if (ref, p.GetNumber()) in pinnet: p.SetNet(pinnet[(ref, p.GetNumber())])
        elif p.GetNumber(): print("no net", ref, p.GetNumber())
    f.Reference().SetVisible(False); f.Value().SetVisible(False)
    for g in list(f.GraphicalItems()):   # text-free, uncluttered silk
        if g.GetClass() == "PCB_TEXT" : g.SetVisible(False) if hasattr(g, "SetVisible") else None

def line(x1, y1, x2, y2, layer=pcbnew.Edge_Cuts, w=0.05):
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_SEGMENT); s.SetStart(mm(x1, y1)); s.SetEnd(mm(x2, y2)); s.SetLayer(layer); s.SetWidth(FromMM(w)); b.Add(s)
def arc(cx, cy, a):
    import math
    s = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_ARC); pt = lambda d: mm(cx + math.cos(math.radians(d)), cy + math.sin(math.radians(d)))
    s.SetArcGeometry(pt(a), pt(a + 45), pt(a + 90)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(FromMM(0.05)); b.Add(s)
line(1, 0, W - 1, 0); line(W, 1, W, H - 1); line(W - 1, H, 1, H); line(0, H - 1, 0, 1)
arc(1, 1, 180); arc(W - 1, 1, 270); arc(W - 1, H - 1, 0); arc(1, H - 1, 90)

def poly(z, pts):
    o = z.Outline(); o.NewOutline()
    for x, y in pts: v = mm(x, y); o.Append(v.x, v.y)
def keepout(x1, y1, x2, y2):
    z = pcbnew.ZONE(b); z.SetIsRuleArea(True); z.SetDoNotAllowCopperPour(True); z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True)
    z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False); z.SetLayerSet(pcbnew.LSET.AllCuMask(4))
    poly(z, [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]); z.SetZoneName("coil: no copper"); b.Add(z)
def pour(layer, netname, prio=0):
    z = pcbnew.ZONE(b); z.SetLayer(layer); z.SetNet(b.FindNet(netname)); z.SetLocalClearance(FromMM(0.18)); z.SetMinThickness(FromMM(0.2))
    z.SetThermalReliefGap(FromMM(0.2)); z.SetThermalReliefSpokeWidth(FromMM(0.3)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetAssignedPriority(prio); z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    e = 0.35; poly(z, [(e, e), (W - e, e), (W - e, H - e), (e, H - e)]); z.SetZoneName(f"{netname} {pcbnew.LayerName(layer)}"); b.Add(z)
for ref in ("L1", "L2"):
    x, y, r = P[ref][6]
    a, c = (4.0, 1.9) if r % 180 == 0 else (1.9, 4.0)
    keepout(max(x - a, 0.0), max(y - c, 0.0), min(x + a, W), y + c)
b.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER); b.SetLayerType(pcbnew.In2_Cu, pcbnew.LT_POWER)
pour(pcbnew.In1_Cu, "GND"); pour(pcbnew.In2_Cu, "+3V3")

# --- Short stub and via from every ground and 3V3 pad down to its plane
import math
pads = [p for f in b.GetFootprints() for p in f.Pads()]
KO = []
for ref in ("L1", "L2"):
    x, y, r = P[ref][6]; a, c = (4.0, 1.9) if r % 180 == 0 else (1.9, 4.0); KO.append((x - a, y - c, x + a, y + c))
vias = []
def rect(p):
    q = p.GetBoundingBox(); t = pcbnew.ToMM
    return t(q.GetLeft()) - OX, t(q.GetTop()) - OY, t(q.GetRight()) - OX, t(q.GetBottom()) - OY
R_ = {id(p): rect(p) for p in pads}
def drect(x, y, r): return math.hypot(max(r[0] - x, 0, x - r[2]), max(r[1] - y, 0, y - r[3]))
def ok_via(x, y, net, rad=0.25):
    if not (rad + 0.32 <= x <= W - rad - 0.32 and rad + 0.32 <= y <= H - rad - 0.32): return False
    if any(drect(x, y, k) < rad + 0.05 for k in KO): return False
    if any(math.hypot(x - u, y - v) < (0.56 if n == net else 0.66) for u, v, n in vias): return False
    for p in pads:
        d = drect(x, y, R_[id(p)])
        if p.GetNetname() == net:
            if d < 0.30 and p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD: return False     # keep solder out of the hole
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH and d < rad + 0.1: return False
        elif d < rad + 0.16: return False
    return True
def ok_seg(x1, y1, x2, y2, net, own, w):
    n = 12
    for i in range(n + 1):
        x, y = x1 + (x2 - x1) * i / n, y1 + (y2 - y1) * i / n
        if any(p is not own and p.GetNetname() != net and drect(x, y, R_[id(p)]) < w / 2 + 0.155 for p in pads): return False
        if any(nn != net and math.hypot(x - u, y - v) < 0.25 + w / 2 + 0.155 for u, v, nn in vias): return False
    return True
def add_via(x, y, net):
    v = pcbnew.PCB_VIA(b); v.SetPosition(mm(x, y)); v.SetWidth(FromMM(0.5)); v.SetDrill(FromMM(0.3)); v.SetNet(b.FindNet(net)); b.Add(v); vias.append((x, y, net))
def add_trk(x1, y1, x2, y2, net, w):
    t = pcbnew.PCB_TRACK(b); t.SetStart(mm(x1, y1)); t.SetEnd(mm(x2, y2)); t.SetWidth(FromMM(w)); t.SetLayer(pcbnew.F_Cu); t.SetNet(b.FindNet(net)); b.Add(t)
for ref, off in (("U3", 0.45), ("U7", 0.0)):     # vias under the exposed pads
    x, y, _ = P[ref][6]
    for dx, dy in ([(-off, -off), (off, off)] if off else [(0, -0.45), (0, 0.45)]): add_via(x + dx, y + dy, "GND")
missed = []
todo = [p for p in pads if p.GetNetname() in ("GND", "+3V3") and p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD and p.IsOnLayer(pcbnew.F_Cu)]
todo.sort(key=lambda p: min(R_[id(p)][2] - R_[id(p)][0], R_[id(p)][3] - R_[id(p)][1]))
for p in todo:
    net = p.GetNetname(); r = R_[id(p)]; cx, cy = (r[0] + r[2]) / 2, (r[1] + r[3]) / 2
    pw = min(r[2] - r[0], r[3] - r[1])
    if pw > 0.8 and p.GetParentFootprint().GetReference() in ("U3", "U7"): continue
    w = min(0.3, max(0.16, pw)); best = None
    for k in range(6, 40):
        for a in range(0, 360, 15):
            x, y = cx + 0.05 * k * math.cos(math.radians(a)), cy + 0.05 * k * math.sin(math.radians(a))
            if ok_via(x, y, net) and ok_seg(cx, cy, x, y, net, p, w): best = (x, y); break
        if best: break
    if best: add_via(*best, net); add_trk(cx, cy, *best, net, w)
    else: missed.append((p.GetParentFootprint().GetReference(), p.GetNumber(), net))
print("plane vias:", len(vias), "missed:", missed)

def text(s, x, y, layer, size=0.8, rot=0):
    t = pcbnew.PCB_TEXT(b); t.SetText(s); t.SetPosition(mm(x, y)); t.SetLayer(layer); t.SetTextSize(VECTOR2I(FromMM(size), FromMM(size)))
    t.SetTextThickness(FromMM(size * 0.17)); t.SetMirrored(layer == pcbnew.B_SilkS); t.SetTextAngleDegrees(rot); b.Add(t)
B = pcbnew.B_SilkS
for ref in ("J1", "J2", "J3", "J4"): x, y, _ = P[ref][6]; text(P[ref][2], x + 2.4, y, B)
for ref, s in (("J6", "C+"), ("J7", "C-"), ("J8", "B+"), ("J9", "B-"), ("J11", "A2"), ("J10", "A1")): x, y, _ = P[ref][6]; text(s, x, y - 1.75, B, 0.8)
text("UPDI", *[P["TP1"][6][0] - 2.3, P["TP1"][6][1]], B); text("LFZ", P["TP2"][6][0] + 1.8, P["TP2"][6][1], B); text("GND", P["TP3"][6][0] - 2.0, P["TP3"][6][1], B)
text("DPV module A", 10.5, 14.6, B, 0.9)
b.BuildListOfNets(); b.SynchronizeNetsAndNetClasses(True)
pcbnew.SaveBoard(out, b)
print("board:", len(b.GetFootprints()), "footprints")
