import pcbnew,json
b=pcbnew.LoadBoard('/tmp/n1r.kicad_pcb');o={}
for f in b.GetFootprints():
    l=f.GetFieldByName("LCSC").GetText() if f.HasField("LCSC") else ""
    if not l: continue
    r=f.GetOrientationDegrees(); f.SetOrientationDegrees(0); c=f.GetPosition()
    o[f.GetReference()]=dict(lcsc=l,rot=r,val=f.GetValue(),pads=[(p.GetNumber(),(p.GetPosition().x-c.x)/1e6,(p.GetPosition().y-c.y)/1e6) for p in f.Pads() if p.GetNumber()])
json.dump(o,open('/tmp/fp.json','w'))
