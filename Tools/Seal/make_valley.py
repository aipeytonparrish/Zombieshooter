"""The valley's ground: mountains worn by running water round a hand-planned floor. Plain Python (numpy, scipy, numba).

  python Tools/Seal/make_valley.py   ->  Saved/Blender/Valley/valley.npz, preview.png and Content/ZS/Seal/valley.h16
"""
import heapq, os, sys, time
import numpy as np, scipy.ndimage as nd
from numba import njit
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import valley_plan as P

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = ROOT + "/Saved/Blender/Valley/"; T0 = time.time()
rng = np.random.default_rng(29)
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def noise(X, Y, scale, seed, octaves=5, gain=0.5, ridged=False):
    """Fractal value noise (smooth), the same field whatever the grid."""
    out = np.zeros_like(X, dtype=np.float64); amp = 1; tot = 0
    for o in range(octaves):
        r = np.random.default_rng(seed * 101 + o).standard_normal((256, 256)); r = nd.gaussian_filter(r, 0.8, mode="wrap"); r /= r.std() * 2.2
        f = 2 ** o / scale
        v = nd.map_coordinates(r, [(X * f + 13.7 * o) % 256, (Y * f + 7.1 * o) % 256], order=3, mode="grid-wrap")
        out += amp * ((1 - 2 * np.abs(v)) if ridged else v); tot += amp; amp *= gain
    return out / tot


@njit(cache=True)
def wear(h, U, fixed, cell, steps, K, m, talus):
    """Running water cuts, the land rises: each step finds every point's way down to the river (filling pits as it goes),
    counts the water, and lowers the bed. Steep slopes fall to their angle of rest."""
    n, k = h.shape; N = n * k; H = h.ravel().copy(); UU = U.ravel(); F = fixed.ravel()
    di = np.array([-1, 1, 0, 0, -1, -1, 1, 1]); dj = np.array([0, 0, -1, 1, -1, 1, -1, 1])
    rec = np.empty(N, np.int64); dist = np.empty(N); area = np.empty(N); W = np.empty(N); order = np.empty(N, np.int64)
    for s in range(steps):
        done = np.zeros(N, np.bool_); heap = [(0.0, 0)]; heap.pop()
        for p in range(N):
            i, j = p // k, p % k
            if F[p] or i == 0 or j == 0 or i == n - 1 or j == k - 1:
                done[p] = True; rec[p] = p; dist[p] = 1.0; W[p] = H[p]; heapq.heappush(heap, (H[p], p))
        c = 0
        while heap:
            z, p = heapq.heappop(heap); order[c] = p; c += 1; i, j = p // k, p % k
            for q in range(8):
                a, b = i + di[q], j + dj[q]
                if a < 0 or b < 0 or a >= n or b >= k: continue
                r = a * k + b
                if done[r]: continue
                done[r] = True; rec[r] = p; dist[r] = cell * (1.41421356 if q > 3 else 1.0); W[r] = max(H[r], z + 0.002); heapq.heappush(heap, (W[r], r))
        for z in range(N):      # the steepest way down, on the filled ground
            p = order[z]
            if rec[p] == p: continue
            i, j = p // k, p % k; best = -1.0
            for q in range(8):
                a, b = i + di[q], j + dj[q]
                if a < 0 or b < 0 or a >= n or b >= k: continue
                d = cell * (1.41421356 if q > 3 else 1.0); r = a * k + b; sl = (W[p] - W[r]) / d
                if sl > best: best = sl; rec[p] = r; dist[p] = d
        area[:] = cell * cell
        for z in range(N - 1, -1, -1):
            p = order[z]
            if rec[p] != p: area[rec[p]] += area[p]
        for z in range(N):
            p = order[z]
            if F[p] or rec[p] == p: continue
            r = rec[p]; f = K * area[p] ** m / dist[p]; H[p] = (H[p] + UU[p] + f * H[r]) / (1 + f)
            top = H[r] + talus * dist[p]
            if H[p] > top: H[p] = top + (H[p] - top) * 0.25
    return H.reshape(n, k), area.reshape(n, k)


def shift(Y):
    """How far the valley has bent aside, up and down stream of the map."""
    return noise(Y * 0, Y, 1100, 3, 2) * 520 * ss(380, 1500, np.abs(Y))


