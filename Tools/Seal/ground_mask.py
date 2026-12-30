"""What people, beasts and carts have done to the ground: one picture over the playable valley (Saved/Blender/Seal/ground_mask.png).
Red = straw lying about, green = trampled earth, blue = under a half: ruts and damp, over a half: watered and green.
  python Tools/Seal/ground_mask.py      (after layout.py)
"""
import json, os, sys
import numpy as np
from PIL import Image
from scipy import ndimage as nd
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import valley_plan as P
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); N = 4096; I = P.INNER; J = json.load(open(ROOT + "/Content/ZS/Seal/valley.json"))
ax = (np.arange(N, dtype=np.float32) + 0.5) / N * 2 * I - I; X, Y = np.meshgrid(ax, ax)      # (a row is y, a column x)
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); rng = np.random.default_rng(5)
def noise(scale, seed, oct_=4):
    out = 0; amp = 1; tot = 0
    for o in range(oct_):
        r = np.random.default_rng(seed + o).random((128, 128)); f = 2 ** o / scale; c = [(Y * f) % 128, (X * f) % 128]; out = out + amp * nd.map_coordinates(r, c, order=1, mode="grid-wrap"); tot += amp; amp *= 0.55
    return (out / tot).astype(np.float32)
n1, n2, n3 = noise(9, 1), noise(3.1, 20), noise(1.1, 40); W = np.zeros_like(X); T = np.zeros_like(X); G = np.zeros_like(X); D = np.zeros_like(X)
def blob(A, x, y, r, k, edge=0.6):      # soft, with a ragged edge; only the pixels near it
    s = r * 1.6; a, b = np.searchsorted(ax, [x - s, x + s]); c, d = np.searchsorted(ax, [y - s, y + s]); q = np.s_[c:d, a:b]; h = np.hypot(X[q] - x, Y[q] - y) + (n2[q] - 0.5) * r * 1.1; A[q] = np.maximum(A[q], k * (1 - ss(r * (1 - edge), r, h)))
def line(A, pts, hw, k, wob=0.8, soft=1.8):
    p = np.array(pts); m = hw * soft + 3; a, b = np.searchsorted(ax, [p[:, 0].min() - m, p[:, 0].max() + m]); c, d = np.searchsorted(ax, [p[:, 1].min() - m, p[:, 1].max() + m]); q = np.s_[c:d, a:b]; h, _ = P.seg_dist(X[q], Y[q], pts, np); h = h + (n2[q] - 0.5) * wob * hw; A[q] = np.maximum(A[q], k * (1 - ss(hw * 0.5, hw * soft, h)))
def smooth(pts, n=3):      # corners cut, as a cart cuts them
    p = [np.array(q, float) for q in pts]
    for _ in range(n): p = [p[0]] + [v for a, b in zip(p, p[1:]) for v in (a * 0.75 + b * 0.25, a * 0.25 + b * 0.75)] + [p[-1]]
    return np.array(p)
def ruts(pts, k, gauge=0.75):
    p = smooth(pts); t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); s = np.stack([-t[:, 1], t[:, 0]], -1)
    for o in (-gauge, gauge): line(D, (p + s * o).tolist(), 0.20, k, 0.6, 1.9)
places = {}
for g in J["inst"]:
    for t in g["t"]: places.setdefault(g["m"].split("SM_")[-1], []).append((t[0] / 100, t[1] / 100, t[3]))
