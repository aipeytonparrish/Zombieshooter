"""Everything that stands in the valley and everyone who guards it -> Content/ZS/Seal/valley.json (read by AZSSealMap and AZSGameMode_Seal).
  python Tools/Seal/layout.py        Metres in here (x north, y east); centimetres in the file.
"""
import json, math, os, random, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import valley_plan as P
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
D = np.load(ROOT + "/Saved/Blender/Valley/valley.npz", allow_pickle=True); Z = D["inner"]; RGB = D["rgb"]; K = D["fieldk"]; TERR = D["terrace"]; I = P.INNER
H = json.load(open(ROOT + "/Tools/Seal/houses.json")); SPEC = json.load(open(ROOT + "/Tools/Seal/assets.json")); R = random.Random(7)
A, S = "/Game/ZS_Imported/Seal/Arch/SM_", "/Game/ZS_Imported/Seal/Props/SM_"; MI = "/Game/ZS_Imported/Seal/Tiles/MI_"
inst = {}; out = dict(points={}, posts=[], patrols=[], civs=[], ammo=[], lights=[], waves=[], loot=[]); rooms_w = []; blocked = []


def gz(x, y):
    i = min(max(x + I, 0), 2 * I - 0.001); j = min(max(y + I, 0), 2 * I - 0.001); a, b = int(i), int(j); u, v = i - a, j - b
    return float((Z[a, b] * (1 - v) + Z[a, b + 1] * v) * (1 - u) + (Z[a + 1, b] * (1 - v) + Z[a + 1, b + 1] * v) * u)


def put(mesh, x, y, z=None, yaw=0.0, s=1.0, pitch=0.0, roll=0.0, solid=True, mats=None, cull=0, sink=0.0, shadow=True, nav=True):
    m = mesh if mesh.startswith("/Game") else (S if mesh in SPEC["props"] else A) + mesh; z = gz(x, y) if z is None else z
    key = (m, solid, json.dumps(mats or {}, sort_keys=True), cull, shadow); sc = [s, s, s] if not isinstance(s, (list, tuple)) else list(s)
    if mesh == "rock_outcrop":      # it stands on a sheet of its own scree, 14 x 12 m: every edge of that goes under, on a slope too
        c, n = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        low = min(gz(x + u * 7.0 * sc[0] * c - v * 6.2 * sc[1] * n, y + u * 7.0 * sc[0] * n + v * 6.2 * sc[1] * c) for u in (-1, -.5, 0, .5, 1) for v in (-1, -.5, 0, .5, 1))
        sink = max(sink, min(z - low + 0.5 * sc[2], 7.0 * sc[2]))
    inst.setdefault(key, []).append([round(v, 2) for v in (x * 100, y * 100, (z - sink) * 100, yaw % 360, pitch, roll)] + [round(v, 3) for v in sc])


def slope(x, y): return math.hypot(gz(x + 1, y) - gz(x - 1, y), gz(x, y + 1) - gz(x, y - 1)) / 2
def tilt(x, y, yaw):      # lie along the ground
    gx, gy = (gz(x + 1, y) - gz(x - 1, y)) / 2, (gz(x, y + 1) - gz(x, y - 1)) / 2; a = math.radians(yaw); return math.degrees(math.atan(gx * math.cos(a) + gy * math.sin(a))), -math.degrees(math.atan(-gx * math.sin(a) + gy * math.cos(a)))
def turn(x, y, yaw): a = math.radians(yaw); return x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)
def pathd(x, y): return min(float(P.seg_dist(np.array(x), np.array(y), pts, np)[0]) - hw for hw, pts in P.PATHS)
def free(x, y, r):
    return all(math.hypot(max(abs(x - b[0]) - b[2], 0), max(abs(y - b[1]) - b[3], 0)) > r for b in blocked)
T2 = random.Random(77)      # (the trees' own dice: what stands where else does not change with them)
def tree(x, y, kinds, s=1.0):
    """One of our own trees (trees.py): the wood stops a man, the leaves do not."""
    k = T2.choice(kinds.split())
    if k == "old": put("tree_mulberry", x, y, None, T2.uniform(0, 360), s=s * 0.95, sink=0.12); return
    q = s * T2.uniform(0.88, 1.14); yw = T2.uniform(0, 360); put("tr_" + k, x, y, None, yw, s=[q, q, q * T2.uniform(0.94, 1.08)], sink=0.05); key = [v for v in inst if v[0].endswith("SM_tr_" + k)][0]; t = list(inst[key][-1])
    inst.setdefault((A + "tr_" + k + "_l", False, "{}", 0, True), []).append(t)
FRUIT = "apricot_a apricot_a apricot_b apricot_b apricot_c apricot_c mulberry_c"; SHADE = "mulberry_a mulberry_a mulberry_b mulberry_c pollard_a pollard_b"; POPLAR = "poplar_a poplar_a poplar_b poplar_c"
def light(x, y, z, r, power, col, yaw=None): out["lights"].append([round(v * 100, 1) for v in (x, y, z)] + [r * 100, power] + col + ([round(yaw % 360, 1)] if yaw is not None else []))


OPEN = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "P", "V3", "V7", "MAIN", "BARR", "STORE", "GUEST"}      # houses a man can go into
OPEN2 = {"N", "V1", "V2", "V4", "V6", "V8", "V9", "V11", "V12", "V13", "V14", "V15"}; MAINDICE, T3 = R, random.Random(4242)      # (opened later, with dice of their own: nothing else in the village moved)
FURN = {"room": 1, "front": 1, "back": 2, "hall": 1, "sleep": 2, "kitchen": 3, "ground": 1, "upper": 2, "bunks": 4, "armoury": 5, "cache": 5, "study": 6, "landing": 1, "bedroom": 2, "guards": 4, "stairs": 0, "store": 3, "shed": 0, "ruin": 0}
CLOTH = {"D", "F", "K"}