def edges(Y):
    """Where the mountains start, north and south: a bay with the village in it, spurs closing both ends."""
    q = noise(Y * 0, Y, 150, 4, 3) * 26
    n_ = np.interp(Y, [-2900, -1500, -700, -354, -260, -190, -130, -70, 0, 70, 115, 170, 225, 300, 380, 700, 1500, 2900], [-60, -90, -20, 70, 26, 66, 122, 160, 172, 178, 172, 128, 92, 36, 50, 0, -70, -40])
    s_ = np.interp(Y, [-2900, -354, -200, 0, 180, 354, 2900], [-330, -296, -276, -268, -290, -300, -360])
    return n_ + q, s_ + q * 0.6


def floor_height(X, Y):
    """The planned floor of the valley (before pads, paths and walls), and how much of a point belongs to it."""
    x_ = X - shift(Y)
    z = np.interp(x_, [-262, -238, -222, -204, -186, -82, -60, 0, 70, 105, 150, 200], [-6, -10, -9.4, -7.2, -4.4, -0.6, 0, 3.4, 8.4, 10.6, 14.5, 24]) + 0.0075 * Y
    n_, s_ = edges(Y); wob = noise(X, Y, 90, 6, 4) * 18
    return z, ss(-30, 8, n_ - x_ + wob) * ss(-26, 6, x_ - s_ + wob)


RIV = [(-262 + 20, -2900), (-250, -700)] + P.RIVER + [(-256, 700), (-256, 2900)]
def river(X, Y):
    d, _ = P.seg_dist(X - shift(Y), Y, RIV, np); d = d + noise(X, Y, 40, 27, 3) * 7
    return 1 - ss(20, 31, d), -10.4 + noise(X, Y, 18, 28, 4) * 0.55 + 0.02 * d + 0.0075 * Y


def bend(X, Y):
    """The water is worked out on a square grid, which leaves square mountains; so the grid itself is bent."""
    k = ss(300, 700, np.maximum(np.abs(X + 40), np.abs(Y))) * 0.75 + 0.25
    return ((noise(X, Y, 520, 41, 2) * 190 + noise(X, Y, 130, 42, 2) * 38) * k, (noise(X, Y, 520, 43, 2) * 190 + noise(X, Y, 130, 44, 2) * 38) * k)


def unbent(ax):
    U_, V_ = np.meshgrid(ax, ax, indexing="ij"); X, Y = U_, V_
    for _ in range(5):
        dx, dy = bend(X, Y); X, Y = U_ - dx, V_ - dy
    return X, Y


# ---- the mountains: 24 m, then 12, then 6 ----
C = 6; S = P.INNER + 6 * 440 + 6; S = int(round(S / 24) * 24); h = None
for cell, steps in ((24, 170), (12, 26), (6, 7)):
    n = int(2 * S / cell) + 1; ax = np.linspace(-S, S, n); X, Y = unbent(ax); zf, wf = floor_height(X, Y); fixed = wf > 0.5
    away = nd.distance_transform_edt(~fixed) * cell
    if h is None:
        h = zf + away * 0.12 + (noise(X, Y, 620, 11, 5) + 0.5) * 240 * ss(0, 500, away) + noise(X, Y, 130, 12, 4) * 60 * ss(0, 160, away)
    else:
        m_ = h.shape[0]; g = np.linspace(0, m_ - 1, n); gx, gy = np.meshgrid(g, g, indexing="ij"); h = nd.map_coordinates(h, [gx, gy], order=1) + noise(X, Y, cell * 5, 13 + cell, 2) * cell * 0.5
    h = np.where(fixed, zf, h)
    U = (0.35 + 1.15 * ss(0, 1300, away)) * np.clip(0.95 + 1.1 * noise(X, Y, 1000, 8, 3), 0.25, 2) * 5.2
    h, area = wear(h, U * cell / 24, fixed, float(cell), steps, 0.42 * (cell / 24), 0.40, 1.25 + 0.0 * cell); print("  %d m: %.0f..%.0f, %.0f s" % (cell, h.min(), h.max(), time.time() - T0), flush=True)