for i, (hw, pts) in enumerate(P.PATHS): line(T, pts, hw * 1.25, 0.95 if 1 < i < 8 else 0.7)
for i, k in ((2, 0.75), (6, 0.8), (8, 0.7), (5, 0.45)): ruts(P.PATHS[i][1], k)
x0, x1, y0, y1 = P.COMPOUND; yard = ss(x0, x0 + 3, X) * ss(-x1, -x1 + 3, -X) * ss(y0, y0 + 3, Y) * ss(-y1, -y1 + 3, -Y); T = np.maximum(T, yard * (0.35 + 0.75 * n1)); ruts([(74, 4), (88, 5), (100, 14), (104, 26), (105, 40)], 0.8); ruts([(74, 4), (86, 8), (87, 16)], 0.6); ruts([(100, 14), (110, 20), (118, 27)], 0.6)
for h in P.HOUSES:
    cx, cy, hx, hy = P.footprint(h); q = np.hypot(np.maximum(np.abs(X - cx) - hx, 0), np.maximum(np.abs(Y - cy) - hy, 0)); T = np.maximum(T, 0.85 * (1 - ss(1.0, 4.5, q + (n2 - 0.5) * 3)))
ex, ey = P.EXTRACT; blob(W, ex, ey, 25, 1.0, 0.75); T = np.maximum(T, 0.8 * (1 - ss(24, 34, np.hypot(X - ex, Y - ey) + (n1 - 0.5) * 16)) * (0.35 + 0.65 * n1))
for a in np.linspace(0, 6.283, 40, endpoint=False): pass
ring = lambda r, x=ex, y=ey: [(x + r * np.cos(a), y + r * np.sin(a)) for a in np.linspace(0, 6.283, 33)]
ruts(ring(9.5), 0.55); ruts(ring(13.0, ex + 1, ey - 1), 0.45); ruts([(40, 150), (44, 158), (43, 170), (45, 184)], 0.7); ruts([(40, 150), (32, 154), (22, 166), (21, 181)], 0.6)      # (oxen and a tractor go round and round on a threshing floor)
for m, r, k in (("hay", 4.5, 1.0), ("goat_pen", 4.0, 0.7), ("threshing", 5.0, 1.0), ("cart", 2.5, 0.6), ("tractor", 3.0, 0.5), ("oven", 2.0, 0.4), ("goat", 1.4, 0.5)):
    for x, y, _ in places.get(m, []): blob(W, x, y, r, k)
for m, r in (("goat_pen", 6.0), ("well", 5.0), ("pump", 4.5), ("stall", 4.0), ("oven", 3.0), ("laundry", 3.0), ("goat", 1.8), ("truck_pickup", 4), ("truck_cargo", 5), ("tractor", 4)):
    for x, y, _ in places.get(m, []): blob(T, x, y, r, 1.0)
for m in ("well", "pump"):
    for x, y, _ in places.get(m, []): blob(D, x + 0.6, y + 0.4, 2.3, 0.9); blob(G, x + 2.6, y + 1.6, 2.6, 0.7)
for x, y, _ in places.get("generator", []) + places.get("tractor", []) + places.get("truck_cargo", []): blob(D, x, y, 1.4, 0.7)      # (oil)
line(G, P.DITCH, 2.6, 0.95, 1.5); line(G, P.GULLY, 3.2, 0.5, 1.8)
for m, p in places.items():
    if m.startswith("tr_bed"):
        for x, y, _ in p: blob(G, x, y, 3.0, 1.0); blob(D, x, y, 2.0, 0.35)
    elif m.startswith("tr_") and m.endswith("_l") or m == "tree_mulberry":
        for x, y, _ in p: blob(G, x, y, 2.9, 0.55); blob(D, x, y, 1.2, 0.25)
G *= 1 - np.clip(T, 0, 1) * 0.6
B = 0.5 + 0.5 * np.clip(G, 0, 1) * (1 - np.clip(D, 0, 1)) - 0.5 * np.clip(D, 0, 1)
im = np.stack([np.clip(W, 0, 1), np.clip(T, 0, 1), B], -1); Image.fromarray((im * 255).astype(np.uint8)).save(ROOT + "/Saved/Blender/Seal/ground_mask.png")
Image.fromarray((np.rot90(im) * 255).astype(np.uint8)).resize((1400, 1400)).save(ROOT + "/Saved/Blender/Valley/ground_mask_look.jpg"); print("ground mask: straw %.3f, trodden %.3f, green %.3f" % (W.mean(), T.mean(), G.mean()))