def furnish(h, room, base, door_xy):
    """Along the walls, clear of the doors."""
    x0, x1, y0, y1, z0, z1, name = room; kind = FURN.get(name, 1); hx, hy, hyaw = h[2], h[3], h[4]; spots = []
    def w(x, y): a, b = turn(x, y, hyaw); return hx + a, hy + b
    def ok(x, y, r): return all(math.hypot(x - dx, y - dy) > r + 0.75 for dx, dy in door_xy) and all(math.hypot(x - a, y - b) > r + c for a, b, c in spots) and x0 + r * 0.6 < x < x1 - r * 0.6 and y0 + r * 0.6 < y < y1 - r * 0.6
    def wall(mesh, r, depth, face=0, tries=60, z=0.0, solid=True, s=1.0, **k):
        for _ in range(tries):
            side = R.randrange(4); t = R.random()
            x, y, yw = [(x0 + depth, y0 + (y1 - y0) * t, 180), (x1 - depth, y0 + (y1 - y0) * t, 0), (x0 + (x1 - x0) * t, y0 + depth, 270), (x0 + (x1 - x0) * t, y1 - depth, 90)][side]
            if ok(x, y, r):
                spots.append((x, y, r)); a, b = w(x, y); put(mesh, a, b, base + z0 + z, hyaw + yw + face, s=s, solid=solid, **k); return x, y, yw
    def mid(mesh, r, solid=True, z=0.0, **k):
        z = z + (0.025 if "rug" in mesh else 0)
        for _ in range(30):
            x, y = (x0 + x1) / 2 + R.uniform(-.5, .5), (y0 + y1) / 2 + R.uniform(-.5, .5)
            if ok(x, y, r * 0.5): spots.append((x, y, r)); a, b = w(x, y); put(mesh, a, b, base + z0 + z, hyaw + R.choice((0, 90)) + R.uniform(-5, 5), solid=solid, **k); return x, y
    if h[1] == "main" and name in ("landing", "stairs"): spots += [(4.6, y * 0.6 - 2.4, 0.9) for y in range(12)]      # (the stairs, and the hole they come up through)
    big = min(x1 - x0, y1 - y0) > 3; wins = [(q[0], q[1]) for q in H[h[1]]["windows"] if abs(q[2] - z0 - 1.1) < 1.6]
    def lamp(x, y, nx, ny, power=10.0):      # a lantern on a nail, and its light just in front of it
        a, b = w(x, y); put("lantern", a, b, base + z0 + 1.62, hyaw + R.uniform(-20, 20), solid=False); a, b = w(x + nx * 0.22, y + ny * 0.22); light(a, b, base + z0 + 1.86, 8.5, power, [1.0, 0.70, 0.42], hyaw + math.degrees(math.atan2(ny, nx)))
    def hang(power=10.0):
        for _ in range(80):
            side = R.randrange(4); t = R.uniform(0.15, 0.85); x, y, nx, ny = [(x0 + 0.13, y0 + (y1 - y0) * t, 1, 0), (x1 - 0.13, y0 + (y1 - y0) * t, -1, 0), (x0 + (x1 - x0) * t, y0 + 0.13, 0, 1), (x0 + (x1 - x0) * t, y1 - 0.13, 0, -1)][side]
            if all(math.hypot(x - a, y - b) > 1.1 for a, b in list(door_xy) + wins): lamp(x, y, nx, ny, power); return
    if kind in (1, 2): mid("rug_red", 0.3, solid=False)
    if kind == 1:
        wall("cushions", 1.0, 0.6, 0); wall("table_low", 0.6, 1.4) if big else None; wall("pots", 0.5, 0.45)
    if kind == 2: wall("bed_rope", 1.0, 0.6, 90); wall("bed_rope", 1.0, 0.6, 90) if big else None; wall("sacks", 0.7, 0.55); mid("rug_stripe", 0.2, solid=False)
    if kind == 3: wall("sacks", 0.7, 0.55); wall("pots", 0.5, 0.45); wall("firewood", 0.8, 0.5); wall("jerrycans", 0.35, 0.35); wall("sacks", 0.7, 0.55)
    if kind == 4: [wall("bed_rope", 1.0, 0.6, 90) for _ in range(4)]; wall("weapon_rack", 0.6, 0.4); wall("crate_ammo", 0.5, 0.45); mid("rug_stripe", 0.2, solid=False)
    if kind == 5: wall("crate_stack", 0.8, 0.8); wall("rockets_crate", 0.7, 0.5); wall("weapon_rack", 0.6, 0.4); wall("crate_ammo", 0.5, 0.45); wall("crate_stack", 0.8, 0.8); wall("rockets_crate", 0.7, 0.5); wall("jerrycans", 0.35, 0.35); wall("weapon_rack", 0.6, 0.4)
    if name == "study":
        put("rug_red", *w((x0 + x1) / 2, (y0 + y1) / 2), base + z0 + 0.025, hyaw, solid=False); cx, cy = x1 - 0.8, (y0 + y1) / 2 + 0.3; a, b = w(cx, cy); put("radio_desk", a, b, base + z0, hyaw + 90); spots.append((cx, cy, 1.1))
        out["points"]["intel"] = [a * 100, b * 100, (base + z0 + 0.8) * 100]; sx, sy = w(cx - 1.15, cy); out["points"]["intel_stand"] = [sx * 100, sy * 100, (base + z0) * 100]; bx, by = w(cx - 0.95, cy - 0.35); out["points"]["boss"] = [bx * 100, by * 100, (base + z0) * 100, hyaw]      # (bent over his desk, his back to the door)
        def at(m, x, y, yaw, z=0.0, solid=True, s=1.0): a, b = w(x, y); put(m, a, b, base + z0 + z, hyaw + yaw, s=s, solid=solid)
        # (where the talking is done: a low table with the maps on it, cushions round it; the arms along the south wall)
        mx, my = x0 + 2.9, y0 + 2.5
        at("table_low", mx, my, 4); at("documents", mx - 0.1, my + 0.1, 30, 0.53, False); at("laptop", mx + 0.25, my - 0.32, 200, 0.53, False)
        at("cushions", mx - 1.25, my + 0.1, 180); at("cushions", mx + 0.1, my + 1.3, 88)
        at("weapon_rack", x0 + 0.45, y0 + 1.2, 180); at("weapon_rack", x0 + 0.45, y0 + 4.4, 180); at("crate_ammo", x0 + 1.1, y0 + 0.5, 268); at("crate_ammo", x0 + 1.12, y0 + 0.52, 262, 0.55); at("rockets_crate", x1 - 0.75, y0 + 0.7, 12); at("crate_ammo", x1 - 1.9, y0 + 0.5, 275)
        at("sacks", x1 - 0.7, y0 + 1.75, 0); at("jerrycans", x1 - 0.45, y1 - 0.5, 20); at("documents", cx - 0.9, cy - 1.5, 70, 0.02, False); at("documents", mx + 1.1, my - 0.6, 160, 0.03, False)
        lamp(x1 - 0.13, cy + 0.95, -1, 0, 9.0); lamp(x0 + 1.7, y1 - 0.13, 0, -1, 7.0)
    elif name == "stairs": lamp(x0 + 0.13, (y0 + y1) / 2 + 0.5, 1, 0, 14.0); lamp(x0 + 2.2, y1 - 0.13, 0, -1, 9.0)
    elif kind: hang(13.0 if kind in (4, 5) else 10.0)
    rooms_w.append([h[0], name] + [round(v, 2) for v in w((x0 + x1) / 2, (y0 + y1) / 2)] + [round(base + z0, 2), round(abs(x1 - x0), 2), round(abs(y1 - y0), 2)])


for h in P.HOUSES:
    nm, ds, hx, hy, hyaw, _ = h; g = H[ds]; cx, cy, fx, fy = P.footprint(h); base = gz(hx, hy); blocked.append((cx, cy, fx + 0.4, fy + 0.4)); live = nm in OPEN or nm in OPEN2
    skin = R.choice(({}, {}, {"Adobe": MI + "AdobeGrey"}, {"Adobe": MI + "AdobePale"})) if nm not in ("MAIN", "BARR", "STORE", "GUEST", "GARAGE") else {}
    if ds in ("one", "two", "tall", "yard") and R.random() < 0.5: skin = {**skin, "InWall": MI + R.choice(("InWhite", "InBlue", "InMud"))}
    put("h_" + ds, hx, hy, base, hyaw, mats=skin)
    if ds in ("shed", "garage"): light(cx, cy, base + 1.7, 7.5, 7.0, [1.0, 0.86, 0.70])      # (the daylight that comes in off the ground: without it they were black inside)
    dxy = [(d[0], d[1]) for d in g["doors"]]
    if nm in OPEN2: R = T3
    for d in g["doors"]:
        x, y, z, yw, w_, h_, leaf = d; a, b = turn(x, y, hyaw); a += hx; b += hy; big = w_ > 1.3; tall_ = h_ > 2.4; yaw = hyaw + yw + 180      # (a leaf's face looks along its -x)
        if not leaf or ds == "ruin": continue
        if tall_: put("door_wood", a, b, base + z, hyaw + yw + 90, s=[1.0, 1.6, 1.12]) if not live else None; continue
        if w_ > 1.8: continue
        sfx = "_big" if big else ""; upstairs = z > 2
        if live:
            put("door_frame" + sfx, a, b, base + z, yaw, solid=False)
            if nm in CLOTH and not big and R.random() < 0.6: put("curtain", a, b, base + z, yaw, solid=False)
            elif nm == "MAIN" and big and z < 2 and "frontdoor" not in out["points"]:      # shut: the raid kicks it in
                o = turn(0.05, -(w_ / 2 - 0.1), yaw); out["points"]["frontdoor"] = [(a + o[0]) * 100, (b + o[1]) * 100, (base + z) * 100, yaw, -96.0]
            else:      # thrown open, inwards
                o = turn(0.05, -(w_ / 2 - 0.1), yaw); put("door_leaf" + sfx, a + o[0], b + o[1], base + z, yaw - R.uniform(82, 108), solid=False)
        else: put("door_wood", a, b, base + z - 0.02, hyaw + yw + 90, s=[w_ / 1.72, 1.15, h_ / 2.0])
    for x, y, z, x2, y2, z2, w_ in g.get("ramps", []): a, b = turn(x, y, hyaw); c, e = turn(x2, y2, hyaw); out.setdefault("ramps", []).append([round(v * 100, 1) for v in (a + hx, b + hy, base + z, c + hx, e + hy, base + z2, w_)])
    for d in g["windows"]:
        x, y, z, yw, w_, h_, fr = d; a, b = turn(x, y, hyaw)
        if not fr: continue
        if live: put("win_open", a + hx, b + hy, base + z, hyaw + yw + 180, s=[1, w_ / 0.82, h_ / 0.95], solid=False)
        else: put("window_wood", a + hx, b + hy, base + z - 0.03, hyaw + yw + 90, s=[w_ / 0.86, 1.1, h_ / 0.96])
    if live:
        for r in g["rooms"]: furnish(h, r, base, [d for d in dxy])
    R = MAINDICE
    # clutter against the outside walls
    for _ in range(3 if ds not in ("ruin",) else 1):
        for _try in range(12):
            t = R.uniform(-0.8, 0.8); side = R.randrange(4); x, y, yw = [(cx - fx - 0.7, cy + t * fy, 180), (cx + fx + 0.7, cy + t * fy, 0), (cx + t * fx, cy - fy - 0.7, 270), (cx + t * fx, cy + fy + 0.7, 90)][side]
            if pathd(x, y) > 0.4 and slope(x, y) < 0.35 and all(math.hypot(x - hx - turn(*q, hyaw)[0], y - hy - turn(*q, hyaw)[1]) > 2.0 for q in dxy):
                put(R.choice(("firewood", "pots", "sacks", "jerrycans", "drum_fuel", "firewood" if nm in OPEN else "firewood", "cart", "satdish")), x, y, None, yw + R.uniform(-8, 8)); break      # (no hay heaps: up close they were black spikes one could kneel inside)
