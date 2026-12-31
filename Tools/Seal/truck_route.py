"""Ways a truck can really drive in the valley: the easiest line over the ground (steep, stony and overgrown places cost), smoothed.
Writes Content/ZS/Seal/truck.json: "hold" (up the valley to the far side of the pad), "away" (off down the river track, seen from the ride in).
  <python with numpy, scipy, pillow> Tools/Seal/truck_route.py"""
import json, struct, os, heapq, math
import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter1d, uniform_filter
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); D = os.path.join(ROOT, "Content/ZS/Seal/")
raw = open(D + "valley.hgt", "rb").read(); I, N = struct.unpack("<ii", raw[:8]); H = np.frombuffer(raw, np.float32, N * N, 8).reshape(N, N).astype(float) / 1.0
if abs(H).max() < 500: H = H * 100
cell = 2 * I * 100 / (N - 1); idx = lambda x, y: (int(round((x + I * 100) / cell)), int(round((y + I * 100) / cell)))
V = json.load(open(D + "valley.json"))
def at(x, y, T=False): i, j = idx(x, y); return H[j, i] if ROWS_Y else H[i, j]
# which way round the grid is: the points in valley.json carry their own heights
P = [p for p in V["points"].values() if len(p) >= 3 and abs(p[2]) > 300 and p[2] % 1]; err = []
for r in (True, False):
    ROWS_Y = r; err.append(np.median([abs(at(p[0], p[1]) - p[2]) for p in P]))
ROWS_Y = err[0] < err[1]; print("grid", I, N, "cell", cell, "errors", err)
G = H if ROWS_Y else H.T      # [y, x]
G = uniform_filter(G, 3); gy, gx = np.gradient(G, cell); slope = np.hypot(gx, gy); block = np.zeros_like(G, bool)
for g in V["inst"]:
    n = g["m"].split("/")[-1].lower()
    if not g["c"]: continue      # (nothing you could walk into)
    r = 420 if "h_" in n and "wall" not in n else 300 if any(k in n for k in ("wall", "cliff", "outcrop", "slab", "boulder", "truck", "rock_01")) else 120
    for t in g["t"]:
        big = t[6] if len(t) > 6 else 1
        if "rock" in n and big * r < 45: continue
        if abs(t[0]) > I * 100 or abs(t[1]) > I * 100: continue
        i, j = idx(t[0], t[1]); k = int(round(r * big / cell)); block[max(0, j - k):j + k + 1, max(0, i - k):i + k + 1] = True
free = distance_transform_edt(~block) * cell; cost = 1 + 60 * np.clip(slope - 0.10, 0, None) ** 1.3 + 6 * np.clip(1 - free / 260, 0, 1); cost[slope > 0.55] = 400; cost[block] += 250
def route(a, b):
    a, b = idx(*a), idx(*b); best = {a: 0}; prev = {}; q = [(0, a)]
    while q:
        d, u = heapq.heappop(q)
        if u == b: break
        if d > best[u]: continue
        for dx in (-2, -1, 0, 1, 2):
            for dy in (-2, -1, 0, 1, 2):
                if (dx, dy) == (0, 0): continue
                v = (u[0] + dx, u[1] + dy)
                if not (0 <= v[0] < N and 0 <= v[1] < N): continue
                c = d + math.hypot(dx, dy) * (cost[v[1], v[0]] + cost[u[1], u[0]]) / 2
                if c < best.get(v, 1e18): best[v] = c; prev[v] = u; heapq.heappush(q, (c, v))
    p = [b]
    while p[-1] != a: p.append(prev[p[-1]])
    p = np.array(p[::-1], float) * cell - I * 100; s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; t = np.linspace(0, s[-1], int(s[-1] / 100)); q = np.c_[np.interp(t, s, p[:, 0]), np.interp(t, s, p[:, 1])]
    q = gaussian_filter1d(q, 6, axis=0, mode="nearest"); q = q[::7].tolist() + [q[-1].tolist()]
    e = [(slope[idx(x, y)[1], idx(x, y)[0]], free[idx(x, y)[1], idx(x, y)[0]]) for x, y in q]; print("route %.0f m, steepest %.2f, nearest thing %.0f cm" % (s[-1] / 100, max(k[0] for k in e), min(k[1] for k in e))); return [[round(x), round(y)] for x, y in q]
out = {"hold": route((-4500, 35000), (3000, 22300)), "away": route((-19600, 9000), (-21200, 34500))}
# (it comes from further down the valley, out over the flat ground past the detailed map)
a, b = np.array(out["hold"][0], float), np.array(out["hold"][4], float); d = (a - b) / np.linalg.norm(a - b); out["hold"] = [[round(v) for v in a + d * k] for k in range(12600, 0, -700)] + out["hold"]
json.dump(out, open(D + "truck.json", "w"), separators=(",", ":")); print({k: (len(v), v[0], v[-1]) for k, v in out.items()})
from PIL import Image, ImageDraw
h = (np.clip(255 - slope * 330, 0, 255)).astype(np.uint8); im = Image.fromarray(h).convert("RGB"); px = np.array(im); px[block] = (90, 60, 60); im = Image.fromarray(px); d = ImageDraw.Draw(im)
for v, c in ((out["hold"], (255, 0, 0)), (out["away"], (0, 90, 255))): d.line([idx(*p) for p in v], fill=c, width=3)
im.save(ROOT + "/Saved/Blender/Valley/truck_route.png")
