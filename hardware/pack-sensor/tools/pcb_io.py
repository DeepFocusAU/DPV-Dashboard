"""KiCad side of routing (run with KiCad's Python).

pcb_io.py dump in.kicad_pcb out.json          pads, vias, tracks and limits
pcb_io.py load in.kicad_pcb routes.json out.kicad_pcb   add routes, pour ground, fill
"""
import sys, json, pcbnew
from pcbnew import FromMM, ToMM, VECTOR2I
a = sys.argv; b = pcbnew.LoadBoard(a[2])
org = b.GetDesignSettings().GetAuxOrigin()
from design import H, X0, Y0
ox, oy = ToMM(org.x), ToMM(org.y) - H
if a[1] == "dump":
    pads = []
    for f in b.GetFootprints():
        for p in f.Pads():
            q = p.GetBoundingBox()
            pads.append(dict(ref=f.GetReference(), num=p.GetNumber(), net=p.GetNetname(), th=p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH,
                             layers=[l for l, k in enumerate((pcbnew.F_Cu, pcbnew.B_Cu)) if p.IsOnLayer(k)], round=p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE,
                             box=[ToMM(q.GetLeft()) - ox, ToMM(q.GetTop()) - oy, ToMM(q.GetRight()) - ox, ToMM(q.GetBottom()) - oy]))
    for s in b.GetDrawings():      # filled rectangles of power copper count as pads
        if s.GetClass() == "PCB_SHAPE" and s.IsOnCopperLayer():
            q = s.GetBoundingBox(); pads.append(dict(ref="Z", num="", net=s.GetNetname(), th=False, layers=[0], round=False, box=[ToMM(q.GetLeft()) - ox, ToMM(q.GetTop()) - oy, ToMM(q.GetRight()) - ox, ToMM(q.GetBottom()) - oy]))
    for z in b.Zones():
        if not z.GetIsRuleArea() and z.GetNetname() != "GND":
            q = z.GetBoundingBox(); pads.append(dict(ref="Z", num="", net=z.GetNetname(), th=True, layers=[0, 1], round=False, box=[ToMM(q.GetLeft()) - ox, ToMM(q.GetTop()) - oy, ToMM(q.GetRight()) - ox, ToMM(q.GetBottom()) - oy]))
    vias, tracks = [], []
    for t in b.GetTracks():
        s = t.GetStart(); e = t.GetEnd()
        if t.GetClass() == "PCB_VIA": vias.append([ToMM(s.x) - ox, ToMM(s.y) - oy, t.GetNetname()])
        else: tracks.append([ToMM(s.x) - ox, ToMM(s.y) - oy, ToMM(e.x) - ox, ToMM(e.y) - oy, ToMM(t.GetWidth()), t.GetNetname()])
    ko = [[ToMM(z.GetBoundingBox().GetLeft()) - ox, ToMM(z.GetBoundingBox().GetTop()) - oy, ToMM(z.GetBoundingBox().GetRight()) - ox, ToMM(z.GetBoundingBox().GetBottom()) - oy] for z in b.Zones() if z.GetZoneName() in ("screw head", "antenna hole", "cable tie")]
    for f in b.GetFootprints():
        for p in f.Pads():
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH and f.GetReference()[0] != "H":
                q = p.GetBoundingBox(); ko.append([ToMM(q.GetLeft()) - ox - .2, ToMM(q.GetTop()) - oy - .2, ToMM(q.GetRight()) - ox + .2, ToMM(q.GetBottom()) - oy + .2])
    ko.append([1.0 - X0, 8.6 - Y0, 16.0 - X0, 17.4 - Y0])      # keep signal tracks out of the pack negative band
    json.dump(dict(pads=pads, vias=vias, tracks=tracks, keepouts=ko), open(a[3], "w"))
else:
    r = json.load(open(a[3])); mm = lambda x, y: VECTOR2I(FromMM(round(x + ox, 4)), FromMM(round(y + oy, 4)))
    for x1, y1, x2, y2, l, w, n in r["tracks"]:
        t = pcbnew.PCB_TRACK(b); t.SetStart(mm(x1, y1)); t.SetEnd(mm(x2, y2)); t.SetWidth(FromMM(w)); t.SetLayer(pcbnew.B_Cu if l else pcbnew.F_Cu); t.SetNet(b.FindNet(n)); b.Add(t)
    for x, y, n in r["vias"]:
        v = pcbnew.PCB_VIA(b); v.SetPosition(mm(x, y)); v.SetWidth(FromMM(0.6)); v.SetDrill(FromMM(0.3)); v.SetNet(b.FindNet(n)); b.Add(v)
    b.BuildConnectivity(); pcbnew.ZONE_FILLER(b).Fill(b.Zones()); pcbnew.SaveBoard(a[4], b)