MAINH = [h for h in P.HOUSES if h[0] == "MAIN"][0]; mz = gz(MAINH[2], MAINH[3])

# ---- the compound: its wall, towers and gate; the drop outside the wall is faced in stone ----
x0, x1, y0, y1 = P.COMPOUND; cz = gz((x0 + x1) / 2, (y0 + y1) / 2); W = ("wall_hi_a", "wall_hi_b", "wall_hi_c")
def run(ax, bx, ay, by, face, gaps=()):
    L = math.hypot(bx - ax, by - ay); n = max(1, round(L / 7.9)); step = L / n
    for i in range(n):
        t = (i + 0.5) * step / L; x, y = ax + (bx - ax) * t, ay + (by - ay) * t
        if any(math.hypot(x - a, y - b) < r for a, b, r in gaps): continue
        put("h_" + W[(i * 7 + int(face)) % 3], x, y, cz, face + (180 if i % 2 else 0), s=[1, step / 7.9, 1]); blocked.append((x, y, 1.0 if face % 180 == 0 else 4.2, 4.2 if face % 180 == 0 else 1.0))
gx, gy = P.GATE
run(x0, x0, y0, gy - 4.1, 0); run(x0, x0, gy + 4.1, y1, 0); run(x1, x1, y0, y1, 180); run(x0, x1, y0, y0, 270); run(x0, 101.4, y1, y1, 90); run(108.6, x1, y1, y1, 90)
for x, y, yw in ((x0, y0, 0), (x0, y1, 0), (x1, y0, 180), (x1, y1, 180)):
    put("h_tower", x, y, cz, yw); lx, ly = turn(2.75, 0, yw); put("ladder", x + lx, y + ly, cz, yw, pitch=7); blocked.append((x, y, 3, 3))
put("h_gate", gx, gy, cz, 0); blocked.append((gx, gy, 1, 4.5)); o = turn(0, 0, 0); put("gate_metal", gx + 1.9, gy - 2.05, cz + 0.02, 98, s=[0.62, 1, 0.98]); put("gate_metal", gx + 1.7, gy + 2.15, cz + 0.02, 78, s=[0.62, 1, 0.98])
put("h_gate", 105, y1, cz, 90, s=[1, 0.86, 1]); blocked.append((105, y1, 4, 1))
for y in np.arange(y0 + 2.5, y1, 5): put("h_wall_low_a", x0 - 0.7, y, cz - 0.95, R.choice((0, 180)), s=[1.3, 1.02, 1.0], mats={"Adobe": MI + "Stone"}) if abs(y - gy) > 5 else None
yard = [("truck_pickup", 86, 16, 200), ("truck_cargo", 108, 30, 95), ("motorbike", 82, -14, 40), ("motorbike", 83.5, -13, 55), ("generator", 113, 15, 0), ("crate_stack", 104, -10, 20), ("crate_stack", 101, 17.5, 75), ("sandbags", 82, 0.5, 90), ("sandbags", 83, 9.5, 100), ("sandbags", 105, -4.5, 80), ("sandbags", 106, 8.5, 95),
        ("drum_fuel", 112, 17, 0), ("drum_fuel", 112.8, 16.4, 40), ("drum_fuel", 112.2, 18, 10), ("antenna", 131, -12, 0), ("well", 95, 5, 0), ("rockets_crate", 100, 20, 10), ("firewood", 80, 33, 0), ("goat_pen", 84, 31, 0), ("awning", 90, -6, 0), ("table_low", 90, -6, 20), ("cushions", 91.4, -6.4, 0), ("oven", 113, -8, 0), ("firewood", 115, -10, 90), ("h_wall_mid_a", 98.5, -6, 90), ("h_wall_low_a", 93, 12, 25), ("h_wall_low_b", 111, 22.5, 90), ("crate_ammo", 101.3, 15.6, 0), ("sacks", 106.5, 19, 0), ("satdish", 109.5, -5.4, 200)]
for m, x, y, yw in yard: put(m, x, y, None, yw); blocked.append((x, y, 1, 1))

# ---- garden walls along the lanes, with ways through ----
def lane(points, kinds=("h_wall_mid_a", "h_wall_mid_b"), L=5.8, skip=0.18, mats=None, s=1.0):
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        d = math.hypot(bx - ax, by - ay); n = max(1, round(d / L)); yw = math.degrees(math.atan2(by - ay, bx - ax)) + 90
        for i in range(n):
            t = (i + 0.5) / n; x, y = ax + (bx - ax) * t, ay + (by - ay) * t
            if R.random() < skip or pathd(x, y) < 0.5 or not free(x, y, 0.8): continue
            u = d / n / L; e = max(gz(x + dx, y + dy) for dx, dy in ((0, 0), (1.5, 0), (-1.5, 0), (0, 1.5), (0, -1.5))); lo = min(gz(x, y), e - 0.35); m = R.choice(kinds)
            if R.random() < 0.10 and "mid" in m: put("wall_broken", x, y, None, yw + 90, s=0.92, sink=0.08); continue
            put(m, x, y, lo, yw + R.choice((0, 180)), s=[s, u * 1.03, s], mats=mats)
