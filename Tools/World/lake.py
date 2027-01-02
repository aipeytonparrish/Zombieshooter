"""STILL WATER: the lake, its shore, the forest and the compound, drawn as a plan (metres; x north, y east; the compound's middle is 0, 0; the water is z 0).

    python Tools/World/lake.py      ->  Content/ZS/Seal/lake.json (what stands where, who stands guard), lake.hgt (the ground), Saved/Blender/Lake/lake.npz and plan.png
    then lake_mesh.py in Blender (ground tiles, trees), Tools/Seal/import.sh, Tools/World/import_lake.sh

The lake lies to the south (x below about -92). The wall goes round x -68..60, y -60..60: gate to the road north, a small gate to the pier south, a panel
down in the west (a tree lies on it) and one cut in the east.
"""
import json, math, os, random
import numpy as np
from scipy import ndimage as nd
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/Lake/"; os.makedirs(OUT, exist_ok=True)
ROOMS = json.load(open(ROOT + "/Tools/World/rooms.json")); R = random.Random(1947 % 97)
PR = "/Game/ZS_Imported/Seal/Props/SM_"; AR = "/Game/ZS_Imported/Seal/Arch/SM_"
NEAR, FAR, CELL = 160, 1400, 14; X0, X1, Y0, Y1 = -68, 60, -60, 60; AREA = (-99, -112, 122, 112)
ss = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def noise(x, y, scale, seed, oct_=4):
    out = 0; amp = 1; tot = 0
    for o in range(oct_): r = np.random.default_rng(seed + o).random((128, 128)) - .5; f = 2 ** o / scale; out = out + amp * nd.map_coordinates(r, [(y * f) % 128, (x * f) % 128], order=1, mode="grid-wrap"); tot += amp; amp *= .5
    return out / tot


shore = lambda y: -92 + 4.5 * np.sin(y / 27.0 + .6) + 2.0 * np.sin(y / 11.0 + 2) + np.where(np.abs(y) > 90, (np.abs(y) - 90) * .05, 0)


def height(x, y):
    d = x - shore(y) + noise(x, y, 9, 3) * 1.2
    far_shore = np.hypot(x + 620, (y - 60) * .62) - 560      # (the lake: an oval a kilometre long; d: how far up from its edge)
    d = np.where(np.abs(y) < 260, np.where(x > -300, d, far_shore), far_shore); d = np.where((x > -300) & (np.abs(y) >= 260), np.maximum(far_shore, np.minimum(d, far_shore)), d)
    under = np.maximum(d * .17, -7.0); z = np.where(d < 0, under, 2.0 * ss(0, 17, d)); out = np.hypot(np.maximum(np.maximum(X0 - x, x - X1), 0), np.maximum(np.maximum(Y0 - y, y - Y1), 0))
    wild = ss(3, 22, out) * ss(6, 26, d); z = z + wild * (noise(x, y, 34, 11) * 3.4 + noise(x, y, 9, 17, 3) * .7) + ss(30, 260, out) * ss(10, 120, d) * (9 + 16 * (noise(x, y, 180, 23) + .35)) + ss(260, 1100, out) * ss(0, 200, d) * (40 + 90 * (noise(x, y, 420, 29) + .3))
    road = np.where(x > X1 - 4, np.abs(y - 10 - 5 * np.sin(np.maximum(x - X1, 0) / 40.0)), 99); base = 2.0 + np.maximum(x - X1, 0) * .018; z = z + (base - z) * (1 - ss(4.5, 13, road)); return z, d, out, road


ax = np.arange(-NEAR, NEAR + 1, dtype=float); X, Y = np.meshgrid(ax, ax, indexing="ij"); Z, DS, OUTD, ROAD = height(X, Y)
fx = np.arange(-FAR, FAR + 1, CELL, dtype=float); FX, FY = np.meshgrid(fx, fx, indexing="ij"); FZ, FD, _, _ = height(FX, FY)
def H(x, y): return float(nd.map_coordinates(Z, [[x + NEAR], [y + NEAR]], order=1, mode="nearest")[0])

