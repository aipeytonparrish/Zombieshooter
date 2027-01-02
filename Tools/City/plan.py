"""The two cities, drawn as plans and written to Content/ZS/Seal/city.json and roof.json (metres here, centimetres there).

    python Tools/City/plan.py            both
    python Tools/City/plan.py city       one; --png also writes Saved/City/<name>.png, the plan from above

city: an Afghan city on a cold grey morning (mission 2). Blocks of houses round yards, a bazaar on an open square, an avenue.
roof: another city, paler and taller, at dusk (mission 3). One long street with the bomb in it, seen from a roof.

A plan is streets (lines x = and y =), the blocks between them, houses set side by side round every block facing its streets, then
what lives on it: a graph of pavements for the crowd, closed loops for the cars, signals, parked cars, stalls. AZSSealMap builds the
things, AZSCityLife moves the people and the cars.
"""
import json, math, os, random, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
BL = "/Game/ZS_Imported/City/Blocks/"; PR = "/Game/ZS_Imported/City/Props/"; SEAL = "/Game/ZS_Imported/Seal/"
KERB = 0.15
BLOCKS = json.load(open(ROOT + "/Tools/City/blocks.json")) if os.path.exists(ROOT + "/Tools/City/blocks.json") else {}

# ---- What houses there are (Tools/City/blocks.py makes the meshes): name, width along the street, depth, height. ----
KITS = {
    "city": [("a1", 9, 11, 7.2), ("a2", 11, 11, 10.4), ("a3", 8, 11, 10.4), ("a4", 13, 11, 13.6), ("a5", 10, 11, 7.2), ("a6", 15, 11, 10.4), ("a7", 7, 11, 7.2), ("a8", 12, 11, 16.8), ("a9", 9, 11, 13.6), ("a10", 16, 11, 7.2)],
    "roof": [("g1", 14, 13, 17.2), ("g2", 18, 13, 24.0), ("g3", 12, 13, 13.8), ("g4", 20, 13, 30.8), ("g5", 16, 13, 20.6), ("g6", 11, 13, 10.4), ("g7", 15, 13, 27.4), ("g8", 22, 13, 17.2)],
}
CORNER = {"city": [("k1", 12, 12, 10.4), ("k2", 12, 12, 13.6), ("k3", 12, 12, 7.2)], "roof": [("gk1", 14, 14, 20.6), ("gk2", 14, 14, 13.8), ("gk3", 14, 14, 27.4)]}


class Street:
    def __init__(s, at, road, walk, name=""):
        s.at, s.road, s.walk, s.name = at, road, walk, name      # (half of the carriageway + the pavement = where the houses begin)
    @property
    def half(s): return s.road / 2 + s.walk


