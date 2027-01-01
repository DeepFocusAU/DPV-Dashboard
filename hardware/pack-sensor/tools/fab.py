"""JLC parts list and placement file. fab.py board.kicad_pcb outdir (run with KiCad's Python).
Rotation offsets come from comparing each KiCad footprint with LCSC's own (review/compare_footprints.py)."""
import sys, csv, json, pcbnew
from pcbnew import ToMM
b = pcbnew.LoadBoard(sys.argv[1]); out = sys.argv[2]; off = json.load(open("review/jlc-rotation-offsets.json"))
org = b.GetDesignSettings().GetAuxOrigin(); rows, bom = [], {}
for f in sorted(b.GetFootprints(), key=lambda f: (f.GetReference()[0], len(f.GetReference()), f.GetReference())):
    if not f.HasField("LCSC") or not f.GetFieldText("LCSC"): continue
    if f.GetReference() == "U3": continue      # the Ra-02 is bought separately and soldered by hand
    ref, lcsc = f.GetReference(), f.GetFieldText("LCSC")
    bx = [p.GetBoundingBox() for p in f.Pads()]
    x = (min(q.GetLeft() for q in bx) + max(q.GetRight() for q in bx)) / 2; y = (min(q.GetTop() for q in bx) + max(q.GetBottom() for q in bx)) / 2
    rows.append([ref, f"{ToMM(int(x) - org.x):.3f}mm", f"{ToMM(org.y - int(y)):.3f}mm", "Top", round((f.GetOrientationDegrees() + off[lcsc]) % 360)])
    bom.setdefault((lcsc, "Button 10 mm" if lcsc == "C455120" else f.GetValue(), str(f.GetFPID().GetLibItemName())), []).append(ref)
w = csv.writer(open(out + "/placement.csv", "w", newline="")); w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"]); w.writerows(rows)
w = csv.writer(open(out + "/parts.csv", "w", newline="")); w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
for (l, v, fp), refs in bom.items(): w.writerow([v, ",".join(refs), fp, l])
print(len(rows), "parts placed,", len(bom), "part types")