lane([(-72, -8), (-60, -6), (-50, -11)]); lane([(-70, 7), (-58, 11), (-44, 0)]); lane([(-42, -10), (-24, -9), (-6, 0)]); lane([(-40, 1), (-28, 1), (-20, 3), (-18, 20)]); lane([(-9, 9), (-9, 22), (2, 21)]); lane([(2, -5), (12, -3), (26, -6)]); lane([(6, 10), (30, 6), (52, 4)]); lane([(50, -8), (64, -7), (70, -3)]); lane([(38, 6), (38, 28), (34, 40)])
lane([(-50, -20), (-34, -46), (-10, -44)]); lane([(-10, -32), (12, -36), (32, -26)]); lane([(-44, 44), (-20, 57), (10, 65), (40, 69), (66, 71)]); lane([(-34, 34), (-18, 42)]); lane([(20, 50), (46, 54), (66, 57)]); lane([(-78, -26), (-78, -60), (-40, -74), (0, -70), (40, -58)], skip=0.3)
lane([(-132, -58), (-132, -42)], ("h_wall_low_a", "h_wall_low_b"), 4.8, 0.15); lane([(-112, -44), (-112, -60), (-130, -62)], ("h_wall_low_a", "h_wall_low_b"), 4.8, 0.15)
# the terraces: a dry-stone face along every step
xs = np.arange(-I, I + 1); n = 0
for y in np.arange(P.FIELDS[2] + 3, P.FIELDS[3] - 1, 4.7):
    j = int(round(y + I)); col = K[:, j]; ch = np.nonzero(np.diff(col[int(P.FIELDS[0]) + I + 3:int(P.FIELDS[1]) + I - 2]))[0] + int(P.FIELDS[0]) + 3
    for x in ch:
        x = float(x) + 0.7
        if pathd(x, y) < 0.6 or not free(x, y, 1) or R.random() < 0.10: continue
        j2 = min(j + 3, 2 * I); near = [q for q in (np.nonzero(np.diff(K[:, j2]))[0] - I) if abs(q + 0.7 - x) < 5]; yw = -math.degrees(math.atan2((near[0] + 0.7 - x), 3)) if near else 0
        put(R.choice(("h_wall_low_a", "h_wall_low_b")), x, y, gz(x + 1.6, y) - 0.72, yw + R.choice((0, 180)), s=[1.25, 0.99, R.uniform(0.92, 1.08)], mats={"Adobe": MI + "Stone"}); n += 1
# ---- things in the open: cover on the way in ----
for m, x, y, yw in (("car_wreck", -193, -4, 70), ("tractor", -140, 8, 200), ("cart", -96, 2, 40), ("threshing", -100, -26, 0), ("sacks", -103, -24, 60), ("threshing", -92, 34, 0), ("sacks", -146, 44, 30), ("well", -70, 14, 0), ("car_wreck", 26, 24, 160), ("truck_pickup", -38, -58, 60), ("cart", 0, 12, 100), ("goat_pen", -8, 58, 0), ("goat_pen", -118, -66, 20), ("oven", -51, 14, 0), ("awning", 24, 2, 90), ("sacks", 24, 1, 0), ("pots", 25, 3.4, 0), ("motorbike", -20, 1.5, 100),
                     ("sandbags", -68, -4.5, 180 + 90), ("sandbags", 58, 1.5, 90), ("sandbags", 60, -6, 100), ("drum_fuel", 57, -4.5, 0), ("truck_cargo", 66, 78, 130), ("sandbags", 90, 74, 60)):
    put(m, x, y, None, yw); blocked.append((x, y, 1.5, 1.5))
put("house_low", -30, -120, None, 60); put("house_far", 30, -128, None, 200); put("house_far", -70, 140, None, 330); put("tower_mud", 152, 78, None, 20, sink=0.4); put("house_low", -20, 160, None, 280); put("tower_mud", -40, -160, None, 0, sink=0.3); put("house_far", 0, 232, None, 80); blocked += [(-30, -120, 9, 9), (30, -128, 8, 8), (-70, 140, 8, 8), (152, 78, 4, 4), (-20, 160, 9, 9), (0, 232, 8, 8)]

# ---- the two helicopter grounds: places, not flat fields ----
def crag(x, y, big, n=4):      # an outcrop with its own broken stones round it: something to be behind, and to steer by
    yw = R.uniform(0, 360); put("rock_outcrop", x, y, None, yw, s=[big, big * R.uniform(0.85, 1.3), big * R.uniform(0.85, 1.15)], sink=4.0 * big); blocked.append((x, y, 3.4 * big + 0.6, 3.4 * big + 0.6))
    for i in range(n):
        a = math.radians(yw + 360 / n * i + R.uniform(-25, 25)); d = 7.5 * big * R.uniform(0.8, 1.35) + 0.8; u, v = x + d * math.cos(a), y + d * math.sin(a)
        put(R.choice(("rock_01", "rock_01", "rock_slab")), u, v, None, R.uniform(0, 360), s=R.uniform(0.35, 1.0), pitch=R.uniform(-14, 14), sink=0.3); blocked.append((u, v, 0.9, 0.9))
def stand(things):
    for m, x, y, yw in things: put(m, x, y, None, yw); blocked.append((x, y, 1.3, 1.3))
def grove(x0, x1, y0, y1, gap, s0=0.7, s1=1.15, kinds=FRUIT):      # planted in rows, a few missing
    x = x0
    while x <= x1:
        y = y0
        while y <= y1:
            u, v = x + R.uniform(-.7, .7), y + R.uniform(-.7, .7)
            if R.random() > 0.14 and free(u, v, 1.2) and pathd(u, v) > 0.5: R.uniform(0, 360); tree(u, v, kinds, 0.86 + 0.3 * (R.uniform(s0, s1) - s0) / (s1 - s0)); blocked.append((u, v, 0.5, 0.5))
            y += gap
        x += gap
LOW = ("h_wall_low_a", "h_wall_low_b"); ST = {"Adobe": MI + "Stone"}
# The river bar: crags down both banks, a lorry the river took, and the post on the valley track that watches the ford.
for x, y, b in ((-206, -52, .42), (-201, -31, .34), (-210, -6, .40), (-204, 16, .5), (-222, 4, .30), (-246, -8, .5), (-252, -40, .62), (-240, -66, .45), (-215, -72, .5), (-196, -74, .36), (-198, 36, .45), (-228, 34, .4)): crag(x, y, b)
stand([("truck_cargo", -231, -1, 24), ("rock_slab", -212, -44, 30), ("rock_01", -213.5, -16, 0), ("rock_slab", -209, -20, 110), ("rock_01", -205, -41, 60),
       ("awning", -181, -20, 0), ("table_low", -181, -20, 15), ("sandbags", -185.5, -17.5, 90), ("sandbags", -185.5, -23, 90), ("drum_fuel", -183, -13.5, 0), ("drum_fuel", -182.3, -14.2, 40), ("jerrycans", -182, -15.2, 0), ("motorbike", -178.5, -24, 60), ("crate_ammo", -180.4, -17.6, 10),
       ("wall_broken", -192, 12, 90), ("wall_plain", -190.5, 17, 96), ("threshing", -176, 22, 15), ("cart", -179, 18, 110)])
lane([(-196, -10), (-196, -26)], LOW, 4.8, 0.2, ST); lane([(-193, 2), (-194, 34)], LOW, 4.8, 0.25, ST)
# The orchard under the west wall: the quiet way round to the farm.
grove(-181, -138, -84, -56, 6.4, kinds=FRUIT + " " + FRUIT + " mulberry_a old"); lane([(-186, -52), (-160, -51), (-137, -53)], ("h_wall_mid_a", "h_wall_low_a"), 5.2, 0.15); lane([(-187, -56), (-188, -86), (-160, -89), (-136, -86)], LOW, 4.8, 0.2, ST)
# The threshing farm, where Longbow comes back: a roofless house and its yard wall on the near side, ricks and an orchard round the floor.
put("h_ruin", 14, 153, gz(14, 153) - 0.1, 12, mats={"Adobe": MI + "AdobeGrey"}); blocked.append((14, 153, 5.6, 4.6)); put("h_ruin", 60, 158, gz(60, 158) - 0.1, 196, mats={"Adobe": MI + "AdobePale"}); blocked.append((60, 158, 5.4, 4.6))
MID = ("h_wall_mid_a", "h_wall_mid_b"); lane([(18, 146), (30, 143.5)], MID, 5.8, 0.0); lane([(39, 143), (53, 146)], MID, 5.8, 0.0); lane([(13, 161), (12, 176), (18, 188)], MID, 5.8, 0.2); lane([(57, 164), (58, 180)], LOW, 4.8, 0.1, ST); lane([(50, 189), (30, 191)], LOW, 4.8, 0.1, ST); lane([(17, 157), (24, 163)], LOW, 4.0, 0.0, ST); lane([(48, 150), (50, 160)], LOW, 4.4, 0.0, ST)
stand([("sandbags", 22, 156, 330), ("sandbags", 47, 153, 30), ("sacks", 24, 150, 10), ("threshing", 26, 148.6, 70), ("sacks", 25, 149.4, 200), ("threshing", 50, 177, 0), ("sacks", 51.6, 178.8, 50), ("threshing", 50.8, 180.8, 100), ("sacks", 17, 172, 30), ("threshing", 16.4, 174.4, 80), ("cart", 45, 185, 210), ("tractor", 21, 183, 320), ("sandbags", 36, 151.5, 0), ("sandbags", 52, 170, 90), ("crate_stack", 24.5, 160.5, 20), ("sacks", 43, 150.5, 20), ("awning", 20, 178, 30), ("sacks", 20, 178, 0), ("pots", 21.4, 176.6, 0), ("goat_pen", 6, 170, 0), ("firewood", 47, 187, 80),
       ("well", 53, 168, 0), ("rock_01", 20, 188, 0), ("firewood", 19, 157, 12), ("drum_fuel", 47.5, 156, 0), ("sacks", 21, 151, 40)])
