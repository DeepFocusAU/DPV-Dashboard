"""Two-layer maze router with negotiated congestion. route.py board.json routes.json
Needs numpy, scipy and numba. Ground is a pour on both layers; bottom tracks cost more so that it stays whole."""
import sys, json, heapq, time, random
import numpy as np
from numba import njit
from scipy.ndimage import distance_transform_edt as edt
from design import WR, X0, H, HV
W = WR - X0
S = 0.1; EDGE = 0.45; VR = 0.3; BOTTOM = 1.5
CLR = 0.205
clr = lambda n, m: 0.61 if (n in HV or m in HV) else 0.31 if "LOAD_N" in (n, m) else CLR
WIDE = {"VIN": .5, "VPACK": .4, "SW": .6, "5V_BUCK": .8, "+5V": .4, "+3V3": .25, "EN": .25, "BST": .4}
width = lambda n: WIDE.get(n, 0.25)
d = json.load(open(sys.argv[1]))
NX, NY = int(round(W / S)) + 1, int(round(H / S)) + 1
X, Y = np.meshgrid(np.arange(NX) * S, np.arange(NY) * S, indexing="ij")
nets = sorted({p["net"] for p in d["pads"] if p["net"] and not p["net"].startswith("unconnected")})

def dbox(b, rnd):
    if rnd:
        cx, cy, r = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2, (b[2] - b[0]) / 2
        return np.maximum(np.hypot(X - cx, Y - cy) - r, 0)
    return np.hypot(np.maximum(np.maximum(b[0] - X, X - b[2]), 0), np.maximum(np.maximum(b[1] - Y, Y - b[3]), 0))
def dseg(x1, y1, x2, y2, w):
    L = (x2 - x1) ** 2 + (y2 - y1) ** 2 or 1e-9
    t = np.clip(((X - x1) * (x2 - x1) + (Y - y1) * (y2 - y1)) / L, 0, 1)
    return np.maximum(np.hypot(X - x1 - t * (x2 - x1), Y - y1 - t * (y2 - y1)) - w / 2, 0)
# exact distance from every grid point to fixed copper, per net and layer
near = {n: [np.full((NX, NY), 9.0), np.full((NX, NY), 9.0)] for n in nets + [""]}
padd = []
for p in d["pads"]:
    n = p["net"] if p["net"] in near else ""
    q = dbox(p["box"], p["round"]); padd.append(q)
    for l in p["layers"]: np.minimum(near[n][l], q, out=near[n][l])
for x, y, n in d["vias"]:
    q = np.maximum(np.hypot(X - x, Y - y) - VR, 0)
    for l in (0, 1): np.minimum(near[n][l], q, out=near[n][l])
for x1, y1, x2, y2, w, n in d["tracks"]: np.minimum(near[n][0], dseg(x1, y1, x2, y2, w), out=near[n][0])
edge = np.minimum(np.minimum(X, W - X), np.minimum(Y, H - Y))
ko = np.full((NX, NY), 9.0)
for k in d["keepouts"]: np.minimum(ko, dbox(k, False), out=ko)
smd_own = np.full((NX, NY), 9.0)
for p, q in zip(d["pads"], padd): np.minimum(smd_own, q, out=smd_own)

tw, vok = {}, {}
for n in nets:
    w = width(n) / 2; o = [np.min([near[m][l] - clr(n, m) for m in near if m != n], axis=0) for l in (0, 1)]
    tw[n] = np.stack([(o[l] >= w) & (edge >= w + EDGE) & (ko >= w + 0.01) for l in (0, 1)])
    v = (o[0] >= VR) & (o[1] >= VR) & (edge >= VR + EDGE) & (ko >= VR + 0.02) & (smd_own >= 0.30)
    for x, y, _ in d["vias"]: v &= np.hypot(X - x, Y - y) >= 0.66
    vok[n] = v
    if n in HV: tw[n][1][:] = False; vok[n][:] = False      # pack voltage stays on the top: the radio sits underneath