# ---- what stands where ----
inst = {}; posts = []; patrols = []; lamps = []; rooms = []; ramps = []; slabs = []; points = {}; ammo = []; taken = []; trodden = []
def put(m, x, y, yaw=0.0, dz=0.0, s=1.0, solid=True, shadow=True, cull=0, mats=None, z=None, pitch=0.0, roll=0.0, clear=0.0, size=None):
    k = (m, solid, shadow, cull, json.dumps(mats or {}, sort_keys=True)); zz = (H(x, y) if z is None else z) + dz
    inst.setdefault(k, []).append([round(x * 100, 1), round(y * 100, 1), round(zz * 100, 1), round(yaw % 360, 1), round(pitch, 2), round(roll, 2)] + [round(v, 4) for v in (size or (s, s, s))])
    if clear: taken.append((x, y, clear))
def pr(n, x, y, face=90, **k): put(PR + "lk_" + n, x, y, face - 90, **k)      # (a Meshy piece with yaw 0 looks east)
def turn(x, y, a): c, s_ = math.cos(math.radians(a)), math.sin(math.radians(a)); return x * c - y * s_, x * s_ + y * c
def house(n, x, y, yaw):
    """One of our own, with its rooms, stairs and floors; gives back a way to say a place inside it."""
    z = H(x, y); put(AR + n, x, y, yaw, z=z, clear=17); q = ROOMS[n]; w = lambda a, b: (x + turn(a, b, yaw)[0], y + turn(a, b, yaw)[1])
    for a, b, c, d, zz, nm in q["rooms"]:
        g = w((a + c) / 2, (b + d) / 2); sw = abs(math.sin(math.radians(yaw))) > .7; L, W = (abs(d - b), abs(c - a)) if sw else (abs(c - a), abs(d - b)); rooms.append([n, nm, round(g[0], 2), round(g[1], 2), round(z + zz, 2), round(L, 2), round(W, 2)])
        for k in range(1 if max(L, W) < 9 else 3 if max(L, W) < 21 else 4):      # the bulbs
            m = 1 if max(L, W) < 9 else 3 if max(L, W) < 21 else 4; f = (k + .5) / m - .5; u = ((a + c) / 2 + (c - a) * f, (b + d) / 2) if abs(c - a) > abs(d - b) else ((a + c) / 2, (b + d) / 2 + (d - b) * f); g2 = w(*u)
            if not nm.startswith("wash"): lamps.append([round(g2[0] * 100), round(g2[1] * 100), round((z + zz + 2.55) * 100), 0, 1])
    for a, b, c, d, e, f, wd in q["ramps"]: g, h = w(a, b), w(d, e); ramps.append([round(v * 100, 1) for v in (g[0], g[1], z + c, h[0], h[1], z + f, wd)])
    return w, z
def man(x, y, face, kind="", gun="ak", z=None, body=None): posts.append(dict(p=[round(v * 100, 1) for v in (x, y, (H(x, y) if z is None else z) + .3)], yaw=face, kind=kind, gun=gun, body=R.randrange(8) if body is None else body))
def walk(men, *pts): patrols.append(dict(men=men, pts=[[round(a * 100), round(b * 100), round((H(a, b) + .3) * 100)] for a, b in pts]))
def lamp(x, y, face, kind=0): pr("lamp", x, y, face, clear=1.2); lamps.append([round(x * 100), round(y * 100), round((H(x, y) + 6.55) * 100), face, kind])

P = 3.3      # the wall, panel by panel
def side(a, b, fixed, along, holes):
    n = round((b - a) / P); w = (b - a) / n
    for i in range(n):
        m = a + (i + .5) * w
        if any(abs(m - c) < hw for c, hw in holes): continue
        pr("fence", *((m, fixed) if along == "x" else (fixed, m)), 90 if along == "x" else 0, size=(w / P, 1, 1), dz=-.08, clear=1.5)
side(X0, X1, Y0, "x", [(14, 1.8)]); side(X0, X1, Y1, "x", [(-30, 1.8)]); side(Y0, Y1, X0, "y", [(-8, 2.6)]); side(Y0, Y1, X1, "y", [(10, 4.0)])
pr("fence", 15.5, -57.8, 90, roll=84, dz=.25); pr("fallentree", 14.5, -63.5, 20, clear=4); pr("wire", -33.5, 62.5, 90, solid=False); pr("wire", 19, -62.5, 90, solid=False)
for gx, gy, f in ((60.2, 6.3, 25), (60.2, 13.7, 155)): pass
put(PR + "lk_gate", 62.0, 15.6, 8, clear=4)      # (the gate stands open, both leaves swung along the road)