grove(70, 96, 146, 188, 6.4, kinds=FRUIT + " " + FRUIT + " old"); grove(-20, -6, 150, 192, 6.8, kinds=SHADE); grove(26, 60, 200, 214, 6.8, kinds=FRUIT)
for x, y, b in ((74, 118, .42), (60, 124, .30), (44, 128, .36), (92, 100, .44), (28, 130, .32), (80, 134, .5), (56, 134, .26), (20, 122, .4), (4, 134, .36), (104, 128, .55)): crag(x, y, b)

# ---- the village lives here: poplars planted for roof beams, kitchen gardens, washing, beasts, a stall on the lane ----
def rowof(ax_, ay_, bx_, by_, gap, kinds=POPLAR, miss=0.12, s=1.0):
    d = math.hypot(bx_ - ax_, by_ - ay_); n = int(d / gap)
    for i in range(n + 1):
        u, v = ax_ + (bx_ - ax_) * i / n + T2.uniform(-.3, .3), ay_ + (by_ - ay_) * i / n + T2.uniform(-.3, .3)
        if T2.random() > miss and free(u, v, 0.7) and pathd(u, v) > 0.6: tree(u, v, kinds, s); blocked.append((u, v, 0.4, 0.4))
rowof(-77, 14, -77, 40, 2.3); rowof(-80, 41, -52, 47, 2.4); rowof(-24, 62, 34, 76, 2.4); rowof(-72, -40, -72, -62, 2.4); rowof(-66, -66, -30, -78, 2.5, "poplar_a poplar_c poplar_d"); rowof(38, -62, 64, -54, 2.4); rowof(143, -26, 143, 34, 2.6, "poplar_a poplar_b poplar_b"); rowof(112, 46, 136, 47, 2.6)
rowof(-190, 62, -196, 104, 2.6, "poplar_a poplar_b poplar_c"); rowof(-136, 60, -112, 66, 2.5, "poplar_c poplar_a"); rowof(4, 132, -12, 144, 2.6, "poplar_c poplar_d"); rowof(74, 194, 74, 222, 2.6, "poplar_a poplar_c")
def yaw_to(x, y, u, v): return math.degrees(math.atan2(v - y, u - x)) - 90      # (a thing's front looks along its +y)
def beside(h, lo, hi, room, tries=60, lane_=0.8):
    cx, cy, fx, fy = P.footprint(h)
    for _ in range(tries):
        a = T2.uniform(0, 6.283); d = T2.uniform(lo, hi); x, y = cx + math.cos(a) * (fx + d), cy + math.sin(a) * (fy + d)
        if free(x, y, room) and pathd(x, y) > room * 0.6 + lane_ and slope(x, y) < 0.22: return x, y
    return None
VILL = [h for h in P.HOUSES if h[0][0] in "ABCDEFGHIJKLNV" and h[0] not in ("BARR",)]; made = {"bed": 0, "laundry": 0, "goat": 0}; beasts = []
for i, h in enumerate(VILL):
    q = beside(h, 1.6, 7.0, 2.3) if i % 2 == 0 else None
    if q:
        yw = h[4] + 90 * T2.randrange(2)
        for k in range(2 + T2.randrange(2)):
            dx, dy = turn((k - 0.8) * 0.0, (k - 0.8) * 2.5, yw)
            if free(q[0] + dx, q[1] + dy, 1.0): put(T2.choice(("tr_bed_a_l", "tr_bed_b_l")), q[0] + dx, q[1] + dy, None, yw + T2.choice((0, 180)), solid=False, sink=0.02); made["bed"] += 1; blocked.append((q[0] + dx, q[1] + dy, 1.3, 1.3))
    q = beside(h, 1.2, 4.0, 1.7) if i % 4 == 1 else None
    if q: put("laundry", q[0], q[1], None, h[4] + T2.uniform(-20, 20), solid=False); made["laundry"] += 1; blocked.append((q[0], q[1], 1.4, 1.4))
for x, y in [(t[0] / 100, t[1] / 100) for k, v in inst.items() if k[0].endswith("SM_goat_pen") for t in v]:
    for k in range(4):
        a = T2.uniform(0, 6.283); d = T2.uniform(2.1, 4.2); u, v = x + math.cos(a) * d, y + math.sin(a) * d
        if free(u, v, 0.4) and pathd(u, v) > 0.5: beasts.append(("goat", u, v, T2.uniform(0, 360), T2.uniform(0.82, 1.08), x, y)); made["goat"] += 1; blocked.append((u, v, 0.4, 0.4))
for m, x, y, u, v in (("stall", -42.5, 2.6, -41, -5), ("stall", 7.5, 0.2, 7, 5), ("pump", -20, -9, -24, -4), ("pump", 4.5, 28.5, 4, 26), ("pump", 92.5, 12.5, 92, 5), ("laundry", 126, -9.5, 118, -9.5)):
    for r_ in range(40):      # (the nearest clear place to where it is meant)
        a, b = x + T2.uniform(-1, 1) * r_ * 0.12, y + T2.uniform(-1, 1) * r_ * 0.12
        if free(a, b, 0.9) and pathd(a, b) > (1.0 if m == "stall" else 0.5): put(m, a, b, None, yaw_to(a, b, u, v), solid=m != "laundry"); blocked.append((a, b, 1.5, 1.3)); break
    else: print("NO ROOM for", m, x, y)
for x, y in ((29, 160), (40, 172.5), (31.5, 178), (46.5, 163), (-101, -23.5)): put("threshing", x, y, None, T2.uniform(0, 360), s=T2.uniform(0.85, 1.25), sink=0.04); blocked.append((x, y, 1.4, 1.4))
print("life:", made)
# straw where it is handled, stubble where the wheat stood
hays = [(t[0] / 100, t[1] / 100) for k, v in inst.items() if k[0].split("SM_")[-1] in ("hay", "threshing", "goat_pen") for t in v]
for k in range(1500):
    if k < 800: a = T2.uniform(0, 6.283); d = 27 * math.sqrt(T2.random()); x, y = 34 + math.cos(a) * d, 167 + math.sin(a) * d
    else: hx, hy = T2.choice(hays); x, y = hx + T2.gauss(0, 2.3), hy + T2.gauss(0, 2.3)
    if free(x, y, 0.1): p_, q_ = tilt(x, y, 0); put(T2.choice(("tr_straw_a", "tr_straw_b")), x, y, None, 0, s=T2.uniform(0.6, 1.3), pitch=p_, roll=q_, solid=False, cull=5000, shadow=False)
n = 0
while n < 2600:
    x, y = T2.uniform(P.FIELDS[0], P.FIELDS[1]), T2.uniform(P.FIELDS[2], P.FIELDS[3]); i_, j_ = int(x + I), int(y + I); n += 1
    if RGB[i_, j_, 2] > 0.35 and free(x, y, 0.4): p_, q_ = tilt(x, y, 0); put("tr_stubble_a", x, y, None, 0, s=T2.uniform(0.9, 1.3), pitch=p_, roll=q_, solid=False, cull=4500, shadow=False)

