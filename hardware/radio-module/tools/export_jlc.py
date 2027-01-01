"""Writes JLC's BOM and placement files from the finished board (run with KiCad's Python).

export_jlc.py radio-module.kicad_pcb outdir
Coordinates are from the board's lower left corner, as in the Gerbers.
"""
import sys, csv, os, pcbnew
b = pcbnew.LoadBoard(sys.argv[1]); out = sys.argv[2]
org = b.GetDesignSettings().GetAuxOrigin()
# JLC's zero-degree position differs from KiCad's for these packages. Found by matching numbered pads
# against JLC/LCSC's own footprint (review/compare_footprints.py).
OFFSET = {"C40571": 270}
rows, bom = [], {}
for f in sorted(b.GetFootprints(), key=lambda f: (f.GetReference()[0], int("".join(filter(str.isdigit, f.GetReference()))))):
    if f.IsExcludedFromBOM() or f.IsDNP(): continue
    l = f.GetFieldByName("LCSC").GetText(); p = f.GetPosition(); t = pcbnew.ToMM
    assert l and f.GetLayer() == pcbnew.F_Cu, f.GetReference()
    rows.append([f.GetReference(), f"{t(p.x - org.x):.3f}mm", f"{t(org.y - p.y):.3f}mm", "Top", int(f.GetOrientationDegrees() + OFFSET.get(l, 0)) % 360])
    bom.setdefault(l, [f.GetValue(), [], str(f.GetFPID().GetLibItemName())])[1].append(f.GetReference())
with open(os.path.join(out, "radio-module-CPL.csv"), "w", newline="") as h:
    w = csv.writer(h); w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"]); w.writerows(rows)
with open(os.path.join(out, "radio-module-BOM.csv"), "w", newline="") as h:
    w = csv.writer(h); w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
    for l, (v, refs, fp) in bom.items(): w.writerow([v, ",".join(refs), fp, l])
print(len(rows), "parts placed,", len(bom), "part types")
