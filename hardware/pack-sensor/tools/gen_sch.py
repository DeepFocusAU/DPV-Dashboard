"""Writes pack-sensor.kicad_sch from design.py."""
import re, sys, uuid, os
from design import P, FLAGS, TITLES
SYM = "/usr/share/kicad/symbols/"
OUT = sys.argv[1]
NS = uuid.UUID("7a0f8f2f-6f0e-4c7f-9a51-3a5b2f0c1d11")
uid = lambda s: str(uuid.uuid5(NS, s))
G = 1.27

def block(t, i):
    d = 0; q = False; j = i
    while True:
        c = t[j]
        if q:
            if c == "\\": j += 1
            elif c == '"': q = False
        elif c == '"': q = True
        elif c == "(": d += 1
        elif c == ")":
            d -= 1
            if d == 0: return t[i:j + 1]
        j += 1

def raw(lib, name):
    path = os.path.join(OUT, "pack-sensor.kicad_sym") if lib == "pack-sensor" else SYM + lib + ".kicad_sym"
    t = open(path).read()
    i = t.index('(symbol "%s"' % name)
    return block(t, i)

def lib_symbol(libid):
    lib, name = libid.split(":")
    b = raw(lib, name)
    m = re.search(r'\(extends "([^"]+)"\)', b)
    if m:   # flatten: parent graphics, child properties
        parent = m.group(1); pb = raw(lib, parent)
        props = {x: y for x, y in ((re.match(r'\(property "([^"]+)"', block(b, k.start())).group(1), block(b, k.start())) for k in re.finditer(r'\(property ', b))}
        def sub(pb):
            out = pb
            for k in list(re.finditer(r'\(property ', pb))[::-1]:
                blk = block(pb, k.start()); n = re.match(r'\(property "([^"]+)"', blk).group(1)
                if n in props: out = out[:k.start()] + props[n] + out[k.start() + len(blk):]
            return out
        b = sub(pb).replace('(symbol "%s' % parent, '(symbol "%s' % name)
    b = b.replace('(symbol "%s"' % name, '(symbol "%s"' % libid, 1)
    pins = []
    for m in re.finditer(r'\(pin \w+ \w+', b):
        pb = block(b, m.start())
        at = re.search(r'\(at ([-\d.]+) ([-\d.]+) (\d+)\)', pb)
        pins.append((re.search(r'\(number "([^"]*)"', pb).group(1), float(at[1]), float(at[2]), int(at[3])))
    return b, pins

libs, body = {}, []
A = body.append
f = lambda v: ("%.4f" % v).rstrip("0").rstrip(".") if "." in "%.4f" % v else str(v)

def label(net, x, y, ang, key):
    just = {0: "left", 90: "left", 180: "right", 270: "right"}[ang]
    A(f'(global_label "{net}" (shape bidirectional) (at {f(x)} {f(y)} {ang}) (effects (font (size 1 1)) (justify {just})) (uuid "{uid(key)}") '
      f'(property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {f(x)} {f(y)} 0) (effects (font (size 1 1)) (hide yes))))')

def place(ref, libid, fp, val, lcsc, nets, gx, gy, extra=""):
    if libid not in libs: libs[libid] = lib_symbol(libid)
    _, pins = libs[libid]
    X, Y = round(gx * 1.5) * G, round(gy * 1.6) * G
    seen = set()
    ys = [Y - p[2] for p in pins]
    right = max((p[1] for p in pins), default=0)
    small = len(pins) <= 2
    if libid.startswith("Device"): rp, vp = (X + 1.6, Y - 0.9, "left"), (X + 1.6, Y + 0.9, "left")
    elif small: rp, vp = (X + 2, Y - 0.2, "left"), (X + 2, Y + 1.6, "left")
    else: rp, vp = (X + 5.5, min(ys) - 1.6, "left"), (X + 5.5, max(ys) + 1.8, "left")
    hide = "(hide yes)"
    dnp = "yes" if "DNP" in extra else "no"
    is_pwr = ref.startswith("#")
    A(f'(symbol (lib_id "{libid}") (at {f(X)} {f(Y)} 0) (unit 1) (exclude_from_sim no) (in_bom {"no" if is_pwr or not_bom(ref) else "yes"}) (on_board yes) (dnp {dnp}) (uuid "{uid(ref)}") '
      f'(property "Reference" "{ref}" (at {f(rp[0])} {f(rp[1])} 0) (effects (font (size 1.1 1.1)) (justify {rp[2]}) {hide if is_pwr else ""})) '
      f'(property "Value" "{val}" (at {f(vp[0])} {f(vp[1])} 0) (effects (font (size 1 1)) (justify {vp[2]}) {hide if is_pwr else ""})) '
      f'(property "Footprint" "{fp}" (at {f(X)} {f(Y)} 0) (effects (font (size 1 1)) (hide yes))) '
      f'(property "LCSC" "{lcsc}" (at {f(X)} {f(Y)} 0) (effects (font (size 1 1)) (hide yes))) '
      + " ".join(f'(pin "{p[0]}" (uuid "{uid(ref + "p" + p[0])}"))' for p in pins)
      + f' (instances (project "pack-sensor" (path "/{uid("root")}" (reference "{ref}") (unit 1)))))')
    for num, px, py, rot in pins:
        if num not in nets: raise SystemExit(f"{ref} pin {num} has no net")
        x, y = X + px, Y - py
        if (x, y) in seen: 
            continue
        seen.add((x, y))
        net = nets[num]
        if net is None:
            A(f'(no_connect (at {f(x)} {f(y)}) (uuid "{uid(ref + "nc" + num)}"))'); continue
        dx, dy, la = {0: (-1, 0, 180), 180: (1, 0, 0), 90: (0, 1, 270), 270: (0, -1, 90)}[rot]
        x2, y2 = x + dx * 1.27, y + dy * 1.27
        A(f'(wire (pts (xy {f(x)} {f(y)}) (xy {f(x2)} {f(y2)})) (stroke (width 0) (type default)) (uuid "{uid(ref + "w" + num)}"))')
        label(net, x2, y2, la, ref + "l" + num)
    if set(nets) - {p[0] for p in pins}: raise SystemExit(f"{ref}: unknown pins {set(nets) - {p[0] for p in pins}}")

not_bom = lambda ref: ref in ("J1","J2","J3","J4","J5","J7","U3")
for ref, (sym, fp, val, lcsc, nets, sch, pcb) in P.items(): place(ref, sym, fp, val, lcsc, nets, *sch)
for i, (net, (gx, gy)) in enumerate(FLAGS.items()): place(f"#FLG{i+1:02d}", "power:PWR_FLAG", "", "PWR_FLAG", "", {"1": net}, gx, gy)
for t, gx, gy in TITLES:
    A(f'(text "{t}" (exclude_from_sim no) (at {f(round(gx*1.5)*G)} {f(round(gy*1.6)*G)} 0) (effects (font (size 2 2) (bold yes)) (justify left)) (uuid "{uid(t)}"))')

sch = (f'(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0") (uuid "{uid("root")}") (paper "A3") '
       '(title_block (title "DPV pack sensor") (date "2027-01-01") (rev "G") (comment 1 "Pack volts and amps, 0 to 100 V, 50 A. Plugs into a Waveshare ESP32-S3-LCD-1.47B."))\n'
       "(lib_symbols " + "\n".join(b for b, _ in libs.values()) + ")\n" + "\n".join(body)
       + '\n(sheet_instances (path "/" (page "1"))) (embedded_fonts no))\n')
open(os.path.join(OUT, "pack-sensor.kicad_sch"), "w").write(sch)
print("schematic:", len(P), "parts")