GR = "/Game/FC_CS_Nature/Models/Plants/MeadowGrass_01/SM_MeadowGrass_01_Season"
def along(pts_, n, wide, lo, hi):      # what grows where there was water: on both banks of a ditch
    seg = list(zip(pts_, pts_[1:])); w = [math.dist(a, b) for a, b in seg]
    for _ in range(n):
        (ax_, ay_), (bx_, by_) = T2.choices(seg, w)[0]; t = T2.random(); x, y = ax_ + (bx_ - ax_) * t + T2.gauss(0, wide), ay_ + (by_ - ay_) * t + T2.gauss(0, wide)
        if max(abs(x), abs(y)) < I - 8 and free(x, y, 0.2) and pathd(x, y) > 0.3: put(GR, x, y, None, T2.uniform(0, 360), s=T2.uniform(lo, hi), solid=False, cull=6500, sink=0.02, shadow=False)
along(P.DITCH, 1500, 1.5, 0.45, 1.15); along(P.GULLY, 1500, 2.6, 0.45, 1.2)
for k_, v_ in list(inst.items()):      # round the wells, and in the shade of the trees
    if k_[0].split("SM_")[-1] in ("well", "pump") or (k_[0].endswith("_l") and "poplar" in k_[0]):
        for t_ in v_:
            for _ in range(16 if "poplar" not in k_[0] else 3):
                x, y = t_[0] / 100 + T2.gauss(0, 1.3), t_[1] / 100 + T2.gauss(0, 1.3)
                if free(x, y, 0.1) and pathd(x, y) > 0.3: put(GR, x, y, None, T2.uniform(0, 360), s=T2.uniform(0.35, 0.9), solid=False, cull=6500, sink=0.02, shadow=False)

# ---- rocks, trees and scrub ----
def near_path():
    hw, q = R.choice(P.PATHS[:8]); i = R.randrange(len(q) - 1); t = R.random(); return q[i][0] + (q[i + 1][0] - q[i][0]) * t + R.gauss(0, 5), q[i][1] + (q[i + 1][1] - q[i][1]) * t + R.gauss(0, 5)
def scatter(mesh, count, pick, smin, smax, **k):
    n = 0
    for _ in range(count * 14):
        if n >= count: break
        x, y = near_path() if mesh != "rock_01" and count in (3600, 2200, 90, 1500) and not mesh.startswith("/Game") else (R.uniform(-I + 6, I - 6), R.uniform(-I + 6, I - 6)); r = pick(x, y)
        if not r or not free(x, y, k.get("clear", 1.5)) or pathd(x, y) < k.get("path", 1.2): continue
        s = R.uniform(smin, smax) * (r if r is not True else 1); yw = R.uniform(0, 360); p, q = tilt(x, y, yw) if k.get("lay") else (0, 0); lim = k.get("lim", 25)
        if mesh == "tree_mulberry": tree(x, y, (SHADE + " apricot_a apricot_b old") if village(x, y) or inF(x, y) else "old old apricot_b mulberry_b pollard_a", 0.85 + 0.35 * (s - smin) / (smax - smin)); n += 1; blocked.append((x, y, 0.5, 0.5)); continue
        put(mesh, x, y, None, yw, s=s, pitch=max(-lim, min(lim, p)), roll=max(-lim, min(lim, q)), sink=k.get("sink", 0.15) * s, solid=k.get("solid", True), cull=k.get("cull", 0), shadow=k.get("shadow", True)); n += 1
        if k.get("solid", True) and s * k.get("rad", 0) > 1: blocked.append((x, y, s * k["rad"], s * k["rad"]))
lz = lambda x, y, r: math.hypot(x - P.LZ[0], y - P.LZ[1]) > r and math.hypot(x - P.EXTRACT[0], y - P.EXTRACT[1]) > r
inF = lambda x, y: P.FIELDS[0] - 3 < x < P.FIELDS[1] + 3 and P.FIELDS[2] - 3 < y < P.FIELDS[3] + 3
village = lambda x, y: -80 < x < 140 and -70 < y < 75; river = lambda x, y: RGB[int(x + I), int(y + I), 1] > 0.6 and x < -190
steep = lambda x, y, a, b: a < slope(x, y) < b
scatter("rock_outcrop", 60, lambda x, y: steep(x, y, 0.3, 2), 0.30, 1.1, sink=3.0, rad=5, clear=5); scatter("rock_01", 210, lambda x, y: steep(x, y, 0.12, 1.2) and lz(x, y, 30), 0.5, 2.6, sink=0.35, lay=1, rad=1.2)
scatter("rock_01", 60, lambda x, y: (steep(x, y, 0.1, 1.0) or river(x, y)) and lz(x, y, 24) and not inF(x, y), 0.25, 0.75, sink=0.4, rad=1.1); scatter("rock_01", 40, lambda x, y: -200 < x < 170 and not village(x, y) and not inF(x, y) and lz(x, y, 28), 0.3, 0.7, sink=0.4, rad=1.1)
scatter("rock_slab", 190, lambda x, y: (steep(x, y, 0.1, 0.9) or river(x, y)) and lz(x, y, 22) and not inF(x, y), 0.4, 1.8, sink=0.1, lay=1, rad=1)
scatter("rock_small", 3200, lambda x, y: (steep(x, y, 0.08, 0.9) or river(x, y) or R.random() < 0.25) and not inF(x, y) and lz(x, y, 8), 0.4, 1.5, sink=0.13, lay=1, lim=40, solid=False, cull=9000, path=0.6, shadow=True)
scatter("bricks", 60, village, 0.6, 1.3, sink=0.02, solid=False, cull=7000, path=0.2)
tr = lambda x, y: (inF(x, y) and (TERR[int(x + I), int(y + I)] > 0.3)) or (-225 < x < -186 and not river(x, y)) or (village(x, y) and not (x > 72 and y < 40)) or (P.seg_dist(np.array(x), np.array(y), P.GULLY, np)[0] < 12)
if "tree_mulberry" in SPEC["props"]: scatter("tree_mulberry", 105, lambda x, y: tr(x, y) and slope(x, y) < 0.7 and lz(x, y, 34), 0.62, 1.35, sink=0.12, rad=0.5, clear=1.6)
scatter("bush_dry", 950, lambda x, y: slope(x, y) < 0.75 and not inF(x, y) and lz(x, y, 14) and not river(x, y), 0.45, 1.6, sink=0.05, solid=False, cull=16000, path=0.5); scatter("bush_dry", 160, lambda x, y: inF(x, y) and TERR[int(x + I), int(y + I)] > 0.2, 0.4, 1.0, solid=False, cull=16000)
scatter(GR, 9000, lambda x, y: (RGB[int(x + I), int(y + I), 2] > 0.3 or (R.random() < 0.10 and slope(x, y) < 0.5 and not river(x, y))) and lz(x, y, 16), 0.55, 1.15, solid=False, cull=6500, sink=0.02, path=0.3, shadow=False, clear=0.3)

scatter("bush_dry", 6000, lambda x, y: slope(x, y) < 0.6 and lz(x, y, 9) and not (village(x, y) and R.random() < 0.6) and x > -300 and (not inF(x, y) or R.random() < 0.25), 0.12, 0.38, sink=0.02, solid=False, cull=7000, path=0.15, shadow=True, clear=0.4)
scatter("rock_small", 7000, lambda x, y: slope(x, y) < 0.7 and (not inF(x, y) or R.random() < 0.3) and x > -300, 0.10, 0.38, sink=0.05, lay=1, lim=40, solid=False, cull=4500, path=-0.6, shadow=True, clear=0.3)
scatter("rock_slab", 700, lambda x, y: slope(x, y) < 0.7 and not inF(x, y) and lz(x, y, 6) and x > -300, 0.08, 0.28, sink=0.03, lay=1, lim=40, solid=False, cull=6500, path=0.2, clear=0.4)

