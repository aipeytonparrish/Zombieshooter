"""Dead City's added streets (/Game/ZS/Maps/L_Expedition): paved roads down the long open corridors (RoadPack01
strips fitted to the ground, a gap left where the ground is too broken), more buildings on the empty lots (rows of ruined houses and
shops with alleys between), street furniture along the streets (street and power poles, signs, bins, bags, hydrants,
bus stops, billboards) and a fenced edge round the operation area (chain-link with wire, concrete wall runs,
watchtowers), so the town reads as a city and the way out is plainly shut.

Everything goes into one AZSKitInstances actor labelled "ZSCityFill" (one instanced mesh per piece), replacing an
earlier one; only L_Expedition is saved (the PostApocalypticPack city it sits on is never saved). Placement is by traces
against that city, with a fixed seed: the same streets every run. Re-run after create_expedition_map.py.
Set ZS_FILL_DRY=1 to count without saving.
"""
import collections
import math
import os
import random
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAP = "/Game/ZS/Maps/L_Expedition"
OP_MIN = (-30000.0, -36000.0)
OP_MAX = (42000.0, 34000.0)
LZ = (30000.0, -8250.0)
DRY = os.environ.get("ZS_FILL_DRY", "") == "1"
PA = "/Game/PostApocalypticPack/Models/"
NY = "/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets/"

V = unreal.Vector
rng = random.Random(20261215)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level(MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
les.set_current_level_by_name("L_Expedition")
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("ZSCityFill"):
        eas.destroy_actor(a)

# ---------------------------------------------------------------- meshes
_mesh = {}


def mesh(path):
    """(mesh, min, size) for an asset path without the object suffix."""
    if path not in _mesh:
        name = path.split("/")[-1]
        m = unreal.load_asset(path + "." + name)
        if not m:
            raise RuntimeError("missing mesh " + path)
        b = m.get_bounding_box()
        _mesh[path] = (m, b.min, V(b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z), b.max)
    return _mesh[path]


inst = collections.defaultdict(list)
NO_COLLIDE = set()
NO_SHADOW = set()


def put(path, x, y, z, yaw, pitch=0.0, scale=1.0):
    mesh(path)
    inst[path].append(unreal.Transform(V(x, y, z), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw), V(scale, scale, scale)))


