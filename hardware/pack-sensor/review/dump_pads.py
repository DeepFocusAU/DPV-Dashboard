import pcbnew,json,math
b=pcbnew.LoadBoard("pack-sensor.kicad_pcb");o={}
for f in b.GetFootprints():
    if not f.HasField("LCSC") or not f.GetFieldText("LCSC"): continue
    a=f.GetOrientationDegrees(); c=f.GetPosition(); f.SetOrientationDegrees(0); c=f.GetPosition()
    o[f.GetReference()]=dict(lcsc=f.GetFieldText("LCSC"),val=f.GetValue(),pads=[(p.GetNumber(),pcbnew.ToMM(p.GetPosition().x-c.x),pcbnew.ToMM(p.GetPosition().y-c.y)) for p in f.Pads() if p.GetNumber()])
json.dump(o,open("/tmp/fp.json","w"))