hq, hz = house("lk_hq", -2, -26, 0); bk, bz = house("lk_barrack", -36, 40, 0); rd, rz = house("lk_radio", 46, -16, 90)
pr("barracks", -40, -40, 90, clear=19); pr("barracks", 2, 46, 270, clear=19); pr("garage", 35, 46, 270, clear=13); pr("boiler", 36, -46, 90, clear=11); pr("dacha", 24, -24, 90, clear=9); pr("radar", 52, -32, 0, clear=5); pr("watertower", 20, -50, 0, clear=5)
pr("substation", -14, -54, 90, clear=3.5); pr("generator", 10, -35, 0, clear=2.5); pr("fueltank", 52, 34, 0, clear=4); pr("boathouse", -91, 15, 90, z=-.55, clear=9); pr("booth", 55.5, 16.5, 180, clear=3)
for x, y, f in ((-61, -53, 225), (-61, 53, 135), (53, -53, 315), (53, 53, 45)):
    pr("watchtower", x, y, f, clear=4); u = (math.cos(math.radians(f)), math.sin(math.radians(f))); man(x + u[0] * 1.15, y + u[1] * 1.15, f, "l", "svd" if x < 0 else "pkm", z=H(x, y) + 7.1); lamps.append([round((x + u[0] * 2.9) * 100), round((y + u[1] * 2.9) * 100), round((H(x, y) + 8.3) * 100), f, 2])
for k in range(4): pr("pier", -90.5 - k * 4.1, -8, 90, z=-.95)
slabs.append([round(v * 100, 1) for v in (-105.5, -9.6, -87.5, -6.4, .72)]); ramps.append([round(v * 100, 1) for v in (-85.6, -8, .5, -88.6, -8, .78, 3.0)])
pr("patrolboat", -101, -3.2, 180, z=-.75); pr("rowboat", -86, -24, 30, clear=3); pr("rowboat", -85, 31, 200, clear=3); pr("crates", -84, 4, 20, clear=1.5); pr("logs", -80, 26, 10, clear=3)
pr("apc", 42, 1, 180, clear=5); pr("truck", 22, 30, 180, clear=5); pr("truck", 29, 31, 184, clear=5); pr("truck", -12, 34, 90, clear=5); pr("jeep", -8, -15, 90, clear=3); pr("jeep", 30, -13, 0, clear=3); pr("jeep", 50, 24, 200, clear=3)
pr("tent", -24, 20, 0, clear=5); pr("tent", -32, 20, 0, clear=5); pr("tent", -40, 20, 0, clear=5)
for x, y in ((-22, 9), (38, 12), (-62, -3), (8, 14), (53, 8), (-78, 9), (-4, 30)): pr("firebarrel", x, y, clear=1); lamps.append([round(x * 100), round(y * 100), round((H(x, y) + 1.1) * 100), 0, 3])
for x, y, f in ((70, 5, 90), (74, 15, 90), (80, 5, 90)): pr("block", x, y, f, clear=2)
for x, y in ((66, 3), (66, 17), (-71, -13), (-71, -3)): pr("hedgehog", x, y, R.uniform(0, 360), clear=1.5)
for x, y, f in ((14, -14, 70), (16, -14.5, 80), (-16, 30, 10), (40, 32, 0), (41.5, 33, 20), (-54, 30, 90), (-20, -20, 0), (44, -6, 0), (-56, -20, 90), (-55, -16, 70), (4, 20, 15), (34, 20, 45)): pr("crates", x, y, f, clear=1.2)
for x, y, f in ((58.4, 4.5, 180), (-20, -8.5, 90), (15, -19, 90)): pr("board", x, y, f, clear=1)
for x, y, f in ((58.8, 20, 180), (9, -26 + 4, 0), (-66.5, -12, 0), (48, -11.5, 90)): pr("alarm", x, y, f, dz=1.6, solid=False)
for x, y, f in ((28, 4, 270), (4, 4, 270), (-20, 4, 270), (-46, -2, 270), (50, 20, 180), (16, 24, 180), (-10, -34, 90), (-56, 30, 0), (30, -36, 90), (-58, -28, 0), (38, 26, 90), (-74, -5, 180)): lamp(x, y, f)
# the rooms
def inn(w, z, n, x, y, f=90, zz=.06, solid=True, **k): g = w(x, y); pr(n, g[0], g[1], f, z=z + zz, solid=solid, **k)
U = 3.25
for n, x, y, f, zz in (("desk", -6.5, -3.4, 270, U), ("board", -9.3, -3.2, 0, U), ("locker", -4.2, -5.3, 90, U), ("maptable", 0, -3.6, 90, U), ("radioset", 5.0, -5.2, 90, U), ("desk", 7.5, -3, 180, U), ("stove", -9.0, 5.0, 0, U), ("desk", -6.3, 3.6, 270, U), ("locker", 0, 5.3, 270, U), ("messtable", -.6, 3.0, 90, U),
                       ("desk", -7, -3.8, 270, .06), ("locker", -9.2, -5, 0, .06), ("maptable", 0, -3.8, 90, .06), ("messtable", 6.4, -3.6, 0, .06), ("stove", 9.1, -5.1, 180, .06), ("desk", -6.5, 4, 270, .06), ("crates", .5, 4.8, 270, .06), ("locker", -2.4, 5.2, 270, .06)): inn(hq, hz, n, x, y, f, zz)