class Plan:
    def __init__(s, name, seed, xs, ys, area):
        s.name, s.R, s.xs, s.ys, s.area = name, random.Random(seed), xs, ys, area
        s.inst, s.slabs, s.nodes, s.edges, s.loops, s.signals, s.parked, s.stand, s.doors = {}, [], [], [], [], [], [], [], []
        s.points, s.yards, s.houses, s.lights, s.rooms, s.ramps, s.posts, s.walls, s.dens, s.nests, s.roof = {}, [], [], [], [], [], [], [], [], [], None
        s.node_at = {}

    # ---- things
    def put(s, mesh, x, y, z=0.0, yaw=0.0, size=(1, 1, 1), solid=True, shadow=True, cull=0, mats=None, box=None, pitch=0.0, roll=0.0):
        k = (mesh, solid, shadow, cull, json.dumps(mats or {}, sort_keys=True), tuple(box) if box else None)
        s.inst.setdefault(k, []).append([round(x * 100, 1), round(y * 100, 1), round(z * 100, 1), round(yaw % 360, 1), round(pitch, 2), round(roll, 2)] + [round(v, 4) for v in size])

    def slab(s, x0, y0, x1, y1, z=KERB):
        s.slabs.append([round(v * 100, 1) for v in (x0, y0, x1, y1, z)])
        s.put(BL + "SM_slab", (x0 + x1) / 2, (y0 + y1) / 2, 0, 0, (x1 - x0, y1 - y0, 1), box=(1, 1, z))

    # ---- the walkers' graph
    def node(s, x, y, r=0.8):
        k = (round(x, 1), round(y, 1))
        if k not in s.node_at:
            s.node_at[k] = len(s.nodes); s.nodes.append([round(x * 100), round(y * 100), round(r * 100)])
        return s.node_at[k]

    def edge(s, a, b, sig=-1):
        if a != b and not any({a, b} == {e[0], e[1]} for e in s.edges): s.edges.append([a, b, sig])

    # ---- blocks
    def block(s, i, j):
        A, B, C, D = s.xs[i], s.xs[i + 1], s.ys[j], s.ys[j + 1]
        return A.at + A.road / 2, C.at + C.road / 2, B.at - B.road / 2, D.at - D.road / 2, A.walk, C.walk, B.walk, D.walk

    def row(s, x0, y0, x1, y1, face, depth, kit, gaps, yard):
        """Houses side by side from one end of a block's side to the other, their fronts on the line; gaps: the alleys."""
        L = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L; at = 0.0
        ins = (-math.cos(math.radians(face)), -math.sin(math.radians(face))); cuts = sorted(gaps); last = None
        while at < L - 0.05:
            g = [c for c in cuts if c[0] >= at - 0.01]
            end = g[0][0] if g else L
            if end - at < 0.3:
                at = g[0][1] if g else L; continue
            room = end - at
            fit = [k for k in kit if k[1] <= room + 0.01 and k[0] != last]
            if not fit: w, k = room, min(kit, key=lambda q: abs(q[1] - room))
            else:
                k = s.R.choice(fit); w = k[1]; left = room - w
                if 0 < left < min(q[1] for q in kit) * 0.82: w = room if room < k[1] * 1.3 else room / 2
            last = k[0]; mx = x0 + ux * (at + w / 2) + ins[0] * depth / 2; my = y0 + uy * (at + w / 2) + ins[1] * depth / 2
            s.house(k, mx, my, face, w / k[1], yard)
            at += w

    def house(s, k, x, y, face, stretch, yard):
        # (a mesh looks along its +x, as wide along y as the kit says)
        s.put(BL + "SM_" + k[0], x, y, KERB, face, (1, round(stretch, 4), 1), mats=None, box=(k[2], k[1], k[3]))
        s.houses.append(dict(kind=k[0], x=x, y=y, face=face, w=k[1] * stretch, d=k[2], h=k[3], yard=yard))

    def build_block(s, i, j, alleys):
        """A block: its slab of pavement, houses round its edge, a yard in the middle reached by alleys."""
        x0, y0, x1, y1, wa, wc, wb, wd = s.block(i, j); kit = KITS[s.name]; depth = kit[0][2]; cor = CORNER[s.name]; c = cor[0][1]
        s.slab(x0, y0, x1, y1)
        X0, Y0, X1, Y1 = x0 + wa, y0 + wc, x1 - wb, y1 - wd; yard = (X0 + depth, Y0 + depth, X1 - depth, Y1 - depth)
        for cx, cy, f in ((X0, Y0, 180), (X1, Y0, 270), (X1, Y1, 0), (X0, Y1, 90)):
            k = s.R.choice(cor); s.house(k, cx + (c / 2 if cx == X0 else -c / 2), cy + (c / 2 if cy == Y0 else -c / 2), f, 1.0, (i, j))
        sides = {"s": (X0 + c, Y0, X1 - c, Y0, 270), "n": (X0 + c, Y1, X1 - c, Y1, 90), "w": (X0, Y0 + c, X0, Y1 - c, 180), "e": (X1, Y0 + c, X1, Y1 - c, 0)}
        mid = s.node((yard[0] + yard[2]) / 2, (yard[1] + yard[3]) / 2, min(3.0, (yard[2] - yard[0]) / 5, (yard[3] - yard[1]) / 5))
        for nm, (ax, ay, bx, by, f) in sides.items():
            gaps = []
            for side, at, w in alleys:
                if side != nm: continue
                L = math.hypot(bx - ax, by - ay); g = at * L; gaps.append((g - w / 2, g + w / 2))
                ux, uy = (bx - ax) / L, (by - ay) / L; gx, gy = ax + ux * g, ay + uy * g; ox, oy = math.cos(math.radians(f)), math.sin(math.radians(f))
                out_w = {"s": wc, "n": wd, "w": wa, "e": wb}[nm] / 2
                a = s.node(gx + ox * out_w, gy + oy * out_w, 0.8); b = s.node(gx - ox * (depth + 1.5), gy - oy * (depth + 1.5), 0.7)
                s.edge(a, b); s.edge(b, mid); s.sidewalk.setdefault((i, j, nm), []).append(a); s.doors.append([round(gx * 100), round(gy * 100)])
            s.row(ax, ay, bx, by, f, depth, kit, gaps, (i, j))
        s.yards.append(dict(block=(i, j), rect=yard, mid=mid)); return yard

    sidewalk = None

    def walks(s, skip=()):
        """The pavements round every block, and the crossings between them."""
        nx, ny = len(s.xs) - 1, len(s.ys) - 1; cornerof = {}
        for i in range(nx):
            for j in range(ny):
                x0, y0, x1, y1, wa, wc, wb, wd = s.block(i, j)
                q = dict(sw=s.node(x0 + wa * .5, y0 + wc * .5, min(wa, wc) * .28), se=s.node(x1 - wb * .5, y0 + wc * .5, min(wb, wc) * .28),
                         ne=s.node(x1 - wb * .5, y1 - wd * .5, min(wb, wd) * .28), nw=s.node(x0 + wa * .5, y1 - wd * .5, min(wa, wd) * .28))
                cornerof[i, j] = q
                for nm, a, b in (("s", "sw", "se"), ("n", "nw", "ne"), ("w", "sw", "nw"), ("e", "se", "ne")):
                    via = [q[a]] + sorted(s.sidewalk.get((i, j, nm), []), key=lambda n: (s.nodes[n][0] - s.nodes[q[a]][0]) ** 2 + (s.nodes[n][1] - s.nodes[q[a]][1]) ** 2) + [q[b]]
                    for m, n in zip(via, via[1:]): s.edge(m, n)
        for i in range(nx):
            for j in range(ny):
                q = cornerof[i, j]
                if i + 1 < nx:      # across the street x = xs[i + 1] (its cars go north and south: axis 1)
                    r = cornerof[i + 1, j]; s.edge(q["se"], r["sw"], s.sig(i + 1, j, 1)); s.edge(q["ne"], r["nw"], s.sig(i + 1, j + 1, 1))
                if j + 1 < ny:
                    r = cornerof[i, j + 1]; s.edge(q["nw"], r["sw"], s.sig(i, j + 1, 0)); s.edge(q["ne"], r["se"], s.sig(i + 1, j + 1, 0))

    def sig(s, i, j, axis):      # every crossing of two streets has one signal; axis 0: the cars along x, 1: along y
        return (j * len(s.xs) + i) * 2 + axis

    # ---- cars: closed loops, always turning right, so that nobody ever crosses the oncoming lane
    def loop(s, i0, i1, j0, j1, lane=0, kph=26):
        def off(st):      # (clear of the cars parked along the kerb, which are two metres wide and stand half a hand from it)
            o = st.road / 2 - 3.1; return o - lane * 2.9 if o - lane * 2.9 > 1.2 else o
        xa, xb, ya, yb = s.xs[i0], s.xs[i1], s.ys[j0], s.ys[j1]
        x0, x1, y0, y1 = xa.at + off(xa), xb.at - off(xb), ya.at + off(ya), yb.at - off(yb); r = 5.0; pts = []; stops = []
        def arc(cx, cy, a0):
            for k in range(7): a = math.radians(a0 + 15 * k); pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        arc(x1 - r, y0 + r, -90); arc(x1 - r, y1 - r, 0); arc(x0 + r, y1 - r, 90); arc(x0 + r, y0 + r, 180)
        S = [0.0]
        for a, b in zip(pts, pts[1:] + pts[:1]): S.append(S[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
        def along(px, py):
            best = (9e9, 0)
            for k, (a, b) in enumerate(zip(pts, pts[1:] + pts[:1])):
                dx, dy = b[0] - a[0], b[1] - a[1]; L2 = dx * dx + dy * dy
                if L2 < 1e-6: continue
                t = max(0, min(1, ((px - a[0]) * dx + (py - a[1]) * dy) / L2)); d = math.hypot(a[0] + dx * t - px, a[1] + dy * t - py)
                if d < best[0]: best = (d, S[k] + t * math.sqrt(L2))
            return best[1]
        for i in range(i0, i1 + 1):
            st = s.xs[i]; b = st.half + 1.0
            if i > i0: stops.append((along(st.at - b, y0), s.sig(i, j0, 0)))
            if i < i1: stops.append((along(st.at + b, y1), s.sig(i, j1, 0)))
        for j in range(j0, j1 + 1):
            st = s.ys[j]; b = st.half + 1.0
            if j > j0: stops.append((along(x1, st.at - b), s.sig(i1, j, 1)))
            if j < j1: stops.append((along(x0, st.at + b), s.sig(i0, j, 1)))
        s.loops.append(dict(pts=[[round(p[0] * 100), round(p[1] * 100)] for p in pts], stops=[[round(a * 100), g] for a, g in sorted(stops)], kph=kph, len=round(S[-1] * 100)))

    def kerbside(s, every, fill, keep):
        """Parked along the kerbs, clear of the corners and of whatever keep() wants clear."""
        for i, st in enumerate(s.xs):
            for side in (-1, 1):
                for j in range(len(s.ys) - 1):
                    y = s.ys[j].at + s.ys[j].half + 7
                    while y < s.ys[j + 1].at - s.ys[j + 1].half - 7:
                        x = st.at + side * (st.road / 2 - 1.0)
                        if s.R.random() < fill and keep(x, y) and st.road > 8.5: s.parked.append([round(x * 100), round(y * 100), 270 if side > 0 else 90, s.R.randrange(1000)])
                        y += every * s.R.uniform(0.9, 1.25)
        for j, st in enumerate(s.ys):
            for side in (-1, 1):
                for i in range(len(s.xs) - 1):
                    x = s.xs[i].at + s.xs[i].half + 7
                    while x < s.xs[i + 1].at - s.xs[i + 1].half - 7:
                        y = st.at + side * (st.road / 2 - 1.0)
                        if s.R.random() < fill and keep(x, y) and st.road > 8.5: s.parked.append([round(x * 100), round(y * 100), 0 if side > 0 else 180, s.R.randrange(1000)])
                        x += every * s.R.uniform(0.9, 1.25)

    def backdrop(s, rings, kit):
        """Houses outside the last street, row behind row: the city goes on."""
        x0, x1, y0, y1 = s.xs[0], s.xs[-1], s.ys[0], s.ys[-1]
        for n in range(rings):
            d = kit[0][2]; o = n * (d + 9.0)
            a, b, c, e = x0.at - x0.half - o, x1.at + x1.half + o, y0.at - y0.half - o, y1.at + y1.half + o
            s.row(a, c - 0, a, e, 0, d, kit, [], None); s.row(b, c, b, e, 180, d, kit, [], None)
            s.row(a - d, c, b + d, c, 90, d, kit, [], None); s.row(a - d, e, b + d, e, 270, d, kit, [], None)

    def write(s):
        out = dict(place=s.name, area=[round(v * 100) for v in s.area], points={k: [round(q * 100, 1) if n < 3 else q for n, q in enumerate(v)] for k, v in s.points.items()},
                   posts=s.posts, patrols=[], civs=[], ammo=[], loot=[], waves=[], lights=s.lights, rooms=s.rooms, ramps=s.ramps, slabs=s.slabs, walls=s.walls, dens=s.dens, nests=s.nests, **({"roofbox": s.roof} if s.roof else {}), houses=[[round(h["x"] * 100), round(h["y"] * 100), h["face"], round(h["w"] * 100), round(h["d"] * 100), round(h["h"] * 100)] for h in s.houses if h["yard"]],
                   inst=[dict(m=k[0], c=int(k[1]), sh=int(k[2]), cull=k[3], mats=json.loads(k[4]), **({"box": [round(v * 100, 1) for v in k[5]]} if k[5] else {}), t=v) for k, v in s.inst.items()],
                   life=dict(nodes=s.nodes, edges=s.edges, loops=s.loops, parked=s.parked, stand=s.stand, doors=s.doors, signals=len(s.xs) * len(s.ys)))
        p = ROOT + "/Content/ZS/Seal/%s.json" % s.name; json.dump(out, open(p, "w"), separators=(",", ":"))
        tl = sum(l["len"] for l in s.loops) / 100
        print("%s: %d houses, %d things, %d pavement nodes, %d edges, %d loops (%.0f m), %d parked, %d standing, %d KB" % (s.name, len(s.houses), sum(map(len, s.inst.values())), len(s.nodes), len(s.edges), len(s.loops), tl, len(s.parked), len(s.stand), os.path.getsize(p) // 1024))

    def png(s):
        from PIL import Image, ImageDraw
        k = 4; x0, y0, x1, y1 = s.xs[0].at - 60, s.ys[0].at - 60, s.xs[-1].at + 60, s.ys[-1].at + 60
        im = Image.new("RGB", (int((y1 - y0) * k), int((x1 - x0) * k)), (60, 60, 62)); d = ImageDraw.Draw(im)
        P = lambda x, y: ((y - y0) * k, (x1 - x) * k)      # (x up the page, y to the right, as from above in the game)
        for a, b, c, e, z in s.slabs: p, q = P(a / 100, b / 100), P(c / 100, e / 100); d.rectangle([p[0], q[1], q[0], p[1]], fill=(150, 146, 138))
        for h in s.houses:
            c, n = math.cos(math.radians(h["face"])), math.sin(math.radians(h["face"])); w, dd = h["w"] / 2, h["d"] / 2
            d.polygon([P(h["x"] + u * dd * c - v * w * n, h["y"] + u * dd * n + v * w * c) for u, v in ((1, 1), (1, -1), (-1, -1), (-1, 1))], fill=tuple(int(90 + h["h"] * 4) for _ in range(3)), outline=(20, 20, 20))
            d.line([P(h["x"], h["y"]), P(h["x"] + dd * c, h["y"] + dd * n)], fill=(255, 210, 90))
        for a, b, g in s.edges: d.line([P(s.nodes[a][0] / 100, s.nodes[a][1] / 100), P(s.nodes[b][0] / 100, s.nodes[b][1] / 100)], fill=(60, 200, 90) if g < 0 else (255, 90, 60), width=2)
        for l in s.loops: q = [P(p[0] / 100, p[1] / 100) for p in l["pts"]]; d.line(q + q[:1], fill=(90, 160, 255))
        for x, y, yaw, _ in s.parked: p = P(x / 100, y / 100); w, h = (4, 9) if yaw % 180 == 0 else (9, 4); d.rectangle([p[0] - w, p[1] - h, p[0] + w, p[1] + h], fill=(190, 60, 60))
        for q in s.stand: p = P(q[0] / 100, q[1] / 100); d.ellipse([p[0] - 3, p[1] - 3, p[0] + 3, p[1] + 3], fill=(250, 250, 90))
        for n, v in s.points.items(): p = P(v[0], v[1]); d.ellipse([p[0] - 7, p[1] - 7, p[0] + 7, p[1] + 7], outline=(255, 0, 255), width=3); d.text((p[0] + 8, p[1] - 6), n, fill=(255, 0, 255))
        os.makedirs(ROOT + "/Saved/City", exist_ok=True); im.save(ROOT + "/Saved/City/%s.png" % s.name)


def city():
    S = Street
    xs = [S(-190, 9, 3), S(-88, 9, 3.2), S(0, 15, 5), S(104, 9, 3.2), S(190, 9, 3)]
    ys = [S(-190, 9, 3), S(-112, 9, 3), S(-30, 11, 4), S(48, 9, 3.2), S(122, 9, 3), S(190, 9, 3)]
    p = Plan("city", 11, xs, ys, (-197.3, -197.3, 197.3, 197.3)); p.sidewalk = {}
    SQUARE = (1, 2)      # the bazaar: the block west of the avenue, north of the market street
    for i in range(4):
        for j in range(5):
            if (i, j) == SQUARE: continue
            x0, y0, x1, y1, *_ = p.block(i, j); al = []
            long_ = "sn" if x1 - x0 > y1 - y0 else "we"; other = "we" if long_ == "sn" else "sn"
            al.append((long_[0], p.R.uniform(.3, .7), 3.2)); al.append((long_[1], p.R.uniform(.3, .7), 2.8))
            if p.R.random() < .6: al.append((p.R.choice(other), .5, 3.0))
            p.build_block(i, j, al)
    square(p, *SQUARE); p.walks(); p.put(BL + "SM_street", 0, 0, -0.1, box=(900, 900, 0.1), shadow=False)
    for a in ((0, 1, 0, 1), (1, 2, 0, 2), (2, 4, 1, 3), (0, 2, 2, 4), (2, 3, 2, 5), (3, 4, 3, 5), (0, 1, 3, 5), (1, 3, 1, 4)): p.loop(*a)
    p.loop(0, 4, 0, 5, 0, 34); p.loop(0, 2, 1, 5, 0, 28); p.loop(2, 4, 0, 4, 1, 28)
    p.kerbside(6.4, .62, lambda x, y: True); p.parked = [c for c in p.parked if not (-9300 < c[0] < -8800 and -18500 < c[1] < -15700)]      # (where the team's taxi pulls in)
    for q in DENS: den(p, q)
    yards(p); fill(p); furniture(p)
    p.backdrop(2, KITS["city"])
    # (He comes in off the south street, out of a van; he goes out by any of four corners, the one furthest from the planner.)
    p.points.update(start=(-94.8, -183.0, KERB, 90), out0=(-183.5, -183.5, KERB, 45), out1=(-183.5, 183.5, KERB, 315), out2=(183.5, 183.5, KERB, 225), out3=(183.5, -183.5, KERB, 135)); p.write(); return p


def square(p, i, j):
    """The bazaar: an open block of stalls in rows, with lanes between them."""
    x0, y0, x1, y1, *_ = p.block(i, j); p.slab(x0, y0, x1, y1); R = p.R
    rows = []; X = [x0 + 9 + k * 7.2 for k in range(int((x1 - x0 - 16) // 7.2) + 1)]; Y = [y0 + 8, (y0 + y1) / 2, y1 - 8]
    for x in X: rows.append([p.node(x, y, 0.9) for y in Y])
    for r in rows: p.edge(r[0], r[1]); p.edge(r[1], r[2])
    for a, b in zip(rows, rows[1:]): [p.edge(a[k], b[k]) for k in range(3)]
    p.sidewalk.setdefault((i, j, "s"), []); p.sidewalk.setdefault((i, j, "n"), [])
    for k in range(0, len(rows), 3):
        for nm, yy, q in (("s", y0 + p.ys[j].walk * .5, 0), ("n", y1 - p.ys[j + 1].walk * .5, 2)):
            a = p.node(X[k], yy, .8); p.edge(a, rows[k][q]); p.sidewalk[i, j, nm].append(a)
    for k, x in enumerate(X[:-1]):
        for lo, hi in ((Y[0] + 2.4, Y[1] - 2.4), (Y[1] + 2.4, Y[2] - 2.4)):
            y = lo + 1.3
            while y < hi:
                if R.random() < .9:
                    f = R.choice((0, 180)); p.put(PR + "SM_stall_%s" % R.choice("abcd"), x + 3.6, y, KERB, f, box=(1.8, 2.2, 1.0), cull=16000)
                    back = -1 if f == 0 else 1; p.stand.append([round((x + 3.6 + back * 1.35) * 100), round(y * 100), f, 4])
                    if R.random() < .5: p.stand.append([round((x + 3.6 - back * 1.5) * 100), round((y + R.uniform(-.5, .5)) * 100), (f + 180) % 360, 2])
                y += 2.9


def turn(x, y, a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); return x * c - y * s, x * s + y * c


DENS = ((0, 1), (2, 1), (3, 3), (0, 3))      # the yards he may be in tonight: the man who planned it, and his guards


def den(p, block):
    """A yard with a walled-in house of its own: two floors, a stair, and eleven men who look after the one upstairs."""
    H = json.load(open(ROOT + "/Tools/Seal/houses.json"))["main"]; A = SEAL + "Arch/"; Q = SEAL + "Props/"; R = p.R
    y = next(q for q in p.yards if q["block"] == block); y["den"] = True; a, b, c, d = y["rect"]; cx, cy = (a + c) / 2, (b + d) / 2; z = KERB
    hx, hy, yaw = cx + 7, cy, 0.0; p.put(A + "SM_h_main", hx, hy, z, yaw)
    def w(x, yy): q = turn(x, yy, yaw); return hx + q[0], hy + q[1]
    for x, yy, dz, yw, wd, ht, leaf in H["doors"]:
        if not leaf: continue
        sfx = "_big" if wd > 1.3 else ""; gx, gy = w(x, yy); f = yaw + yw + 180; p.put(A + "SM_door_frame" + sfx, gx, gy, z + dz, f, solid=False)
        o = turn(.05, -(wd / 2 - .1), f); p.put(A + "SM_door_leaf" + sfx, gx + o[0], gy + o[1], z + dz, f - R.uniform(84, 104), solid=False)
    for x, yy, dz, yw, wd, ht, fr in H["windows"]: gx, gy = w(x, yy); p.put(A + "SM_win_open", gx, gy, z + dz, yaw + yw + 180, (1, wd / .82, ht / .95), solid=False)
    for x0, x1, y0, y1, z0, z1, nm in H["rooms"]: gx, gy = w((x0 + x1) / 2, (y0 + y1) / 2); p.rooms.append(["DEN", nm, round(gx, 2), round(gy, 2), round(z + z0, 2), round(x1 - x0, 2), round(y1 - y0, 2)])
    for x, yy, z0, x2, y2, z2, wd in H["ramps"]: g, e = w(x, yy), w(x2, y2); p.ramps.append([round(v * 100, 1) for v in (g[0], g[1], z + z0, e[0], e[1], z + z2, wd)])
    def at(m, x, yy, f=0, dz=.06, solid=True, s=1.0, **k): gx, gy = w(x, yy); p.put(m, gx, gy, z + dz, yaw + f, (s, s, s), solid=solid, **k)
    at(A + "SM_rug_red", 1.6, -5.1, 0, 3.385, False); at(Q + "SM_radio_desk", 4.8, -4.6, 90, 3.36); at(Q + "SM_table_low", -.2, -5.6, 4, 3.36); at(Q + "SM_laptop", -.1, -5.7, 200, 3.89, False); at(Q + "SM_documents", -.4, -5.4, 30, 3.89, False)
    at(Q + "SM_weapon_rack", -1.95, -6.9, 180, 3.36); at(Q + "SM_bed_rope", 4.9, 7.4, 90, 3.36); at(Q + "SM_bed_rope", -4.9, 7.2, 90); at(Q + "SM_bed_rope", -4.9, 4.9, 90); at(Q + "SM_crate_ammo", -.3, 7.4, 90); at(Q + "SM_cushions", -4.9, -7.2, 180)
    at(Q + "SM_crate_stack", 4.6, -7.2, 0); at(Q + "SM_rockets_crate", 2.0, -7.4, 90); at(Q + "SM_sacks", 4.8, 7.5, 0); at(Q + "SM_drum_fuel", 1.6, -3.2, 0)
    # the yard in front: things to be behind
    for m, x, yy, f in (("truck_pickup", cx - 15, cy - 9, 75), ("crate_stack", cx - 7, cy + 5, 20), ("drum_fuel", cx - 6, cy - 7, 0), ("firewood", cx - 14, cy + 7, 90), ("sandbags", cx - 5.9, cy - 2.6, 90), ("sacks", cx - 19, cy + 2, 0), ("car_wreck", cx + 1, cy + 14, 30), ("generator", cx + 16, cy + 10, 0), ("crate_stack", cx + 17, cy - 9, 60), ("jerrycans", cx + 14.6, cy + 2, 0)):
        if a + 1.5 < x < c - 1.5 and b + 1.5 < yy < d - 1.5: p.put(Q + "SM_" + m, x, yy, z, f)
    g = lambda x, yy, dz, f, kind, gun: dict(p=[round(v * 100, 1) for v in (*w(x, yy), z + dz + .3)], yaw=f, kind=kind, gun=gun, body=R.randrange(8))
    o = lambda x, yy, f, kind, gun: dict(p=[round(v * 100, 1) for v in (x, yy, z + .3)], yaw=f, kind=kind, gun=gun, body=R.randrange(8))
    men = [o(cx - 3.9, cy - 2.6, 180, "h", "pkm"), o(cx - 8.6, cy + 6.2, 200, "", "ak"), o(cx - 13, cy - 7, 160, "", "ak"), o(cx - 17, cy + 4, 180, "", "ak"), o(cx + 16, cy + 7.5, 20, "", "ak"), o(cx + 15.4, cy - 7.5, 330, "", "ak"),
           g(-3.6, -3.4, .06, 180, "i", "ak"), g(-3.2, 4.6, .06, 180, "", "ak"), g(3.9, 5.6, .06, 0, "i", "ak"), g(1.6, 2.2, 3.36, 90, "ih", "ak"), g(-1.2, -3.2, 3.36, 180, "i", "ak")]
    bx, by = w(3.2, -5.6); p.dens.append(dict(block=list(block), house=[round(v * 100, 1) for v in (hx, hy, z)], boss=[round(v * 100, 1) for v in (bx, by, z + 3.66)] + [150], men=men, gate=[round(v * 100, 1) for v in (cx, cy, z)]))


def yards(p):
    """What goes on in the yards and along the house fronts."""
    R = p.R
    for y in p.yards:
        if y.get("den"): continue
        a, b, c, d = y["rect"]; cx, cy = (a + c) / 2, (b + d) / 2
        for n in range(R.randrange(1, 4)):      # a knot of people talking
            ang = R.uniform(0, 360); x, yy = cx + R.uniform(-.36, .36) * (c - a), cy + R.uniform(-.36, .36) * (d - b); m = R.choice((2, 2, 3))
            for k in range(m):
                t = ang + k * 360 / m; p.stand.append([round((x + .62 * math.cos(math.radians(t))) * 100), round((yy + .62 * math.sin(math.radians(t))) * 100), round((t + 180) % 360), 2])
    for h in p.houses:
        if h["yard"] is None or R.random() > .30: continue
        c, n = math.cos(math.radians(h["face"])), math.sin(math.radians(h["face"])); v = R.uniform(-.35, .35) * h["w"]; u = h["d"] / 2 + .55
        x, y = h["x"] + u * c - v * n, h["y"] + u * n + v * c; p.stand.append([round(x * 100), round(y * 100), h["face"], R.choice((0, 0, 1))])


def fill(p):
    """What stands in the yards: trodden earth, a house at the back, sheds' worth of things, trees, washing, cars. Clear of every path and every knot of people."""
    R = random.Random(9); Q = SEAL + "Props/"; A = SEAL + "Arch/"; kit = KITS[p.name]
    segs = [[v / 100 for n in e[:2] for v in p.nodes[n][:2]] for e in p.edges]; folk = [(q[0] / 100, q[1] / 100) for q in p.stand]
    def near(x, y, q):
        dx, dy = q[2] - q[0], q[3] - q[1]; t = max(0, min(1, ((x - q[0]) * dx + (y - q[1]) * dy) / max(dx * dx + dy * dy, 1e-6))); return math.hypot(q[0] + dx * t - x, q[1] + dy * t - y)
    for y_ in p.yards:
        a, b, c, d = y_["rect"]; cx, cy = (a + c) / 2, (b + d) / 2; put = []; W, H = c - a, d - b
        p.put(BL + "SM_slab", cx, cy, .02, 0, (W, H, 1), solid=False, shadow=False, mats={"0": "/Game/ZS_Imported/City/Mats/MI_Roof"})
        mine = [q for q in segs if a - 9 < (q[0] + q[2]) / 2 < c + 9 and b - 9 < (q[1] + q[3]) / 2 < d + 9]
        ok = lambda x, y, r: a + r < x < c - r and b + r < y < d - r and all(near(x, y, q) > r + 1.5 for q in mine) and all(math.hypot(x - u, y - v) > r + w for u, v, w in put) and all(math.hypot(x - u, y - v) > r + 1.2 for u, v in folk)
        if y_.get("den"): continue
        if min(W, H) > 24:      # a house or two with their backs to the others
            for _ in range(60):
                k = R.choice([q for q in kit if q[1] <= 16]); side = R.randrange(4); f = (0, 90, 180, 270)[side]; r = max(k[1], k[2]) / 2 + 1
                x, y = ((a + k[2] / 2 + .05, R.uniform(b + r, d - r)), (R.uniform(a + r, c - r), b + k[2] / 2 + .05), (c - k[2] / 2 - .05, R.uniform(b + r, d - r)), (R.uniform(a + r, c - r), d - k[2] / 2 - .05))[side]
                if all(near(x, y, q) > r + 2 for q in mine) and all(math.hypot(x - u, y - v) > r + w for u, v, w in put) and all(math.hypot(x - u, y - v) > r + 1.2 for u, v in folk):
                    p.put(BL + "SM_" + k[0], x, y, KERB, f, box=(k[2], k[1], k[3])); put.append((x, y, r))
                    if len(put) > 1: break
        n = int(W * H / 75)
        for _ in range(n * 6):
            if n <= 0: break
            m, r = R.choice((("tree", 2.4), ("tree", 2.4), ("car", 2.7), ("car", 2.7), ("car", 2.7), ("laundry", 1.7), ("laundry", 1.7), ("awning", 2.0), ("car_wreck", 2.7), ("cart", 1.8), ("firewood", 1.2), ("drum_fuel", .6), ("motorbike", 1.2), ("sacks", 1.0), ("crate_stack", 1.1), ("pots", .8), ("generator", 1.0), ("satdish", 1.0), ("jerrycans", .6)))
            x, y = R.uniform(a + r, c - r), R.uniform(b + r, d - r)
            if not ok(x, y, r): continue
            n -= 1; put.append((x, y, r)); z = KERB + .02
            if m == "car": p.parked.append([round(x * 100), round(y * 100), R.choice((0, 90, 180, 270)) + round(R.uniform(-8, 8)), R.randrange(1000)])
            elif m == "tree":
                t = R.choice(("mulberry_a", "mulberry_b", "mulberry_c", "apricot_a", "apricot_b", "apricot_c")); f = R.uniform(0, 360); k = round(R.uniform(.85, 1.15), 3)
                p.put(A + "SM_tr_" + t, x, y, z - .05, f, (k, k, k), cull=30000); p.put(A + "SM_tr_" + t + "_l", x, y, z - .05, f, (k, k, k), solid=False, cull=30000)
            else: p.put(Q + "SM_" + m, x, y, z, R.uniform(0, 360), cull=18000)


def furniture(p, clear=lambda x, y: True):
    """Lamps along the wide streets; poles and their wires along the narrow ones."""
    R = random.Random(5); spans = [(st, 1, p.ys) for st in p.xs] + [(st, 0, p.xs) for st in p.ys]
    for st, ax, cross in spans:
        lo, hi = cross[0].at, cross[-1].at; e = st.road / 2 + .35; free = lambda t: all(abs(t - c.at) > c.half + 2.5 for c in cross)
        P = lambda off, t: (st.at + off, t) if ax else (t, st.at + off)
        if st.road > 10:
            t, k = lo + 12, 0
            while t < hi - 8:
                side = 1 if k % 2 else -1; x, y = P(side * e, t); k += 1
                if free(t) and clear(x, y): p.put(PR + "SM_lamp", x, y, KERB, (180 if side > 0 else 0) if ax else (270 if side > 0 else 90), cull=30000)
                t += 14.5
        else:
            side = R.choice((-1, 1)); off = side * (st.half - .45)      # (against the houses)
            t = lo + 15
            while t < hi - 14:
                x, y = P(off, t); x1, y1 = P(off, t + 15); yaw = 0 if ax else 90
                if free(t): p.put(PR + "SM_pole", x, y, KERB, yaw + (0 if side < 0 else 180), cull=30000)
                if t + 30 < hi - 14: p.put(PR + "SM_wires", x1, y1, KERB, yaw, solid=False, shadow=False, cull=16000)
                t += 30


def roof():
    """An open place with houses on all sides and a road through it: he is on the tallest roof south of it, the bomb lies in the road."""
    S = Street
    xs = [S(-250, 9, 3), S(-150, 10, 3.5), S(-60, 10, 3.5), S(40, 10, 3.5), S(140, 10, 3.5), S(240, 9, 3)]
    ys = [S(-235, 9, 3), S(-130, 10, 3.5), S(-58, 16, 5), S(14, 10, 3.5), S(115, 10, 3.5)]
    p = Plan("roof", 23, xs, ys, (-240, -225, 230, 105)); p.sidewalk = {}; OPEN = ((3, 1), (3, 2)); BX, BY = 90, -58
    for i in range(5):
        for j in range(4):
            if (i, j) not in OPEN: p.build_block(i, j, [("s", p.R.uniform(.3, .7), 3.4), ("n", p.R.uniform(.3, .7), 3.4)])
    square(p, *OPEN[1]); p.stand = [q for q in p.stand if math.hypot(q[0] / 100 - BX, q[1] / 100 - BY) > 62]
    x0, y0, x1, y1, *_ = p.block(*OPEN[0]); p.slab(x0, y0, x1, y1)      # (the near half: where people leave their cars)
    for y, f in ((y0 + 11, 90), (y0 + 27, 270), (y0 + 33, 90), (y0 + 48, 270), (y0 + 53, 90)):
        x = x0 + 8
        while x < x1 - 7:
            if p.R.random() < .62 and math.hypot(x - BX, y - BY) > 24: p.parked.append([round(x * 100), round((y + p.R.uniform(-.3, .3)) * 100), round(f + p.R.uniform(-4, 4), 1), p.R.choice((0, 0, 1, 2, 3, 3, 4, 5))])
            x += 2.9
    p.walks(); yards(p); fill(p); p.put(BL + "SM_street", 0, 0, -0.1, box=(900, 900, 0.1), shadow=False)
    furniture(p); far = lambda x, y: abs(y - BY) > 12 or abs(x - BX) > 45      # (the street round the bomb is empty: they have cleared it)
    for a in ((0, 2, 0, 2), (0, 2, 2, 4), (1, 2, 0, 4), (4, 5, 0, 4), (2, 4, 0, 1), (2, 4, 3, 4)): p.loop(*a)
    p.kerbside(6.6, .5, far); p.backdrop(3, KITS["roof"])
    # His roof: the tallest house whose front looks north over the square.
    best = max((h for h in p.houses if h["yard"] == (3, 0) and h["face"] == 90 and 62 < h["x"] < 118), key=lambda h: h["h"] - abs(h["x"] - BX) * .05)
    z = KERB + best["h"]; p.points.update(bomb=(BX, BY, 0, 0), start=(best["x"], best["y"] + best["d"] / 2 - 1.3, z, 90), roof=(best["x"], best["y"], z, 0)); p.roof = [round(v * 100) for v in (best["x"], best["y"], z, best["w"], best["d"], best["face"])]
    # Where a rifle could be: behind the front edge of any flat roof that is not his (the game keeps those that see both the bomb and him).
    for h in p.houses:
        if h["yard"] is None or h is best: continue
        c, n = math.cos(math.radians(h["face"])), math.sin(math.radians(h["face"]))
        for turn in (0, 90, 180, 270):      # (every edge of the roof that looks both his way and the bomb's)
            a_ = math.radians(h["face"] + turn); c_, n_ = math.cos(a_), math.sin(a_); along, deep = (h["w"], h["d"]) if turn % 180 == 0 else (h["d"], h["w"])
            for v in (-.42, -.2, 0, .2, .42):
                u = deep / 2 - 1.1; x, y = h["x"] + u * c_ - v * along * n_, h["y"] + u * n_ + v * along * c_; sees = lambda q: ((q[0] - x) * c_ + (q[1] - y) * n_) > .35 * math.hypot(q[0] - x, q[1] - y)
                if sees((BX, BY)) and sees((best["x"], best["y"])) and 60 < math.hypot(x - best["x"], y - best["y"]) < 345: p.nests.append([round(x * 100), round(y * 100), round((KERB + h["h"]) * 100), (h["face"] + turn) % 360])
        # ...or back in a dark room behind an open window (blocks.py says where its houses have them; a mesh's y comes into the game the other way round).
        k = BLOCKS[h["kind"]]; st = h["w"] / k["w"] if "w" in k else h["w"] / next(q[1] for q in KITS["roof"] + CORNER["roof"] if q[0] == h["kind"])
        for x, y, z_ in k["nests"]: u, v = x, -y * st; p.nests.append([round((h["x"] + u * c - v * n) * 100), round((h["y"] + u * n + v * c) * 100), round((KERB + z_) * 100), h["face"]])
    p.put(PR + "SM_bomb", BX, BY, 0, 20, solid=True, box=(.6, .9, .6))
    for x, y, f in ((29, -4, 0), (29, 0, 8), (29.3, 4, -5), (52, -3.4, 4), (51.6, .8, 0), (52, 4.6, -9)): p.put(PR + "SM_barrier", x + BX - 40, y + BY, 0, f, box=(.6, 2, .85))
    p.write(); return p


if __name__ == "__main__":
    which = [a for a in sys.argv[1:] if not a.startswith("-")] or ["city", "roof"]
    for w in which:
        q = {"city": city, "roof": roof}[w]()
        if "--png" in sys.argv: q.png()