# along every path, where he looks from: stones kicked to the side, tufts, bits of brick by the walls
scatter("rock_small", 3600, lambda x, y: pathd(x, y) < 9 and slope(x, y) < 0.7, 0.07, 0.26, sink=0.04, lay=1, lim=40, solid=False, cull=4500, path=-0.9, clear=0.25)
scatter("rock_slab", 1500, lambda x, y: pathd(x, y) < 10 and slope(x, y) < 0.7, 0.04, 0.16, sink=0.02, lay=1, lim=40, solid=False, cull=4500, path=-0.9, clear=0.25)
scatter("bush_dry", 2200, lambda x, y: 0.5 < pathd(x, y) < 10 and slope(x, y) < 0.6 and lz(x, y, 9), 0.10, 0.34, sink=0.02, solid=False, cull=6000, path=0.3, clear=0.3)
scatter("bricks", 90, lambda x, y: village(x, y) and pathd(x, y) < 12, 0.35, 0.9, sink=0.03, solid=False, cull=7000, path=0.3)

# ---- who is where ----
def post(x, y, yaw, kind="", z=None, gun="ak", body=None, floor=None):
    """kind: h holds his post, r a roof or tower, l a lookout, b in the reserve, g at the gate, i the commander's own, s asleep to noise (inside)."""
    out["posts"].append(dict(p=[x * 100, y * 100, (gz(x, y) if z is None else z) * 100 + 30], yaw=yaw, kind=kind, gun=gun, body=body if body is not None else R.randrange(8)))
def roof(nm, dx, dy, z, yaw, kind="hr", gun="ak"):
    h = [q for q in P.HOUSES if q[0] == nm][0]; a, b = turn(dx, dy, h[4]); post(h[2] + a, h[3] + b, yaw, kind, gz(h[2], h[3]) + z, gun)
def window(nm, i, gun="ak", kind="hw"):      # at a window, looking out of it
    h = [q for q in P.HOUSES if q[0] == nm][0]; w = H[h[1]]["windows"][i]; a = math.radians(w[3]); x, y = w[0] - 0.75 * math.cos(a), w[1] - 0.75 * math.sin(a); u, v = turn(x, y, h[4]); post(h[2] + u, h[3] + v, h[4] + w[3], kind, gz(h[2], h[3]) + (3.06 if w[2] > 3 else 0.06), gun)
def inside(nm, room, yaw, kind="h", gun="ak", dx=0, dy=0):
    r = [q for q in rooms_w if q[0] == nm and q[1] == room][0]; post(r[2] + dx, r[3] + dy, yaw, kind, r[4], gun)
roof("P", 4, 3, 3.1, 180, gun="svd"); post(-129, -48, 200); inside("P", "kitchen", 200, "", dy=0.75, dx=0.5)
roof("A", 2.5, 0, 3.1, 180, gun="pkm"); post(-70, -1, 180, "h"); inside("B", "hall", 180, ""); inside("A", "back", 180, ""); roof("D", -2.2, 0, 3.1, 200); inside("D", "upper", 200, "h"); post(-22, 5, 190); inside("E", "front", 180, ""); roof("E", 2, 0, 3.1, 190, gun="rpg"); post(-2, 8, 180); inside("F", "sleep", 200, ""); inside("H", "ground", 200, ""); roof("H", -2.2, 0, 3.1, 190); post(22, 5, 185); roof("K", 2, 0, 3.1, 190, gun="svd"); inside("J", "hall", 200, ""); post(45, -8, 180); inside("K", "front", 190, "")
# (the men at windows: the lanes are watched from inside)
window("A", 0); window("C", 0); window("D", 4); window("E", 1); window("G", 0); window("I", 0); window("H", 3, "svd"); window("K", 1); window("L", 0); window("V7", 1); inside("V3", "front", 200, "")
# the post at the ford, and the farm across the gully: held by men who were told a helicopter might come
post(-184.2, -20.2, 185, "ht"); post(-181, -16.5, 200, "ht"); post(-187, -13, 190, "ht"); post(-178, 14, 200, "")
post(56, 121, 210, "hx", gun="pkm"); post(72, 121, 215, "hx"); post(41, 131, 200, "x"); post(20, 148.5, 200, "hx"); post(47, 149, 200, "x"); post(60, 154, 200, "hx", gun="svd"); inside("R", "shed", 180, "x") if any(q[0] == "R" for q in rooms_w) else post(56, 100, 200, "x")
post(60, -4, 180, "hg", gun="pkm"); post(63, 5, 180, "hg"); post(76.5, 0, 180, "g"); post(78, 8.5, 180, "g")
for (x, y), yw, gn in (((x0, y0), 200, "ak"), ((x0, y1), 170, "pkm"), ((x1, y0), 270, "ak"), ((x1, y1), 90, "svd")): post(x + (-0.9 if yw in (200, 170) else 0), y, yw, "hrl", cz + 4.8, gn)
post(84, -4, 180); post(88, 20, 200); post(99, -13, 180); post(106, 11, 190, "h"); post(110, 26, 200); inside("BARR", "bunks", 180, "b", dx=1); inside("BARR", "bunks", 180, "b", dx=-1); inside("BARR", "armoury", 180, "b"); inside("STORE", "cache", 200, "b", dx=1); inside("GUEST", "front", 180, "b")
inside("MAIN", "hall", 180, "hi", dx=-1, dy=-2); inside("MAIN", "guards", 180, "i"); inside("MAIN", "kitchen", 180, "i"); inside("MAIN", "landing", 180, "hi", dy=-1, dx=1); inside("MAIN", "bedroom", 200, "hi"); hz = mz + 3.36; post(112.6, -3, 180, "hri", hz, "pkm"); post(112.8, 6.5, 180, "hri", hz)
pt = lambda pts: [[x * 100, y * 100, gz(x, y) * 100] for x, y in pts]
out["patrols"] = [dict(pts=pt([(-150, -62), (-151, -30), (-149, -4), (-151, 30), (-149, -4), (-151, -30)]), men=2), dict(pts=pt([(-128, -5), (-104, -10), (-84, -4), (-74, 2), (-84, -4), (-104, -10)]), men=2),
                  dict(pts=pt([(-48, -6), (-46, -24), (-28, -48), (-4, -40), (14, -30), (34, -20), (54, -2), (34, 0), (14, 4), (-4, 4), (-24, -4)]), men=2), dict(pts=pt([(-24, -4), (-14, 26), (6, 26), (28, 32), (34, 0), (14, 4), (-4, 4)]), men=2), dict(pts=pt([(40, 62), (70, 64), (100, 62), (104, 50), (100, 62), (70, 64)]), men=2)]
out["civs"] = [dict(home=[x * 100, y * 100], yaw=yw, shelter=[sx * 100, sy * 100], stay=st, look=lk) for x, y, yw, sx, sy, st, lk in ((-64, 24, 180, -51, 21, 0, 0), (-33, -34, 90, -33, -36, 1, 1), (12, -46, 0, 8, -46, 1, 2), (22, 21, 180, 22, 16, 0, 0), (-120, -54, 200, -118, -48, 0, 0), (-6, 36, 200, -2, 34, 0, 3), (-116, 32, 160, -120, 40, 1, 0), (-42.2, 4.1, 191 + 90, -51, 20, 0, 4))]      # (looks: 0 man, 1 woman, 2 the elder, 3 the other woman, 4 the shopkeeper, behind his stall)
# the living animals (animals.py, ZSSealAnimal): the goats round their pens, a donkey by the cart and one at the pump, the village's dogs. "at" is where one belongs, "r" how far it strays.
T6 = random.Random(616)
for kind, x, y, yw in (("donkey", -92.5, 4.5, 200), ("donkey", 8.5, 31, 250), ("dog", -57, 12, 120), ("dog", 17, -8, 30), ("dog", -112, -60, 300)):
    for r_ in range(60):
        a, b = x + T6.uniform(-1, 1) * r_ * 0.12, y + T6.uniform(-1, 1) * r_ * 0.12
        if free(a, b, 1.0) and slope(a, b) < 0.25: beasts.append((kind, a, b, yw, T6.uniform(0.95, 1.05), a, b)); blocked.append((a, b, 0.6, 0.6)); break
    else: print("NO ROOM for", kind, x, y)