# ---------------------------------------------------------------- world queries
def trace(x, y, z0=30000.0, z1=-30000.0):
    """(z, normal z, is landscape, mesh name) of the first thing below, or None."""
    hit = unreal.SystemLibrary.line_trace_single(world, V(x, y, z0), V(x, y, z1), unreal.TraceTypeQuery.ECC_VISIBILITY,
                                                 True, [], unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    t = hit.to_tuple()
    actor, comp = t[9], t[10]
    cls = actor.get_class().get_name() if actor else ""
    name = cls
    if isinstance(comp, unreal.StaticMeshComponent) and comp.static_mesh:
        name = comp.static_mesh.get_name()
    return (t[4].z, t[7].z, "Landscape" in cls, name)


def side(x, y, z, yaw, dist):
    """Distance to a wall along yaw at chest height (None if clear within dist)."""
    r = math.radians(yaw)
    a = V(x, y, z + 110)
    b = V(x + math.cos(r) * dist, y + math.sin(r) * dist, z + 110)
    hit = unreal.SystemLibrary.line_trace_single(world, a, b, unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    t = hit.to_tuple()
    return t[3] if abs(t[7].z) < 0.4 else None


SKIP_CLASSES = ("Landscape", "Foliage", "Volume", "Light", "Fog", "Sky", "Atmosphere", "PostProcess", "Cloud", "PlayerStart",
                "WorldSettings", "Brush", "Info", "Reflection", "Decal", "Emitter", "Niagara")
try:
    OBJ = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2]
except AttributeError:
    OBJ = [unreal.ObjectTypeQuery.WORLD_STATIC, unreal.ObjectTypeQuery.WORLD_DYNAMIC]


def blocked(cx, cy, cz, ex, ey, ez):
    hits = unreal.SystemLibrary.box_overlap_actors(world, V(cx, cy, cz), V(ex, ey, ez), OBJ, None, [])
    for a in hits or []:
        if not any(k in a.get_class().get_name() for k in SKIP_CLASSES):
            return True
    return False


placed = []   # (x, y, radius) of everything big we add


def clear_of_placed(x, y, r):
    return all(math.hypot(x - px, y - py) > r + pr for px, py, pr in placed)


def in_area(x, y, inset):
    return OP_MIN[0] + inset < x < OP_MAX[0] - inset and OP_MIN[1] + inset < y < OP_MAX[1] - inset


# ---------------------------------------------------------------- 0. roads down the long open corridors
ROAD = "/Game/RoadPack01/Meshes/SM_Road13"   # 7 m x 20.7 m, long along its Y
roads = []        # (x0, y0, x1, y1) footprints, for the buildings and props after
ROAD_HALF = 350.0
ROAD_SCALE = 0.5


def road_at(x, y, pad=0.0):
    return any(r[0] - pad <= x <= r[2] + pad and r[1] - pad <= y <= r[3] + pad for r in roads)


def land(x, y):
    t = trace(x, y)
    if not t or not t[2] or t[1] < 0.93:
        return None
    return t[0]


def corridor_runs(along_x, fixed, lo, hi, step=200.0):
    """Runs of a 7 m strip clear across (landscape, not steep) along a line: [(start, end, [(s, zl, zc, zr)])]."""
    runs, cur = [], []
    s_ = lo
    while s_ <= hi:
        pts = []
        for off in (-ROAD_HALF - 60, 0.0, ROAD_HALF + 60):
            x, y = (s_, fixed + off) if along_x else (fixed + off, s_)
            pts.append(land(x, y))
        ok = all(z is not None for z in pts) and max(pts) - min(pts) < 60 and in_area(*((s_, fixed) if along_x else (fixed, s_)), 2500) \
            and math.hypot((s_ if along_x else fixed) - LZ[0], (fixed if along_x else s_) - LZ[1]) > 4000
        if ok:
            cur.append((s_, pts[0], pts[1], pts[2]))
        elif cur:
            runs.append(cur)
            cur = []
        s_ += step
    if cur:
        runs.append(cur)
    return [(r[0][0], r[-1][0], r) for r in runs if r[-1][0] - r[0][0] >= 5000]


def lay_road(along_x, fixed, samples):
    """Tile 20.7 m pieces along a run; each fitted to its ground (pitch and roll), skipped where it would float."""
    m, mn, size, mx = mesh(ROAD)
    seg = size.y * ROAD_SCALE - 2.0   # half-length pieces: they follow an uneven valley floor better
    n_ok = 0
    s0 = samples[0][0]
    s_end = samples[-1][0]
    while s0 + seg <= s_end:
        pts = [p for p in samples if s0 <= p[0] <= s0 + seg]
        if len(pts) < seg / 200.0 - 1:
            s0 += seg
            continue
        # Least squares z = a + b*u + c*v over the three lines (v = -1, 0, +1 across).
        rows = []
        for (u, zl, zc, zr) in pts:
            uu = u - (s0 + seg * 0.5)
            rows += [(uu, -(ROAD_HALF + 60), zl), (uu, 0.0, zc), (uu, ROAD_HALF + 60, zr)]
        n = len(rows)
        su = sum(r[0] for r in rows); sv = sum(r[1] for r in rows); sz = sum(r[2] for r in rows)
        suu = sum(r[0] ** 2 for r in rows); svv = sum(r[1] ** 2 for r in rows)
        suz = sum(r[0] * r[2] for r in rows); svz = sum(r[1] * r[2] for r in rows)
        # u and v are centred and independent here, so the fit splits per axis.
        a = sz / n
        b = (suz - su * a) / max(suu - su * su / n, 1.0)
        c = (svz - sv * a) / max(svv - sv * sv / n, 1.0)
        resid = max(abs(r[2] - (a + b * r[0] + c * r[1])) for r in rows)
        if os.environ.get("ZS_FILL_DIAG"):
            zs.log("ROADSEG resid %.0f slope %.3f cross %.3f n %d" % (resid, b, c, len(pts)))
        if resid > 22.0 or abs(b) > 0.12 or abs(c) > 0.08:
            s0 += seg
            continue
        cx, cy = (s0 + seg * 0.5, fixed) if along_x else (fixed, s0 + seg * 0.5)
        d = V(1, 0, 0) if along_x else V(0, 1, 0)
        e = V(0, 1, 0) if along_x else V(1, 0, 0)
        fwd = V(d.x, d.y, b)
        right = V(e.x, e.y, c)
        rot = unreal.MathLibrary.make_rot_from_yz(fwd, unreal.MathLibrary.cross_vector_vector(right, fwd) if not along_x else unreal.MathLibrary.cross_vector_vector(fwd, right))
        # Keep it up: the mesh's own Z must point up whatever the cross product's handedness.
        up = unreal.MathLibrary.get_up_vector(rot)
        if up.z < 0:
            rot = unreal.MathLibrary.make_rot_from_yz(fwd, V(-up.x, -up.y, -up.z))
        # A little sunk: where the ground rises through it, it reads as dirt over broken asphalt (not a floating slab).
        inst[ROAD].append(unreal.Transform(V(cx, cy, a - min(resid * 0.4, 8.0)), rot, V(1, ROAD_SCALE, 1)))
        mesh(ROAD)
        x0, x1 = (s0, s0 + seg) if along_x else (fixed - ROAD_HALF, fixed + ROAD_HALF)
        y0, y1 = (fixed - ROAD_HALF, fixed + ROAD_HALF) if along_x else (s0, s0 + seg)
        roads.append((x0, y0, x1, y1))
        n_ok += 1
        s0 += seg
    return n_ok


cands = []
for along_x in (True, False):
    lo_f, hi_f = (OP_MIN[1], OP_MAX[1]) if along_x else (OP_MIN[0], OP_MAX[0])
    lo_s, hi_s = (OP_MIN[0], OP_MAX[0]) if along_x else (OP_MIN[1], OP_MAX[1])
    f = lo_f + 3000
    while f < hi_f - 3000:
        for (a_, b_, smp) in corridor_runs(along_x, f, lo_s + 2500, hi_s - 2500, 150.0):
            cands.append((b_ - a_, along_x, f, a_, b_, smp))
        f += 400
cands.sort(key=lambda c: -c[0])
chosen = []
for (length, along_x, f, a_, b_, smp) in cands:
    # Parallel roads at least 30 m apart where they run side by side; at most 16 roads.
    clash = any(ax == along_x and abs(cf - f) < 3000 and not (b_ < ca or a_ > cb) for (ax, cf, ca, cb) in chosen)
    if clash:
        continue
    chosen.append((along_x, f, a_, b_))
    lay_road(along_x, f, smp)
    if len(chosen) >= 24:
        break
for (ax, cf, ca, cb) in chosen[:6]:
    zs.log("ROAD at %s" % ("%.0f %.0f" % ((ca + cb) * 0.5, cf) if ax else "%.0f %.0f" % (cf, (ca + cb) * 0.5)))
zs.log("city fill: %d roads, %d road pieces (from %d corridors)" % (len(chosen), len(inst[ROAD]), len(cands)))

# ---------------------------------------------------------------- 1. buildings on the empty lots
BUILDINGS = [  # (path, weight)
    (PA + "Buildings/SM_building1", 3), (PA + "Buildings/SM_building1-variant1", 3), (PA + "Buildings/SM_building1-variant2", 3),
    (PA + "Buildings/SM_building1-variant3", 3), (PA + "Buildings/SM_building2", 3), (PA + "Buildings/SM_building2-variant1", 3),
    (PA + "Buildings/SM_building2-variant2", 2), (PA + "Buildings/SM_building3-variant1", 3), (PA + "Buildings/SM_building4-variant1", 2),
    (PA + "Buildings/SM_building4-variant2", 3), (PA + "Buildings/SM_building4-variant3", 3), (PA + "Buildings/SM_building5-variant1", 3),
    (PA + "Buildings/SM_building5-variant2", 3), (PA + "Buildings/SM_building6-varian1", 2), (PA + "Buildings/SM_building6-variant2", 3),
    (PA + "Buildings/SM_building7-variant1", 3), (PA + "Buildings/SM_building9", 2), (PA + "Buildings/SM_building9-variation1", 2),
    (PA + "Buildings/SM_slum4", 2), (PA + "Buildings/SM_slum1", 1), (PA + "Buildings/SM_slum3", 1),
]
BW = [w for _, w in BUILDINGS]


def try_building(x, y, path, yaw):
    m, mn, size, mx = mesh(path)
    # Half extents of the turned footprint (quarter turns only: the town's blocks line up with the axes).
    hx, hy = (size.x, size.y) if yaw % 180 == 0 else (size.y, size.x)
    hx, hy = hx * 0.5, hy * 0.5
    r = math.hypot(hx, hy)
    if not in_area(x, y, 2500 + r) or math.hypot(x - LZ[0], y - LZ[1]) < 7000 + r or not clear_of_placed(x, y, r + 350):
        return False
    if any(not (x + hx + 250 < r_[0] or x - hx - 250 > r_[2] or y + hy + 250 < r_[1] or y - hy - 250 > r_[3]) for r_ in roads):
        return False   # off the roads, with a pavement's width to spare
    zs_ = []
    for fx, fy in ((0, 0), (-1, -1), (1, -1), (-1, 1), (1, 1), (0, -1), (0, 1), (-1, 0), (1, 0)):
        t = trace(x + fx * hx, y + fy * hy)
        if not t or not t[2] or t[1] < 0.9:
            return False
        zs_.append(t[0])
    # Not on a slope: a building with a foundation below its floor (most variants) takes more.
    if max(zs_) - min(zs_) > (320 if mn.z < -80 else 160):
        return False
    z = min(zs_)
    if blocked(x, y, max(zs_) + 120 + size.z * 0.5, hx + 300, hy + 300, size.z * 0.5):
        return False   # something standing there (or too close: keep an alley)
    # The mesh's pivot is not at its footprint centre: put the bounds centre on (x, y).
    c = V((mn.x + mx.x) * 0.5, (mn.y + mx.y) * 0.5, 0)
    rad = math.radians(yaw)
    ox = c.x * math.cos(rad) - c.y * math.sin(rad)
    oy = c.x * math.sin(rad) + c.y * math.cos(rad)
    put(path, x - ox, y - oy, z - mn.z - 30.0, yaw)
    placed.append((x, y, r))
    return True


buildings = 0
cells = []
gx = OP_MIN[0] + 3000
while gx < OP_MAX[0] - 3000:
    gy = OP_MIN[1] + 3000
    while gy < OP_MAX[1] - 3000:
        cells.append((gx + rng.uniform(-500, 500), gy + rng.uniform(-500, 500)))
        gy += 1500
    gx += 1500
rng.shuffle(cells)
for (x, y) in cells:
    if buildings >= 80:
        break
    # A few tries a lot, smaller each time (a big ruin where it fits, else a house or a shack).
    ok = False
    picks = sorted(rng.choices([p for p, _ in BUILDINGS], BW, k=4), key=lambda p: -mesh(p)[2].x * mesh(p)[2].y)
    for path in picks:
        yaw = rng.choice([0, 90, 180, 270])
        if try_building(x, y, path, yaw):
            ok = True
            break
    if ok:
        buildings += 1
        # A neighbour along the same street (a row of shops with an alley between), now and then.
        for k in range(rng.randint(0, 2)):
            m, mn, size, mx = mesh(path)
            step = (size.x if yaw % 180 == 0 else size.y) + rng.uniform(450, 800)
            nx = x + (step * (k + 1) if yaw % 180 == 0 else 0)
            ny = y + (0 if yaw % 180 == 0 else step * (k + 1))
            p2 = rng.choices([p for p, _ in BUILDINGS], BW)[0]
            if try_building(nx, ny, p2, yaw):
                buildings += 1
zs.log("city fill: %d buildings" % buildings)

# ---------------------------------------------------------------- 2. the fenced edge
FENCE = PA + "Fence/SM_chainlink-fence-with-wire"
FENCE_D = PA + "Fence/SM_chainlink-fence-demaged"
WALL = PA + "GatesWallsBarriers/SM_concrete-wall1"
WIRE = PA + "Fence/SM_barbed-wire2"
TOWER = PA + "Buildings/SM_watchtower1"
BARRIER = PA + "GatesWallsBarriers/SM_concrete-barrier1"
TIRES = PA + "Props/SM_tire_pile"
fence_n = wall_n = towers = 0
INSET = 260.0
edges = [  # (start, end, inward normal)
    ((OP_MIN[0] + INSET, OP_MIN[1] + INSET), (OP_MAX[0] - INSET, OP_MIN[1] + INSET), (0, 1)),
    ((OP_MAX[0] - INSET, OP_MIN[1] + INSET), (OP_MAX[0] - INSET, OP_MAX[1] - INSET), (-1, 0)),
    ((OP_MAX[0] - INSET, OP_MAX[1] - INSET), (OP_MIN[0] + INSET, OP_MAX[1] - INSET), (0, -1)),
    ((OP_MIN[0] + INSET, OP_MAX[1] - INSET), (OP_MIN[0] + INSET, OP_MIN[1] + INSET), (1, 0)),
]
for (a, b, n) in edges:
    length = math.hypot(b[0] - a[0], b[1] - a[1])
    ux, uy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
    yaw = math.degrees(math.atan2(uy, ux))
    s = 0.0
    run_kind, run_left = "fence", rng.randint(10, 22)
    last_z = None
    since_tower = rng.uniform(0, 6000)
    while s < length:
        piece = WALL if run_kind == "wall" else (FENCE_D if rng.random() < 0.06 else FENCE)
        seg = 200.0 if run_kind == "wall" else 310.0
        cx, cy = a[0] + ux * (s + seg * 0.5), a[1] + uy * (s + seg * 0.5)
        t0 = trace(a[0] + ux * s, a[1] + uy * s)
        t1 = trace(a[0] + ux * (s + seg), a[1] + uy * (s + seg))
        tc = trace(cx, cy)
        s += seg
        run_left -= 1
        if run_left <= 0:
            run_kind = "wall" if run_kind == "fence" and rng.random() < 0.45 else "fence"
            run_left = rng.randint(6, 12) if run_kind == "wall" else rng.randint(10, 22)
        if not (t0 and t1 and tc):
            continue
        # Street level: the valley's ground, or a slab / road lying on it (flat and within reach of the last panel's
        # ground). Where a building stands on the line it is the wall there (the overlap test below).
        def street(t):
            return t[1] > 0.85 and (t[2] or (last_z is not None and abs(t[0] - last_z) < 150))
        if not (street(t0) and street(t1) and street(tc)):
            continue
        dz = t1[0] - t0[0]
        if abs(dz) > 140 or max(t0[0], t1[0], tc[0]) - min(t0[0], t1[0], tc[0]) > 160:
            continue   # too steep for a panel: the slope is its own edge
        ex, ey = (seg * 0.45, 14.0) if abs(ux) > 0.5 else (14.0, seg * 0.45)
        if blocked(cx, cy, max(t0[0], t1[0], tc[0]) + 190.0, ex, ey, 120.0):
            continue   # not through a wall, a car or a pole standing on the line
        last_z = tc[0]
        pitch = math.degrees(math.atan2(dz, seg))
        base = min(t0[0], t1[0], tc[0]) - 15.0
        # Pieces are modelled along X from their pivot's middle (bounds centred): place the bounds centre.
        m, mn, size, mx = mesh(piece)
        px = (mn.x + mx.x) * 0.5
        put(piece, cx - ux * px, cy - uy * px, (t0[0] + t1[0]) * 0.5 - mn.z - 15.0, yaw, pitch)
        if piece == WALL:
            wall_n += 1
            for w in (-50.0, 50.0):   # wire along the top
                put(WIRE, cx + ux * w, cy + uy * w, (t0[0] + t1[0]) * 0.5 + 300.0, yaw, pitch)
        else:
            fence_n += 1
        since_tower += seg
        if since_tower > 13000:
            # A watchtower a few metres inside, with a barrier line and tyres at its foot.
            tx, ty = cx + n[0] * 650, cy + n[1] * 650
            tt = trace(tx, ty)
            if tt and tt[2] and tt[1] > 0.9 and clear_of_placed(tx, ty, 600) and not blocked(tx, ty, tt[0] + 600, 350, 350, 420):
                since_tower = 0.0
                put(TOWER, tx, ty, tt[0] - 10.0, yaw + 180)
                placed.append((tx, ty, 300))
                towers += 1
                for k in (-1, 1):
                    bx, by = tx + ux * k * 420 + n[0] * 260, ty + uy * k * 420 + n[1] * 260
                    tb = trace(bx, by)
                    if tb and tb[2]:
                        put(BARRIER, bx, by, tb[0] - 5.0, yaw)
                tb = trace(tx + n[0] * 380, ty + n[1] * 380)
                if tb and tb[2]:
                    put(TIRES, tx + n[0] * 380, ty + n[1] * 380, tb[0] - 5.0, rng.uniform(0, 360))
zs.log("city fill: edge %d fence panels, %d wall panels, %d watchtowers" % (fence_n, wall_n, towers))

# ---------------------------------------------------------------- 3. street furniture
POLES = [NY + "SM_StreetLight01", NY + "SM_StreetLight02", NY + "SM_StreetLight10", NY + "SM_StreetLight11",
         NY + "SM_StreetLight13", PA + "Props/SM_lamp-post", PA + "Props/SM_light-post"]
POWER = [PA + "Props/SM_eletrical-post1"]
SIGNS = [NY + "SM_StreetSign%02d" % i for i in (1, 8, 9, 10, 11, 12, 14, 17, 19, 20, 23, 26, 27, 29, 31)] + \
        [PA + "Props/SM_sign1", PA + "Props/SM_sign2", PA + "Props/SM_sign3", PA + "Props/SM_sign4"]
BINS = [NY + "SM_TrashCan01", NY + "SM_TrashCan02", NY + "SM_TrashCan04", NY + "SM_TrashCan05", NY + "SM_TrashCan06",
        NY + "SM_Trash01", NY + "SM_Trash02", NY + "SM_Trash03", PA + "Props/SM_tire_pile", PA + "Props/SM_barrels"]
LITTER = [NY + "SM_Trash04", NY + "SM_Trash05", NY + "SM_Trash06"]
SMALL = [NY + "SM_Hydrant01", NY + "SM_Hydrant02", NY + "SM_MailBox", NY + "SM_ElectricityBox", NY + "SM_Bench01",
         NY + "SM_Bench02"]
BIG = [NY + "SM_BusStop01", NY + "SM_BusStop02", NY + "SM_Bilboard02", NY + "SM_Bilboard04", PA + "Props/SM_billboard1",
       PA + "Props/SM_billboard2", NY + "SM_StreetGuardrail01"]
NO_COLLIDE.update(LITTER)
NO_SHADOW.update(LITTER + SIGNS + SMALL + [NY + "SM_Trash01", NY + "SM_Trash02", NY + "SM_Trash03"])
spaced = collections.defaultdict(list)   # kind -> [(x, y)]
counts = collections.Counter()
WANT = {"pole": 70, "power": 45, "sign": 80, "bin": 170, "litter": 120, "small": 60, "big": 18}
GAP = {"pole": 2200, "power": 2800, "sign": 1500, "bin": 500, "litter": 300, "small": 1200, "big": 3500}


def far_from(kind, x, y):
    return all(math.hypot(x - px, y - py) > GAP[kind] for px, py in spaced[kind])


tries = 0
while tries < 60000 and any(counts[k] < WANT[k] for k in WANT):
    tries += 1
    x = rng.uniform(OP_MIN[0] + 1500, OP_MAX[0] - 1500)
    y = rng.uniform(OP_MIN[1] + 1500, OP_MAX[1] - 1500)
    t = trace(x, y)
    if not t or not t[2] or t[1] < 0.94 or math.hypot(x - LZ[0], y - LZ[1]) < 3500:
        continue   # streets and yards are the valley's ground (the town has no paved roads)
    # Beside a building: the nearest wall within 9 m (a street, not an open field).
    best, best_yaw = None, 0.0
    for k in range(8):
        yaw = k * 45.0
        d = side(x, y, t[0], yaw, 900.0)
        if d is not None and (best is None or d < best):
            best, best_yaw = d, yaw
    if best is None or best < 60:
        continue
    kinds = [k for k in WANT if counts[k] < WANT[k]]
    kind = rng.choice(kinds)
    away = best_yaw + 180.0
    r = math.radians(best_yaw)
    # How far from the wall it stands: bins and bags against it, poles at the kerb line, big things clear of it.
    want_d = {"bin": 45, "litter": 90, "small": 120, "sign": 220, "pole": 260, "power": 320, "big": 420}[kind]
    if best < want_d + 40:
        continue
    px, py = x + math.cos(r) * (best - want_d), y + math.sin(r) * (best - want_d)
    tp = trace(px, py)
    if not tp or not tp[2] or abs(tp[0] - t[0]) > 60:
        continue
    if not far_from(kind, px, py):
        continue
    path = rng.choice({"pole": POLES, "power": POWER, "sign": SIGNS, "bin": BINS, "litter": LITTER, "small": SMALL, "big": BIG}[kind])
    m, mn, size, mx = mesh(path)
    if kind == "big":
        # Long side along the wall, standing clear of everything.
        yaw = best_yaw + (90.0 if size.x >= size.y else 0.0)
        if blocked(px, py, tp[0] + 60 + size.z * 0.5, max(size.x, size.y) * 0.5 + 40, max(size.x, size.y) * 0.5 + 40, size.z * 0.5) or not clear_of_placed(px, py, 500):
            continue
        placed.append((px, py, max(size.x, size.y) * 0.5))
    elif kind in ("pole", "power", "sign"):
        yaw = away + (90.0 if size.y > size.x * 1.5 else 0.0)   # the arm / face out over the street
    else:
        yaw = rng.uniform(0, 360)
    if kind in ("big", "power") and road_at(px, py, 100):
        continue   # not standing in the road
    put(path, px, py, tp[0] - mn.z - 4.0 + (20.0 if road_at(px, py) else 0.0), yaw)
    spaced[kind].append((px, py))
    counts[kind] += 1
zs.log("city fill: props %s (%d tries)" % (dict(counts), tries))

# ---------------------------------------------------------------- materials
# Every piece here is drawn instanced; the game's own edge fence (SpawnEdgeFence, for maps with no fill) uses these two.
EDGE_EXTRA = [PA + "Fence/SM_chainlink-fence-with-wire", PA + "GatesWallsBarriers/SM_concrete-barrier1"]
flagged = zs.flag_for_instancing([mesh(p)[0] for p in list(inst.keys()) + EDGE_EXTRA])
zs.log("city fill: %d materials flagged for instancing" % flagged)
paint = unreal.load_asset("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint")
if paint and not paint.get_editor_property("used_with_nanite"):
    paint.set_editor_property("used_with_nanite", True)
    unreal.MaterialEditingLibrary.recompile_material(paint)
    zs.eal.save_loaded_asset(paint)
    zs.log("M_ZS_Paint flagged for Nanite")

# ---------------------------------------------------------------- the actor
total = sum(len(v) for v in inst.values())
if DRY:
    zs.log("dry run: %d pieces in %d meshes, not saved" % (total, len(inst)))
else:
    actor = eas.spawn_actor_from_class(unreal.ZSKitInstances, V(0, 0, 0), unreal.Rotator(0, 0, 0))
    actor.set_actor_label("ZSCityFill")
    actor.set_folder_path("CityFill")
    actor.tags = [unreal.Name("ZSCityFill")]   # the game then adds no edge fence of its own (SpawnEdgeFence)
    batches = []
    for path, transforms in inst.items():
        b = unreal.ZSKitBatch()
        b.set_editor_property("mesh", mesh(path)[0])
        b.set_editor_property("instances", transforms)
        b.set_editor_property("collide", path not in NO_COLLIDE)
        b.set_editor_property("cast_shadow", path not in NO_SHADOW)
        batches.append(b)
    actor.set_editor_property("batches", batches)
    les.save_current_level()
    zs.log("city fill: %d pieces in %d instanced meshes, saved %s" % (total, len(batches), MAP))