for k in range(5):
    for sg in (-1, 1): inn(bk, bz, "bunk", -10.6 + k * 2.9, sg * 3.3, 0 if k % 2 else 180)
inn(bk, bz, "messtable", 4.6, 2.2, 0); inn(bk, bz, "stove", 5.7, -3.9, 90); inn(bk, bz, "desk", 10.4, -2.2, 180); inn(bk, bz, "locker", 7.3, -4.2, 90); inn(bk, bz, "locker", 11.9, 3.9, 270)
inn(rd, rz, "radioset", -2.2, -2.6, 90); inn(rd, rz, "radioset", -.6, -2.6, 90); inn(rd, rz, "desk", 3.0, -2.2, 90); inn(rd, rz, "stove", -3.6, 2.5, 270); inn(rd, rz, "locker", 3.7, 2.6, 270)

# ---- who ----   (kinds: l a lookout in a tower, i indoors, h holds his post)
for x, y, f, kd, g in ((61.5, 5.6, 0, "h", "ak"), (62, 14, 10, "h", "ak"), (54, 12, 0, "", "ak"), (40, 6, 20, "", "pkm"), (-69.5, -10.6, 180, "h", "ak"), (-62, -1.4, 200, "", "ak"), (-86.5, -5.6, 180, "", "ak"), (-95, -7.6, 190, "h", "ak"), (-83.5, 15, 180, "", "ak"),
                       (-13.5, -26, 180, "h", "ak"), (9.8, -24, 20, "", "ak"), (24, -14.4, 90, "", "ak"), (-50, 40, 180, "", "ak"), (32, 36, 270, "", "ak"), (24, 35, 250, "", "ak"), (8, 15.4, 250, "", "ak"), (9.4, 13.4, 160, "", "ak"), (-23.3, 8, 40, "", "ak"), (46, -10.6, 90, "h", "ak"), (28, -44, 180, "", "ak"), (-18, -52, 60, "", "ak")): man(x, y, f, kd, g)