# ... and hens scratching about by the lived-in houses, in twos and threes (hen.py), on dice of their own.
T7 = random.Random(717); hens = 0
for i, h in enumerate(VILL):
    if i % 3 == 2: continue
    q = beside(h, 1.0, 4.5, 0.7)
    if not q: continue
    for k in range(2 + T7.randrange(3)):
        a = T7.uniform(0, 6.283); d = T7.uniform(0.4, 1.6); u, v = q[0] + math.cos(a) * d, q[1] + math.sin(a) * d
        if free(u, v, 0.3) and slope(u, v) < 0.25: beasts.append(("hen", u, v, T7.uniform(0, 360), T7.uniform(0.88, 1.08), q[0], q[1])); hens += 1
print("hens:", hens)
out["animals"] = [dict(kind=k, p=pt([(x, y)])[0], yaw=round(yw), s=round(s, 3), at=[round(cx * 100), round(cy * 100)], r=dict(goat=650, donkey=350, dog=1100, hen=420)[k]) for k, x, y, yw, s, cx, cy in beasts]
out["ammo"] = [[x * 100, y * 100, gz(x, y) * 100] for x, y in ((-68, -6.5), (57, -6), (101.3, 15.6), (92, -17.5), (90, 72))]
pts = out["points"]; pts["lz"] = [P.LZ[0] * 100, P.LZ[1] * 100, gz(*P.LZ) * 100, 25]; sx, sy = P.LZ[0] + 7.5, P.LZ[1] + 6.5; pts["start"] = [sx * 100, sy * 100, gz(sx, sy) * 100, 25]; pts["extract"] = [P.EXTRACT[0] * 100, P.EXTRACT[1] * 100, gz(*P.EXTRACT) * 100, 200]
pts["gate"] = [gx * 100, gy * 100, cz * 100]; pts["house"] = [109 * 100, 0.4 * 100, cz * 100]; pts["village"] = [-60 * 100, -2 * 100, gz(-60, -2) * 100]; pts["compound"] = [x0 * 100, x1 * 100, y0 * 100, y1 * 100]; pts["eastgate"] = [105 * 100, 44 * 100, gz(105, 44) * 100]
extra = [q for q in rooms_w if (q[0], q[1]) in (("BARR", "armoury"), ("K", "back"), ("P", "sleep"))]; out["loot"] = [dict(p=[q[2] * 100, q[3] * 100, q[4] * 100], kind=k) for q, k in zip(extra, ("phone", "drive", "maps"))]
# where the counter-attack comes from: up the valley track in trucks, out of the gully, over the east shoulder
out["waves"] = [dict(p=pt([w_])[0], n=c) for w_, c in (((150, 116), 5), ((-60, 190), 5), ((20, 262), 5), ((100, 200), 5), ((-20, 20), 4),
                (((40, 92)), 5), ((112, 168), 5), ((-34, 146), 5), ((30, 236), 6))]      # (from the sixth: the four sides of the farm)
pts["mark"] = [27 * 100, 158 * 100, gz(27, 158) * 100, 200]; pts["radio"] = [129.2 * 100, -12 * 100, gz(129.2, -12) * 100]; pts["farm"] = [34 * 100, 165 * 100, 34 * 100]
cr = [q for q in rooms_w if q[0] == "STORE" and q[1] == "cache"][0]; pts["cache"] = [cr[2] * 100, cr[3] * 100, cr[4] * 100]
# ---- our own plants (plants.py) where the stand-in grass was put: reeds where water ran, ripe wheat in three plots, tussock and scrub on the rest.
# Their own dice, last of all: nothing else in the valley moves.
T5 = random.Random(515); KINDS = {"tussock": "abcaab", "thorn": "aabbc", "reed": "aab", "wheat": "aab"}; WHEAT = ((5, 26, 74), (2, 44, 92), (4, -98, -58)); grown = {}
def plant(kind, x, y, z, yaw, s):
    k = "tr_%s_%s_l" % (kind, T5.choice(KINDS[kind])); inst.setdefault((A + k, False, "{}", 9000 if kind in ("reed", "wheat") else 6500, False), []).append([round(v, 2) for v in (x * 100, y * 100, z, yaw, 0, 0)] + [round(s * T5.uniform(0.9, 1.1), 3) for _ in range(3)]); grown[kind] = grown.get(kind, 0) + 1
wet = lambda x, y: min(float(P.seg_dist(np.array(x), np.array(y), q, np)[0]) for q in (P.DITCH, P.GULLY))
def crop(x, y, m=0.0): return any(int(K[int(x + I), int(y + I)]) == k == int(K[int(x + I - 1.2), int(y + I)]) == int(K[int(x + I + 1.2), int(y + I)]) and lo - m < y < hi + m for k, lo, hi in WHEAT) and inF(x, y)
for k_ in [k for k in inst if k[0] == GR]:
    for t_ in inst.pop(k_):
        x, y = t_[0] / 100, t_[1] / 100; w = wet(x, y); s = t_[6]
        if crop(x, y): continue
        if w < 1.7 and T5.random() < 0.42: plant("reed", x, y, t_[2], t_[3], 0.55 + 0.45 * s)
        elif inF(x, y) or w < 4: plant("tussock", x, y, t_[2], t_[3], 0.45 + 0.6 * s)
        else: plant("thorn" if T5.random() < 0.34 else "tussock", x, y, t_[2], t_[3], 0.5 + 0.7 * s)
for k_, lo, hi in WHEAT:
    for i_ in range(int(102 / 0.6)):
        for j_ in range(int((hi - lo) / 0.6)):
            x, y = P.FIELDS[0] + i_ * 0.6 + T5.gauss(0, 0.12), lo + j_ * 0.6 + T5.gauss(0, 0.12)
            if not (P.FIELDS[0] + 2 < x < P.FIELDS[1] - 2) or int(K[int(x + I), int(y + I)]) != k_ or not crop(x, y): continue
            thin = 0.5 + 0.5 * math.sin(x * 0.61 + 1.3 * math.sin(y * 0.23)) * math.sin(y * 0.37 + k_)
            if T5.random() < 0.05 + 0.25 * (thin < 0.18) or not free(x, y, 0.5) or pathd(x, y) < 0.7: continue
            plant("wheat", x, y, gz(x, y) * 100 - 1, round(T5.uniform(0, 360), 1), 0.92 + 0.16 * thin)
print("plants", grown)
out["inst"] = [dict(m=k[0], c=int(k[1]), mats=json.loads(k[2]), cull=k[3], sh=int(k[4]), t=v) for k, v in inst.items()]; out["rooms"] = rooms_w
json.dump(out, open(ROOT + "/Content/ZS/Seal/valley.json", "w"), separators=(",", ":"))
print("groups", len(inst), "pieces", sum(map(len, inst.values())), "terrace walls", n, "posts", len(out["posts"]), "+", sum(p["men"] for p in out["patrols"]), "rooms", len(rooms_w)); print({k[0].rsplit("_", 0)[0].split("/")[-1]: len(v) for k, v in inst.items() if len(v) > 20})
from PIL import Image, ImageDraw
im = Image.open(ROOT + "/Saved/Blender/Valley/preview.png").resize((1418, 1418)); d = ImageDraw.Draw(im); q = lambda x, y: ((y / 100 + I) * 2, (I - x / 100) * 2)
for k, v in inst.items():
    c = (30, 90, 30) if "tree" in k[0] or "bush" in k[0] else (60, 60, 70) if "rock" in k[0] else (240, 230, 200)
    if "Grass" in k[0] or "small" in k[0]: continue
    for t in v: a, b = q(t[0], t[1]); d.ellipse((a - 2, b - 2, a + 2, b + 2), fill=c)
for p in out["posts"]: a, b = q(*p["p"][:2]); d.ellipse((a - 4, b - 4, a + 4, b + 4), fill=(255, 40, 40))
for p in out["patrols"]: d.line([q(*v[:2]) for v in p["pts"]], fill=(255, 120, 0), width=2)
im.save(ROOT + "/Saved/Blender/Valley/layout.png")