@njit(cache=True)
def astar(free, via, cost, src, dst, tx0, tx1, ty0, ty1, viacost):
    NX, NY = via.shape; N = 2 * NX * NY
    g = np.full(N, np.inf); par = np.full(N, -1, np.int64); done = np.zeros(N, np.bool_)
    h = [(0.0, 0)]; h.pop()
    for s in src:
        g[s] = 0.0; r = s % (NX * NY); x = r // NY; y = r % NY
        heapq.heappush(h, (0.0, s))
    dx = (1, -1, 0, 0, 1, 1, -1, -1); dy = (0, 0, 1, -1, 1, -1, 1, -1)
    while h:
        f, c = heapq.heappop(h)
        if done[c]: continue
        done[c] = True
        if dst[c]: 
            out = [c]
            while par[c] >= 0: c = par[c]; out.append(c)
            return out
        l = c // (NX * NY); r = c % (NX * NY); x = r // NY; y = r % NY
        for k in range(8):
            u, v = x + dx[k], y + dy[k]
            if u < 0 or v < 0 or u >= NX or v >= NY or not free[l, u, v]: continue
            m = l * NX * NY + u * NY + v
            if done[m]: continue
            st = 1.0 if k < 4 else 1.41421356
            # discourage kinks
            q = par[c]
            if q >= 0 and q // (NX * NY) == l:
                qr = q % (NX * NY)
                if (x - qr // NY, y - qr % NY) != (dx[k], dy[k]): st += 0.3
            ng = g[c] + st * (1 + cost[l, u, v])
            if ng < g[m]:
                g[m] = ng; par[m] = c
                hx = max(tx0 - u, 0, u - tx1); hy = max(ty0 - v, 0, v - ty1)
                heapq.heappush(h, (ng + max(hx, hy) + 0.414 * min(hx, hy), m))
        if via[x, y]:
            m = (1 - l) * NX * NY + r
            if not done[m] and free[1 - l, x, y]:
                ng = g[c] + viacost * (1 + 0.5 * (cost[0, x, y] + cost[1, x, y]) )
                if ng < g[m]:
                    g[m] = ng; par[m] = c
                    hx = max(tx0 - x, 0, x - tx1); hy = max(ty0 - y, 0, y - ty1)
                    heapq.heappush(h, (ng + max(hx, hy) + 0.414 * min(hx, hy), m))
    return [-1]

def terminals(n):
    """groups of cells already joined; plane nets share one group through their vias"""
    G = []
    plane = np.zeros((2, NX, NY), bool)
    for p, q in zip(d["pads"], padd):
        if p["net"] != n: continue
        m = np.zeros((2, NX, NY), bool); b = p["box"]
        inset = min(0.1, (min(b[2] - b[0], b[3] - b[1])) / 2 - 0.03)
        core = (X >= b[0] + inset) & (X <= b[2] - inset) & (Y >= b[1] + inset) & (Y <= b[3] - inset)
        if p["round"]: core = np.hypot(X - (b[0] + b[2]) / 2, Y - (b[1] + b[3]) / 2) <= (b[2] - b[0]) / 2 - 0.1
        for l in p["layers"]: m[l] = core
        if n == "GND":
            joined = p["th"] or p["ref"] in ("RS1", "Z") or any(q[int(round(x / S)), int(round(y / S))] < 1.95 and nn == n and
                     any(t[5] == n and abs(t[2] - x) < .02 and abs(t[3] - y) < .02 and b[0] <= t[0] <= b[2] and b[1] <= t[1] <= b[3] for t in d["tracks"]) for x, y, nn in d["vias"])
            if not joined and p["ref"] in ("U1",) and p["num"] == "9": joined = True
            if joined: plane |= m; continue
        G.append(m)
    if n == "GND":
        for x, y, nn in d["vias"]:
            if nn == n: plane[:, int(round(x / S)), int(round(y / S))] = True
        G.insert(0, plane)
    return G

T = {n: terminals(n) for n in nets}; todo = [n for n in nets if len(T[n]) > 1]
def span(n):
    c = [np.argwhere(m.any(0)).mean(0) for m in T[n]]; c = np.array(c); return np.ptp(c[:, 0]) + np.ptp(c[:, 1])
rnd = random.Random(sys.argv[4] if len(sys.argv) > 4 else 0); jit = {n: rnd.uniform(.7, 1.3) if len(sys.argv) > 4 else 1 for n in todo}      # another seed gives another layout
todo.sort(key=lambda n: (width(n) < .3, span(n) * jit[n]))
hist = np.zeros((2, NX, NY)); paths = {}
def spread(n):
    """distance to the copper of one routed net on each layer"""
    out = np.full((2, NX, NY), 9.0)
    segs, vs = paths[n]
    for l in (0, 1):
        m = np.ones((NX, NY), bool)
        for c in segs:
            for q in c:
                if q // (NX * NY) == l: m[(q % (NX * NY)) // NY, q % NY] = False
        if not m.all(): out[l] = edt(m) * S - width(n) / 2
        for (x, y) in vs: out[l] = np.minimum(out[l], np.hypot(X - x * S, Y - y * S) - VR)
    return out
D = {}
def route(n, pf):
    w = width(n) / 2; cost = hist.copy(); cost[1] += BOTTOM; vbad = np.zeros((NX, NY), bool)
    cv = np.zeros((2, NX, NY))
    for m in D:
        if m == n: continue
        cost += pf * (D[m] < w + clr(n, m)); cv += pf * (D[m] < VR + clr(n, m))
        for x, y in paths[m][1]: vbad |= np.hypot(X - x * S, Y - y * S) < 0.66
    G = [g & (tw[n] | g) for g in T[n]]; free = tw[n].copy()
    for g in G: free |= g & (np.stack([np.min([near[m][l] - min(clr(n, m), .21) for m in near if m != n], axis=0) >= 0 for l in (0, 1)]))
    tree = G[0]; rest = G[1:]; segs, vs = [], []
    viaok = vok[n] & ~(vbad & (pf > 3))
    while rest:
        dst = np.zeros_like(tree)
        for g in rest: dst |= g
        a = np.argwhere(dst.any(0)); src = np.flatnonzero(tree.ravel())
        c2 = cost + 0.0 
        p = astar(free, viaok, c2 + 0.25 * cv, src, dst.ravel(), a[:, 0].min(), a[:, 0].max(), a[:, 1].min(), a[:, 1].max(), 14.0)
        if p[0] < 0: return None
        segs.append(p); new = np.zeros(2 * NX * NY, bool); new[p] = True; new = new.reshape(tree.shape)
        for u, v in zip(p, p[1:]):
            if u // (NX * NY) != v // (NX * NY):
                r = u % (NX * NY); vs.append((r // NY, r % NY)); new[:, r // NY, r % NY] = True
        hit = [g for g in rest if (g & new).any()]; rest = [g for g in rest if not (g & new).any()]
        tree = tree | new
        for g in hit: tree |= g
    return segs, vs
def conflicts():
    bad = {}
    for i, n in enumerate(todo):
        if n not in paths: bad.setdefault(n, 0); continue
        cells = [[], []]
        for c in paths[n][0]:
            for q in c: cells[q // (NX * NY)].append(q % (NX * NY))
        for m in todo:
            if m == n or m not in D: continue
            for l in (0, 1):
                if cells[l]:
                    q = np.array(cells[l]); k = q[D[m][l].ravel()[q] < width(n) / 2 + clr(n, m) - 1e-6]
                    if len(k): bad[n] = bad.get(n, 0) + len(k); hist[l].ravel()[k] += 0.6
            for x, y in paths[n][1]:
                k = min(D[m][0][x, y], D[m][1][x, y]) < VR + clr(n, m) - 1e-6
                if k: bad[n] = bad.get(n, 0) + 5; hist[:, x, y] += 1.0
    return bad
stuck = 0; last = []; t0 = time.time(); pf = 0.6; order = list(todo); best = None
for it in range(80):
    for n in order:
        paths.pop(n, None); D.pop(n, None)
        r = route(n, pf)
        if r: paths[n] = r; D[n] = spread(n)
    bad = conflicts()
    stuck = stuck + 1 if it and sorted(bad) == last else 0; last = sorted(bad)
    print(it, f"{time.time()-t0:.0f}s", dict(bad), flush=True)
    if not bad or stuck > 12: break
    if best is None or len(bad) < best: best = len(bad)
    order = [n for n in todo if n in bad]; pf = min(pf * 1.5, 40)
    if it % 6 == 5: order = list(todo)
    if time.time() - t0 > float(sys.argv[3] if len(sys.argv) > 3 else 100): break
tracks, vias = [], []
for n, (segs, vs) in paths.items():
    for c in segs:
        pts = [(q // (NX * NY), (q % (NX * NY)) // NY, q % NY) for q in c]
        i = 0
        while i < len(pts) - 1:
            if pts[i][0] != pts[i + 1][0]: i += 1; continue
            dd = (pts[i + 1][1] - pts[i][1], pts[i + 1][2] - pts[i][2]); j = i + 1
            while j < len(pts) - 1 and pts[j + 1][0] == pts[i][0] and (pts[j + 1][1] - pts[j][1], pts[j + 1][2] - pts[j][2]) == dd: j += 1
            tracks.append([pts[i][1] * S, pts[i][2] * S, pts[j][1] * S, pts[j][2] * S, pts[i][0], width(n), n]); i = j
    vias += [[x * S, y * S, n] for x, y in vs]
json.dump(dict(tracks=tracks, vias=vias), open(sys.argv[2], "w"))
print("routed" if not bad else "INCOMPLETE", len(tracks), "segments", len(vias), "vias")
sys.exit(bool(bad))