def inm(w, z, x, y, f, zz=.06, kd="i"): g = w(x, y); man(g[0], g[1], f, kd, z=z + zz)
inm(hq, hz, -8.6, 0, 0); inm(hq, hz, 0, -2.2, 270); inm(hq, hz, 6.2, -2.3, 200); inm(hq, hz, 0, .3, 180, U); inm(hq, hz, -3.9, -2.2, 180, U, "ih"); inm(hq, hz, 4.4, -2.4, 300, U)
inm(bk, bz, -5, 0, 180); inm(bk, bz, 3.6, 1.2, 90); inm(bk, bz, 5.4, 0, 180, kd="ih"); inm(rd, rz, -1.4, -1.2, 270); inm(rd, rz, -2.6, 1.6, 180)
walk(2, (-64, -48), (-64, -14), (-64, 46), (-50, 52), (-64, 46), (-64, -14)); walk(2, (-22, 2), (20, 2), (36, 16), (16, 22), (-12, 16)); walk(2, (56, -46), (56, -6), (56, 46), (56, -6)); walk(2, (-20, -12), (-24, -48), (14, -44), (14, -12))
walk(2, (-16, 26), (-18, 54), (22, 55), (20, 24)); walk(2, (-80, -60), (-79, -20), (-79, 40), (-80, 74), (-79, 40), (-79, -20)); walk(2, (68, -40), (70, 2), (69, 46), (40, 68), (69, 46), (70, 2)); walk(1, (24, -72), (-24, -70), (-60, -72), (-24, -70)); walk(1, (-50, 68), (-10, 70), (24, 68), (-10, 70)); walk(1, (36, -34), (42, -6), (18, -12), (16, -36))

# ---- where the man may be, where they come ashore, where they leave ----
def pt(n, x, y, f=0, z=None): points[n] = [round(x * 100), round(y * 100), round(((H(x, y) if z is None else z)) * 100), f]
def ins(n, w, z, x, y, f, zz): g = w(x, y); pt(n, g[0], g[1], f, z + zz)
ins("chief0", hq, hz, -6.5, -2.3, 20, U); ins("chief1", bk, bz, 9.4, -1.4, 180, .06); ins("chief2", rd, rz, 2.4, -.4, 180, .06); pt("chief3", 33, 29, 250); pt("chief4", 24, -15.4, 90)
for n, (x, y, r) in enumerate(((-2, -26, 11), (-36, 40, 12), (46, -16, 7), (32, 30, 9), (24, -20, 9))): points["where%d" % n] = [x * 100, y * 100, 350, r]
sh = lambda y, d: float(shore(np.array(float(y)))) + d
pt("start", sh(-82, -3.5), -82, 0); pt("out0", sh(-82, -2.5), -82); pt("out1", -97, -8, 180, .78); pt("out2", sh(84, -2.5), 84); pt("drop", -330, -60, 20, 0); pt("gate", 120, 10 + 5 * math.sin(60 / 40), 180); pt("park", 46, 8, 180); pt("power", -14, -52.3); pt("lz", -330, -60)
waves = [dict(p=[11600, 1300, 300], n=6)]
for x, y in ((-20, -18.4), (15, -12.5), (-52, 31), (42, 31.4)): ammo.append([x * 100, y * 100, round(H(x, y) * 100 + 5)])