XX, YY = np.meshgrid(ax, ax, indexing="ij"); dx, dy = bend(XX, YY); h = nd.map_coordinates(h, [(XX + dx + S) / 6, (YY + dy + S) / 6], order=1, mode="nearest"); X, Y = XX, YY
zf, wf = floor_height(X, Y); away = nd.distance_transform_edt(wf < 0.5) * 6
h = nd.gaussian_filter(h, 0.7); h = np.where(h > 620, 620 + (h - 620) * 0.6, h)
# bands of harder rock, and broken ground
band = h / 30.0 + noise(X, Y, 340, 14, 4) * 1.6; ph = band - np.floor(band); step = (ss(0.2, 0.8, ph) - ph) * 30
h = h + step * 0.3 * ss(40, 300, away) * ss(-0.1, 0.4, noise(X, Y, 420, 15, 3)) + noise(X, Y, 210, 16, 4, ridged=True) * 22 * ss(60, 500, away) + noise(X, Y, 70, 17, 4, ridged=True) * 6 * ss(15, 200, away)
# the scree and the fans at the foot of the slopes, and the river
foot = nd.gaussian_filter(h, 4); h = h + (foot - h) * 0.8 * (1 - ss(20, 110, away)) * (1 - wf)
h = h * (1 + 0.75 * ss(250, 1500, away))
# (the last cells before the edge of the map stood up as flat blue towers on the horizon: the ranges run down before it)
h = h * (1 - 0.72 * ss(S - 700, S - 90, np.maximum(np.abs(X), np.abs(Y))))
bed, bz = river(X, Y); h = h * (1 - bed) + bz * bed
OF, OB = wf * (1 - bed * 0), bed
print("mountains %.0f..%.0f m, %.0f s" % (h.min(), h.max(), time.time() - T0))

# ---- the playable ground (1 m) ----
I = P.INNER; a1 = np.arange(-I, I + 1, dtype=np.float64); x, y = np.meshgrid(a1, a1, indexing="ij")
ix, iy = (x + S) / C, (y + S) / C
big = nd.map_coordinates(h, [ix, iy], order=3); lin = nd.map_coordinates(h, [ix, iy], order=1)
f, w = floor_height(x, y); w = nd.gaussian_filter(w, 3)
rock = big + noise(x, y, 34, 21, 5, ridged=True) * 3.2 + noise(x, y, 7, 22, 3) * 0.5
g = f + noise(x, y, 70, 23, 4) * 1.3 + noise(x, y, 11, 24, 3) * 0.16
# the terraces: each a level step a little higher than the last, their edges wandering
fx0, fx1, fy0, fy1 = P.FIELDS
inside = ss(fx0 - 4, fx0 + 3, x) * ss(-(fx1 + 4), -(fx1 - 3), -x) * ss(fy0 - 8, fy0, y) * ss(-(fy1 + 8), -fy1, -y)
u = (x - fx0) / 17.0 + noise(x, y, 120, 25, 3) * 0.55; k = np.floor(u); fr = u - k
lvl = np.interp(fx0 + (k + ss(0.0, 0.055, fr) - 0.5) * 17.0, [-262, -238, -222, -204, -186, -82, -60], [-6, -10, -9.4, -7.2, -4.4, -0.6, 0]) + 0.0075 * y
g = g * (1 - inside) + (lvl + noise(x, y, 5, 26, 2) * 0.05) * inside
terrace = inside * np.exp(-((fr - 0.02) / 0.06) ** 2)
# the dry river: a flat gravel bed between cut banks, and the gully from the mountain
bed, bz = river(x, y); g = g * (1 - bed) + bz * bed
gd, gt = P.seg_dist(x, y, P.GULLY, np); gd = gd + noise(x, y, 14, 29, 3) * 2.4
gz = np.interp(gt, [0, 1], [2.6, 1.2]); cut = 1 - ss(2.2, 7.5, gd); g = g - cut * gz * (1 - bed)
out = rock * (1 - w) + g * w
dd, _ = P.seg_dist(x, y, P.DITCH, np); ditch = 1 - ss(0.7, 2.3, dd + noise(x, y, 9, 45, 2) * 0.5)      # (the farm's irrigation ditch: waist deep, dry)
# paths worn in, a little hollow
path = np.zeros_like(x)
for hw, pts in P.PATHS:
    d, _ = P.seg_dist(x, y, pts, np); d = d + noise(x, y, 6, 31, 2) * 0.5
    path = np.maximum(path, 1 - ss(hw * 0.6, hw * 1.9, d))
sm = nd.gaussian_filter(out, 3.2); out = out + (sm - 0.10 - out) * path * (1 - bed) * (1 - inside * 0.25)
# landing grounds and pads: level
for (cx, cy), r in ((P.LZ, 17), (P.EXTRACT, 26)):
    d = np.hypot(x - cx, y - cy); zc = float(out[(d < r)].mean()); out = out + (zc + noise(x, y, 9, 33, 2) * 0.05 - out) * (1 - ss(r, r + 16, d))
out = out - ditch * 1.05; pads = {}
x0, x1, y0, y1 = P.COMPOUND
def pad(cx, cy, hx, hy, soft, z=None):
    global out
    m = (np.abs(x - cx) < hx) & (np.abs(y - cy) < hy); z = float(np.median(out[m])) if z is None else z
    d = np.maximum(np.maximum(np.abs(x - cx) - hx, np.abs(y - cy) - hy), 0); d = np.hypot(np.maximum(np.abs(x - cx) - hx, 0), np.maximum(np.abs(y - cy) - hy, 0))
    out = out + (z - out) * (1 - ss(0, soft, d)); return z
