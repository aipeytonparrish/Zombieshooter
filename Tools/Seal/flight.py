# The helicopter's three flights over the valley, checked against the ground, written to Content/ZS/Seal/flights.json.
#   python Tools/Seal/flight.py [picture.png]      Keys: seconds, metres north, metres east, metres up (None = on the ground), heading (None = the way it flies)
import json, sys, numpy as np
d = open("Content/ZS/Seal/valley.hgt", "rb").read(); I, N = np.frombuffer(d[:8], np.int32); near = np.frombuffer(d[8:8 + 4 * N * N], np.float32).reshape(N, N) / 100; o = 8 + 4 * N * N
S = np.frombuffer(d[o:o + 4], np.int32)[0]; far = np.frombuffer(d[o + 8:], np.float32); M = int(round(len(far) ** .5)); far = far.reshape(M, M) / 100
def bil(g, h, x, y):
    u = (x + h) / (2 * h) * (g.shape[0] - 1); v = (y + h) / (2 * h) * (g.shape[1] - 1); i = int(np.clip(u, 0, g.shape[0] - 2)); j = int(np.clip(v, 0, g.shape[1] - 2)); a, b = np.clip(u - i, 0, 1), np.clip(v - j, 0, 1)
    return (g[i, j] * (1 - a) + g[i + 1, j] * a) * (1 - b) + (g[i, j + 1] * (1 - a) + g[i + 1, j + 1] * a) * b
def ground(x, y): return bil(near, I, x, y) if max(abs(x), abs(y)) < I else bil(far, S, x, y)
LZ = (-226, -34); PZ = (34, 168)
F = {
 "in": [(0, -1690, 1500, 455, None), (4, -1480, 1340, 420, None), (8, -1250, 1160, 318, None), (12, -1000, 970, 215, None), (16, -740, 800, 128, None), (20, -470, 590, 82, None), (24, -300, 350, 52, None),
        (28, -236, 130, 34, 270), (31.5, -227, 12, 17, 270), (34.5, -226, -28, 5.5, 270), (37, *LZ, None, 270)],
 "away": [(0, *LZ, None, 270), (2.2, -226, -35, 4.5, 268), (5, -232, -70, 16, 262), (9, -262, -210, 42, None), (14, -400, -470, 95, None), (20, -760, -760, 190, None), (27, -1250, -1010, 330, None)],
 "pickup": [(0, -330, -1150, 120, None), (6, -300, -780, 95, None), (12, -230, -400, 66, None), (17, -140, -120, 52, None), (21, -40, 70, 46, None), (24.5, 22, 150, 32, 100), (27.5, 34, 167, 19, 165), (30, *PZ, 11.5, 180), (32, *PZ, None, 180)],
 "home": [(0, *PZ, None, 180), (2.5, 33, 168, 13, 182), (5.5, 14, 166, 24, 196), (9.5, -50, 120, 38, None), (14, -120, -60, 48, None), (19, -150, -330, 66, None), (25, -190, -720, 100, None), (32, -300, -1200, 160, None)]}
def sample(keys, t):
    T = [k[0] for k in keys]; P = [np.array(k[1:4], float) for k in keys]; n = len(T)
    i = int(np.clip(np.searchsorted(T, t, "right") - 1, 0, n - 2)); h = T[i + 1] - T[i]; s = np.clip((t - T[i]) / h, 0, 1)
    def tan(k): return (P[k + 1] - P[k - 1]) / (T[k + 1] - T[k - 1]) if 0 < k < n - 1 else (np.zeros(3) if np.linalg.norm(P[k][:2] - P[1 if k == 0 else n - 2][:2]) < 60 else (P[1] - P[0]) / (T[1] - T[0]) if k == 0 else (P[-1] - P[-2]) / (T[-1] - T[-2]))
    a, b = tan(i) * h, tan(i + 1) * h; s2, s3 = s * s, s ** 3
    return (2 * s3 - 3 * s2 + 1) * P[i] + (s3 - 2 * s2 + s) * a + (-2 * s3 + 3 * s2) * P[i + 1] + (s3 - s2) * b
out = {}; tracks = {}
for name, keys in F.items():
    keys = [(k[0], k[1], k[2], float(ground(k[1], k[2])) if k[3] is None else k[3], k[4]) for k in keys]; T1 = keys[-1][0]; ts = np.arange(0, T1, 0.1); tr = np.array([sample(keys, t) for t in ts]); tracks[name] = tr
    clr = np.array([min(p[2] - ground(p[0] + ox, p[1] + oy) for ox in (-9, 0, 9) for oy in (-9, 0, 9)) for p in tr]); sp = np.linalg.norm(np.diff(tr, axis=0), axis=1) / 0.1; ac = np.linalg.norm(np.diff(tr, 2, axis=0), axis=1) / 0.01
    away = np.array([min(np.hypot(p[0] - LZ[0], p[1] - LZ[1]), np.hypot(p[0] - PZ[0], p[1] - PZ[1])) for p in tr]) > 18
    print("%-7s %4.1f s  speed %.0f..%.0f m/s  most pull %.1f m/s2 at %.1f s  least clearance away from the pads %.1f m at %.1f s" % (name, T1, sp.min(), sp.max(), ac.max(), ts[ac.argmax()], clr[away].min(), ts[away][clr[away].argmin()]))
    print("   height over ground every 2 s:", [int(c) for c in clr[::20]]); out[name] = [[round(k[0], 2), k[1] * 100, k[2] * 100, round(k[3] * 100, 1), -999 if k[4] is None else k[4]] for k in keys]
json.dump(out, open("Content/ZS/Seal/flights.json", "w", newline="\n"), indent=1)
if len(sys.argv) > 1:
    import matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
    plt.figure(figsize=(9, 9)); plt.imshow(far, origin="lower", extent=(-S, S, -S, S), cmap="terrain")
    for n, t in tracks.items(): plt.plot(t[:, 1], t[:, 0], label=n)
    plt.xlim(-2000, 2000); plt.ylim(-2200, 1200); plt.legend(); plt.savefig(sys.argv[1], dpi=80)