# ---- the forest: thick outside the wall, a cleared strip round it; rocks; a few birches by the water ----
road_y = lambda x: 10 + 5 * math.sin(max(x - X1, 0) / 40.0); trees = []
def free(x, y, r): return all((x - a) ** 2 + (y - b) ** 2 > (r + c) ** 2 for a, b, c in taken)
walked = [(a[0] / 100, a[1] / 100) for p_ in patrols for q0, q1 in zip(p_["pts"], p_["pts"][1:]) for a in [[q0[0] + (q1[0] - q0[0]) * k / 12, q0[1] + (q1[1] - q0[1]) * k / 12] for k in range(13)]]; WK = np.array(walked)
cellmap = {}
def near_tree(x, y, r): return any((x - a) ** 2 + (y - b) ** 2 < (r + c) ** 2 for i in range(-1, 2) for j in range(-1, 2) for a, b, c in cellmap.get((int(x // 6) + i, int(y // 6) + j), []))
def tree(x, y, kind, s, r): cellmap.setdefault((int(x // 6), int(y // 6)), []).append((x, y, r)); yaw = R.uniform(0, 360); z = H(x, y) - .12; put(AR + "tr_" + kind, x, y, yaw, z=z, s=s); put(AR + "tr_" + kind + "_l", x, y, yaw, z=z, s=s, solid=False)
dens = lambda x, y: float(noise(np.array([x]), np.array([y]), 42, 61, 3)[0])
n = 0
for _ in range(60000):
    x, y = R.uniform(-94, 158), R.uniform(-158, 158); d = x - float(shore(np.array(y)))
    o = math.hypot(max(X0 - x, x - X1, 0), max(Y0 - y, y - Y1, 0))
    if o < (6.5 if x > -66 else 9) or d < 4 or abs(y - road_y(x)) < 6 and x > X1 or (-14 < y + 8 < 14 or abs(y - 15) < 9) and x < X0: continue
    k = dens(x, y); p = (.5 + k * 2.2) * (1 if o > 14 else .5)
    if R.random() > p or np.min((WK[:, 0] - x) ** 2 + (WK[:, 1] - y) ** 2) < 3.2: continue
    birch = R.random() < (.45 if d < 22 else .10); r = .95 if not birch else .8
    if near_tree(x, y, r) or not free(x, y, 1): continue
    tree(x, y, R.choice(("birch_a", "birch_b")) if birch else R.choice(("spruce_a", "spruce_a", "spruce_b", "spruce_c", "spruce_d")), R.uniform(.8, 1.18), r); n += 1
    if n >= 1750: break
for _ in range(260):
    x, y = R.uniform(-96, 150), R.uniform(-150, 150); o = math.hypot(max(X0 - x, x - X1, 0), max(Y0 - y, y - Y1, 0))
    if o < 5 or abs(y - road_y(x)) < 5 and x > X1 or not free(x, y, 1.5) or near_tree(x, y, 1.2) or np.min((WK[:, 0] - x) ** 2 + (WK[:, 1] - y) ** 2) < 4: continue
    put(PR + R.choice(("rock_boulder", "rock_01")), x, y, R.uniform(0, 360), dz=-.25, s=R.uniform(.25, .75), mats={"0": "/Game/ZS_Imported/Seal/Lake/MI_lake_rock"}); taken.append((x, y, 1))
for _ in range(2600):      # fern and grass, outside the wall and along its foot
    x, y = R.uniform(-94, 125), R.uniform(-118, 118); o = math.hypot(max(X0 - x, x - X1, 0), max(Y0 - y, y - Y1, 0))
    if o < .8 or abs(y - road_y(x)) < 4 and x > X1 or x < float(shore(np.array(y))) + 1.5: continue
    put(AR + "pl_" + R.choice(("fern_a", "fern_b", "sedge")), x, y, R.uniform(0, 360), dz=-.04, s=R.uniform(.7, 1.3), solid=False, shadow=False, cull=5500)

# ---- what the ground is: red = trodden mud, green = grass, blue = asphalt; else the forest's floor ----
inside = (X > X0) & (X < X1) & (Y > Y0) & (Y < Y1); n1 = noise(X, Y, 11, 71, 4); blue = 1 - ss(3.0, 3.5, ROAD)
def strip(ax_, ay, bx, by, w): t = np.clip(((X - ax_) * (bx - ax_) + (Y - ay) * (by - ay)) / ((bx - ax_) ** 2 + (by - ay) ** 2), 0, 1); return np.hypot(X - ax_ - t * (bx - ax_), Y - ay - t * (by - ay)) - w
yard = np.minimum.reduce([strip(60, 10, -18, 6, 3.4), strip(20, 24, 42, 30, 9), strip(-4, 2, 34, 4, 7), strip(-4, 4, -2, -12, 3)]); blue = np.maximum(blue, (1 - ss(-.3, .3, yard + n1 * 1.2)) * inside)
red = np.maximum((1 - ss(-.5, 2.5, strip(-18, 4, -88, -8, 1.8) + n1 * 3)), inside * ss(-.12, .3, n1 + .12) * .9); red = np.maximum(red, 1 - ss(0, 5, DS + n1 * 5)); red = np.maximum(red, (1 - ss(0, 2.2, ROAD - 3.6)))
for a, b in zip(walked, walked): red[max(0, int(a[0]) + NEAR - 1):int(a[0]) + NEAR + 2, max(0, int(a[1]) + NEAR - 1):int(a[1]) + NEAR + 2] = np.maximum(red[max(0, int(a[0]) + NEAR - 1):int(a[0]) + NEAR + 2, max(0, int(a[1]) + NEAR - 1):int(a[1]) + NEAR + 2], .55)
red = nd.gaussian_filter(red, .8); green = np.clip(inside * .9 + ss(0, 6, OUTD) * (1 - ss(6, 15, OUTD)) + ss(.12, .3, noise(X, Y, 30, 81)), 0, 1); W = np.stack([red, green, blue, np.ones_like(red)], -1).clip(0, 1)
np.savez_compressed(OUT + "lake.npz", Z=Z.astype(np.float32), W=W.astype(np.float32), FZ=FZ.astype(np.float32), near=NEAR, far=FAR, cell=CELL)
with open(ROOT + "/Content/ZS/Seal/lake.hgt", "wb") as f: np.array([NEAR, Z.shape[0]], np.int32).tofile(f); (Z * 100).astype(np.float32).tofile(f); np.array([FAR, FZ.shape[0]], np.int32).tofile(f); (FZ * 100).astype(np.float32).tofile(f)
ground = [dict(m="/Game/ZS_Imported/Seal/Lake/SM_Near_%d_%d" % (a, b), c=1) for a in range(4) for b in range(4)] + [dict(m="/Game/ZS_Imported/Seal/Lake/SM_Far", c=0)]
J = dict(points=points, posts=posts, patrols=patrols, civs=[], ammo=ammo, loot=[], waves=waves, lights=[], lamps=lamps, rooms=rooms, ramps=ramps, slabs=[], decks=slabs, area=[v * 100 for v in AREA], heights="lake.hgt", ground=dict(tiles=ground, mat="/Game/ZS_Imported/Seal/Lake/MI_LakeGround"),
         water=dict(z=0, half=150000, mat="/Game/ZS/Materials/M_ZS_LakeWater"), inst=[dict(m=k[0], c=int(k[1]), sh=int(k[2]), cull=k[3], mats=json.loads(k[4]), t=v) for k, v in inst.items()])
json.dump(J, open(ROOT + "/Content/ZS/Seal/lake.json", "w"), separators=(",", ":"))
from PIL import Image, ImageDraw
im = np.stack([.16 + W[..., 0] * .22 + W[..., 2] * .2, .22 + W[..., 1] * .16 + W[..., 2] * .18, .14 + W[..., 2] * .24 + W[..., 0] * .06], -1); im[Z < 0] = (.05, .12, .2); S = 5; I = Image.fromarray((im.clip(0, 1) * 255).astype(np.uint8)[::-1]).resize((321 * S, 321 * S)); D = ImageDraw.Draw(I)
px = lambda x, y: ((y + NEAR) * S, (NEAR - x) * S)
for k, v in inst.items():
    nm = k[0].split("SM_")[1]
    for t in v:
        c = px(t[0] / 100, t[1] / 100); r = 1.1 * S if "tr_" in nm else 2
        if nm.endswith("_l") or nm.startswith("pl_"): continue
        D.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=(40, 90, 50) if "tr_" in nm else (200, 170, 110))
        if not any(q in nm for q in ("tr_", "fence", "rock", "bunk", "crates", "desk", "locker")): D.text((c[0] + 4, c[1] - 5), nm.replace("lk_", ""), fill=(255, 255, 255))
for p_ in patrols: D.line([px(a[0] / 100, a[1] / 100) for a in p_["pts"]], fill=(255, 120, 60), width=2)
for q in posts: c = px(q["p"][0] / 100, q["p"][1] / 100); D.ellipse([c[0] - 4, c[1] - 4, c[0] + 4, c[1] + 4], fill=(255, 50, 50))
for q in lamps: c = px(q[0] / 100, q[1] / 100); D.ellipse([c[0] - 3, c[1] - 3, c[0] + 3, c[1] + 3], outline=(255, 255, 120))
for k, v in points.items(): c = px(v[0] / 100, v[1] / 100); D.text(c, k, fill=(120, 220, 255))
I.save(OUT + "plan.png"); print("lake: %d trees, %d men (%d on posts, %d walking), %d lamps, %d pieces; start z %.2f" % (n, len(posts) + sum(p_["men"] for p_ in patrols), len(posts), sum(p_["men"] for p_ in patrols), len(lamps), sum(len(v) for v in inst.values()), points["start"][2] / 100))