czz = pad((x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 + 1.5, (y1 - y0) / 2 + 1.5, 14)
for hh in P.HOUSES:
    cx, cy, hx, hy = P.footprint(hh); inc = x0 < cx < x1 and y0 < cy < y1
    pads[hh[0]] = pad(cx, cy, hx + 0.8, hy + 0.8, 1 if inc else 5, czz if inc else None)
# the edge meets the mountains' coarser grid exactly
e = np.maximum(np.abs(x), np.abs(y)); out = out + (lin - out) * ss(I - 26, I - 1, e)
trod = np.zeros_like(x); trod[int(x0 + I):int(x1 + I), int(y0 + I):int(y1 + I)] = 1; trod = nd.gaussian_filter(trod, 2.5)
for hh in P.HOUSES:
    cx, cy, hx, hy = P.footprint(hh); d = np.hypot(np.maximum(np.abs(x - cx) - hx, 0), np.maximum(np.abs(y - cy) - hy, 0)); trod = np.maximum(trod, (1 - ss(1, 7, d)) * 0.8)
for (cx, cy), r in ((P.EXTRACT, 24),):
    trod = np.maximum(trod, 0.5 * (1 - ss(r, r + 8, np.hypot(x - cx, y - cy))))
R = np.clip(np.maximum(path, trod), 0, 1)
G = np.clip(np.maximum(bed, cut * 0.9) + ss(0.1, 0.5, noise(x, y, 45, 35, 4)) * 0.5 * (1 - inside), 0, 1) * (1 - R * 0.7)
plot = noise(np.floor(y / 26 + noise(x, y, 160, 37, 2)) * 37.7, k * 51.3, 11, 38, 1) > -0.25
B = inside * plot * (1 - terrace) * (1 - path) * ss(-0.5, 0.0, noise(x, y, 14, 39, 3) + 0.25)
np.savez_compressed(OUT + "valley.npz", inner=out.astype(np.float32), outer=h.astype(np.float32), rgb=np.stack([R, G, B], -1).astype(np.float32), terrace=terrace.astype(np.float32),
                    outer_area=np.log(area).astype(np.float32), floor=w.astype(np.float32), pads=np.array([(k_, v) for k_, v in pads.items()], dtype=object), outer_floor=OF.astype(np.float32), outer_bed=OB.astype(np.float32), fieldk=k.astype(np.int16), S=S, C=C, compound=czz)
# what the game reads: half size m, cells, then cm in 32-bit floats (row by row along +Y, rows going north)
with open(ROOT + "/Content/ZS/Seal/valley.hgt", "wb") as fh:
    np.array([I, out.shape[0]], np.int32).tofile(fh); (out * 100).astype(np.float32).tofile(fh)
    np.array([S, h.shape[0]], np.int32).tofile(fh); (h[::4, ::4] * 100).astype(np.float32).tofile(fh)
def shade(z, c):
    gx, gy = np.gradient(z, c); nn = np.stack([-gx, -gy, np.ones_like(z)], -1); nn /= np.linalg.norm(nn, axis=-1, keepdims=True); L = np.array([-0.25, 0.8, 0.45]); L /= np.linalg.norm(L); return np.clip(nn @ L, 0, 1)
col = np.array([.62, .52, .38]) * np.ones(out.shape + (3,)); col = col * (1 - B[..., None] * .5) + np.array([.3, .4, .15]) * B[..., None] * .5; col = col * (1 - G[..., None] * .3); col = col + R[..., None] * .15
im = np.clip(col * (0.25 + 1.1 * shade(out, 1.0)[..., None]), 0, 1)
for hh in P.HOUSES:
    cx, cy, hx, hy = P.footprint(hh); im[int(cx - hx + I):int(cx + hx + I), int(cy - hy + I):int(cy + hy + I)] = (0.8, 0.3, 0.1)
Image.fromarray((im[::-1] * 255).astype(np.uint8)).save(OUT + "preview.png")
Image.fromarray((np.clip(shade(h, C) * 1.1, 0, 1)[::-1] * 255).astype(np.uint8)).save(OUT + "preview_far.png")
print("done %.0f s; compound pad %.1f m, LZ %.1f, extraction %.1f" % (time.time() - T0, czz, out[P.LZ[0] + I, P.LZ[1] + I], out[P.EXTRACT[0] + I, P.EXTRACT[1] + I]))
