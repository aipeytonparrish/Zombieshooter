"""The city round AMBER WARD's hospital: a grid of streets on every side of the avenue, houses round every block, markets, crowds and cars, and
beyond the last street that is really there, roofs and towers out to where the haze takes them. hosp.py calls build() and puts the result in hosp.json.

It borrows Tools/City/plan.py: the same houses in a paler paint, the same pavements for the crowd, the same loops for the cars.
"""
import math, os, random, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); sys.path.insert(0, ROOT + "/Tools/City")
import plan  # noqa: E402
from plan import BL, KERB, Plan, SEAL, Street as S  # noqa: E402
HP = SEAL + "Props/SM_hp_"; MI = "/Game/ZS_Imported/City/Mats/MI_"
PAINT = {"Wall": MI + "Wall_h", "Trim": MI + "Trim_h", "Glass": MI + "Glass", "Roof": MI + "Roof_h"}; PAVE = {"0": MI + "Pave_h"}
# The Meshy houses that stand in a row with the others: name, width along the street, depth, height.
MESHY = {"hp_block": (17, 17, 16), "hp_shop": (15, 8, 5.5), "hp_villa": (9.6, 11.6, 8), "hp_souk": (26, 13.9, 16.6), "hp_flats": (23, 20.3, 42), "hp_office": (34.2, 27.1, 56)}
NEW = [n for n in ("hp_souk", "hp_flats", "hp_office") if os.path.exists(ROOT + "/Content/ZS_Imported/Seal/Props/SM_%s.uasset" % n)]
M = lambda *names: [(n, *MESHY[n]) for n in names if n in NEW or n in ("hp_block", "hp_shop", "hp_villa")]
G, A = plan.KITS["roof"], plan.KITS["city"]; pick = lambda kit, *n: [k for k in kit if k[0] in n]
AVENUE = M("hp_block", "hp_shop", "hp_villa", "hp_souk") * 2 + pick(G, "g1", "g3", "g6") + pick(A, "a2", "a4", "a9")      # (low enough for the sun to reach the road)
SIDE = M("hp_block", "hp_shop", "hp_villa", "hp_souk") + G + pick(A, "a2", "a4", "a6", "a8", "a9")
plan.KITS["hosp"] = SIDE; plan.CORNER["hosp"] = plan.CORNER["roof"]
XS = [S(-410, 9, 3), S(-305, 9, 3.2), S(-200, 11, 4), S(-94, 14, 4), S(-16, 18, 4), S(125, 11, 3.5), S(225, 9, 3), S(330, 9, 3)]
YS = [S(-330, 9, 3), S(-228, 10, 3.5), S(-136, 9, 3), S(-68, 9, 3.2), S(0, 20, 6), S(68, 9, 3.2), S(136, 9, 3), S(228, 10, 3.5), S(330, 9, 3)]
AREA = (-212, -146, 136, 146); WARD = ((4, 3), (4, 4)); MARKETS = ((1, 4), (2, 5), (3, 2)); HEART = (-40, 0); DOWNTOWN = ((640, 460), (760, -520), (-760, 420))
in_ward = lambda x, y, r=0: -7 - r < x < 118 + r and abs(y) < 60 + r


class Gulf(Plan):
    def house(s, k, x, y, face, stretch, yard):
        if k[0].startswith("hp_"): s.put(SEAL + "Props/SM_" + k[0], x, y, KERB - .05, face - 90, (stretch, 1, 1))      # (a Meshy piece looks along its -y: hosp.py's pr)
        else: s.put(BL + "SM_" + k[0], x, y, KERB, face, (1, round(stretch, 4), 1), mats=PAINT, box=(k[2], k[1], k[3]))
        s.houses.append(dict(kind=k[0], x=x, y=y, face=face, w=k[1] * stretch, d=k[2], h=k[3], yard=yard))

    def slab(s, x0, y0, x1, y1, z=KERB):
        s.slabs.append([round(v * 100, 1) for v in (x0, y0, x1, y1, z)]); s.put(BL + "SM_slab", (x0 + x1) / 2, (y0 + y1) / 2, 0, 0, (x1 - x0, y1 - y0, 1), box=(1, 1, z), mats=PAVE)

    def row(s, x0, y0, x1, y1, face, depth, kit, gaps, yard):
        """Side by side with their fronts on the line, whatever their depth; the last one takes what is left over."""
        L = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L; c, n = math.cos(math.radians(face)), math.sin(math.radians(face)); at, last = 0.0, None
        if abs(y0 - y1) < .1 and abs(abs(y0) - 16) < 1: kit = AVENUE
        cuts = sorted(gaps); deepest = 18 if L > 60 else 13
        while at < L - 0.05:
            g = [q for q in cuts if q[0] >= at - 0.01]; end = g[0][0] if g else L
            if end - at < 0.3: at = g[0][1] if g else L; continue
            room = end - at; fit = [k for k in kit if k[1] <= room + .01 and k[0] != last and k[2] <= deepest]
            if not fit: k = min((q for q in kit if not q[0].startswith("hp_")), key=lambda q: abs(q[1] - room)); w = room
            else:
                k = s.R.choice(fit); w = k[1]; left = room - w
                if 0 < left < 7.0:      # (what is left is too narrow for a house: one that can be stretched takes it all)
                    own = [q for q in fit if not q[0].startswith("hp_") and .8 < room / q[1] < 1.3]
                    if own: k = s.R.choice(own); w = room
                    elif left > 2.2: w = k[1]
                    else: w = room if room < k[1] * 1.3 else k[1]
            last = k[0]; s.house(k, x0 + ux * (at + w / 2) - c * k[2] / 2, y0 + uy * (at + w / 2) - n * k[2] / 2, face, w / k[1], yard); at += w
            if at < L and L - at < 2.2 and not g: break      # (a slit between two houses)

    def pavements(s):
        """The crowd's ways round every block but the hospital's, and over the streets between them; nobody walks over the avenue where the team comes up it."""
        nx, ny = len(s.xs) - 1, len(s.ys) - 1; corner = {}
        for i in range(nx):
            for j in range(ny):
                if (i, j) in WARD: continue
                x0, y0, x1, y1, wa, wc, wb, wd = s.block(i, j)
                q = corner[i, j] = dict(sw=s.node(x0 + wa * .5, y0 + wc * .5, min(wa, wc) * .28), se=s.node(x1 - wb * .5, y0 + wc * .5, min(wb, wc) * .28), ne=s.node(x1 - wb * .5, y1 - wd * .5, min(wb, wd) * .28), nw=s.node(x0 + wa * .5, y1 - wd * .5, min(wa, wd) * .28))
                for nm, a, b in (("s", "sw", "se"), ("n", "nw", "ne"), ("w", "sw", "nw"), ("e", "se", "ne")):
                    far = lambda n: (s.nodes[n][0] - s.nodes[q[a]][0]) ** 2 + (s.nodes[n][1] - s.nodes[q[a]][1]) ** 2
                    via = [q[a]] + sorted(s.sidewalk.get((i, j, nm), []), key=far) + [q[b]]; war = (nm == "s" and j == 4 or nm == "n" and j == 3) and i in (2, 3)
                    for m, n in zip(via, via[1:]): s.edge(m, n, -2 if war else -1)
        for (i, j), q in corner.items():
            if (i + 1, j) in corner: r = corner[i + 1, j]; s.edge(q["se"], r["sw"], s.sig(i + 1, j, 1)); s.edge(q["ne"], r["nw"], s.sig(i + 1, j + 1, 1))
            if (i, j + 1) in corner:
                r = corner[i, j + 1]
                if not (j == 3 and i in (1, 2, 3)): s.edge(q["nw"], r["sw"], s.sig(i, j + 1, 0)); s.edge(q["ne"], r["se"], s.sig(i + 1, j + 1, 0))

    def gather(s):
        """Knots of people on the pavements and in the yards, one at many a door."""
        R = s.R
        def knot(x, y, m):
            t0 = R.uniform(0, 360)
            for k in range(m): t = t0 + k * 360 / m; s.stand.append([round((x + .62 * math.cos(math.radians(t))) * 100), round((y + .62 * math.sin(math.radians(t))) * 100), round((t + 180) % 360), 2])
        for y in s.yards:
            a, b, c, d = y["rect"]
            for _ in range(R.randrange(1, 3)): knot((a + c) / 2 + R.uniform(-.3, .3) * (c - a), (b + d) / 2 + R.uniform(-.3, .3) * (d - b), R.choice((2, 3)))
        for h in s.houses:
            if h["yard"] is None or (abs(h["y"]) < 40 and -200 < h["x"] < -16 and h["face"] in (90, 270) and abs(h["y"] + 16 * (1 if h["face"] == 90 else -1)) < 12): continue      # (not in the line of fire)
            c, n = math.cos(math.radians(h["face"])), math.sin(math.radians(h["face"])); q = R.random(); v = R.uniform(-.35, .35) * h["w"]
            def at(u): return h["x"] + (h["d"] / 2 + u) * c - v * n, h["y"] + (h["d"] / 2 + u) * n + v * c
            if q < .34: x, y = at(.55); s.stand.append([round(x * 100), round(y * 100), h["face"], R.choice((0, 0, 1))])
            elif q < .5: knot(*at(1.5), R.choice((2, 2, 3)))

    def courts(s):
        """What stands in the yards: palms, cars, washing, water drums."""
        R = random.Random(19); Q = SEAL + "Props/SM_"; segs = [[v / 100 for n in e[:2] for v in s.nodes[n][:2]] for e in s.edges]; folk = [(q[0] / 100, q[1] / 100) for q in s.stand]
        def near(x, y, q): dx, dy = q[2] - q[0], q[3] - q[1]; t = max(0, min(1, ((x - q[0]) * dx + (y - q[1]) * dy) / max(dx * dx + dy * dy, 1e-6))); return math.hypot(q[0] + dx * t - x, q[1] + dy * t - y)
        for y_ in s.yards:
            a, b, c, d = y_["rect"]; W, H = c - a, d - b; put = []; n = int(W * H / 80); mine = [q for q in segs if a - 9 < (q[0] + q[2]) / 2 < c + 9 and b - 9 < (q[1] + q[3]) / 2 < d + 9]
            s.put(BL + "SM_slab", (a + c) / 2, (b + d) / 2, .02, 0, (W, H, 1), solid=False, shadow=False, mats={"0": MI + "Roof_h"})
            for _ in range(n * 6):
                if n <= 0: break
                m, r = R.choice((("palm", 1.4), ("palm", 1.4), ("palm", 1.4), ("car", 2.7), ("car", 2.7), ("laundry", 1.7), ("laundry", 1.7), ("awning", 2.0), ("drum_fuel", .6), ("sacks", 1.0), ("crate_stack", 1.1), ("motorbike", 1.2))); x, y = R.uniform(a + r + 2, c - r - 2), R.uniform(b + r + 2, d - r - 2)
                if not (all(near(x, y, q) > r + 1.5 for q in mine) and all(math.hypot(x - u, y - v) > r + w for u, v, w in put) and all(math.hypot(x - u, y - v) > r + 1.2 for u, v in folk)): continue
                n -= 1; put.append((x, y, r))
                if m == "car": s.parked.append([round(x * 100), round(y * 100), R.choice((0, 90, 180, 270)) + round(R.uniform(-8, 8)), R.randrange(1000)])
                elif m == "palm": k = round(R.uniform(.8, 1.15), 3); s.put(HP + "palm", x, y, KERB, R.uniform(0, 360), (k, k, k))
                else: s.put(Q + m, x, y, KERB + .02, R.uniform(0, 360), cull=16000)


def beyond(p):
    """The rest of the city: rows back to back with streets between them, fewer the further off, and the towers of three business quarters."""
    R = random.Random(77); n = 0; X0, X1, Y0, Y1 = p.xs[0].at - 12, p.xs[-1].at + 12, p.ys[0].at - 12, p.ys[-1].at + 12; towers = M("hp_flats", "hp_office"); low = G + pick(A, "a4", "a8", "a9") + M("hp_block") * 2
    def one(k, x, y, face, z, tall=1.0, near=False):
        sh = math.hypot(x - HEART[0], y - HEART[1]) < 620
        if k[0].startswith("hp_"): p.put(SEAL + "Props/SM_" + k[0], x, y, z, face - 90, (1, 1, tall), solid=False, shadow=sh)
        else: p.put(BL + "SM_" + k[0], x, y, z, face, (1, 1, tall), solid=False, shadow=sh, mats=PAINT)
    bx, by = 88, 40
    for i in range(-20, 21):
        for j in range(-40, 41):
            ox, oy = i * bx - 40, j * by; D = math.hypot(ox, oy)
            if D > 1560: continue
            for side in (-1, 1):
                x = ox - bx / 2 + 6
                while x < ox + bx / 2 - 8:
                    d = math.hypot(x - HEART[0], oy); t = max(0.0, 1 - min(math.hypot(x - a, oy - b) for a, b in DOWNTOWN) / 330); k = R.choice(low); face = 90 if side > 0 else 270
                    if towers and R.random() < .012 + .5 * t * t and not (140 < x < 640 and -230 < oy < 40): k = R.choice(towers)      # (not under the helicopter as it comes in)
                    w = k[1]; cx = x + w / 2; cy = oy + side * k[2] / 2 * 1.02; x += w + R.choice((0, 0, 0, .4, 3))
                    if X0 - w / 2 - 3 < cx < X1 + w / 2 + 3 and Y0 - k[2] < cy < Y1 + k[2]: continue      # (there the real streets are)
                    if R.random() > (1 if d < 800 else max(.35, 1 - (d - 800) / 900)): continue
                    one(k, cx, cy, face, 0, R.uniform(1, 1.5) if k in towers else R.uniform(.92, 1.12)); n += 1
    return n


def build(seed=31):
    p = Gulf("hosp", seed, XS, YS, AREA); p.sidewalk = {}
    for i in range(len(XS) - 1):
        for j in range(len(YS) - 1):
            if (i, j) in WARD or (i, j) in MARKETS: continue
            x0, y0, x1, y1, *_ = p.block(i, j); al = [("s", p.R.uniform(.3, .7), 3.2), ("n", p.R.uniform(.3, .7), 3.2)]
            if y1 - y0 > 60 or p.R.random() < .5: al.append((p.R.choice("we"), .5, 3.0))
            p.build_block(i, j, al)
    for q in MARKETS: plan.square(p, *q)
    p.pavements()
    # Cars: never on the avenue where the team goes, nor over it.
    for a in ((2, 3, 5, 6), (2, 4, 6, 7), (3, 5, 5, 6), (2, 3, 2, 3), (2, 4, 1, 2), (3, 5, 2, 3), (5, 6, 3, 5), (5, 7, 2, 6), (0, 1, 5, 8), (0, 1, 0, 3), (1, 2, 5, 7), (1, 2, 1, 3), (4, 7, 6, 8), (4, 7, 0, 2), (1, 4, 7, 8), (1, 4, 0, 1)): p.loop(*a, 0, p.R.choice((22, 26, 30)))
    p.loop(0, 7, 0, 8, 0, 38); calm = lambda x, y: not (-214 < x < -4 and abs(y) < 24) and not in_ward(x, y, 9) and not (-275 < x < -232 and 0 < y < 16)      # (the last: where the film of the ride in looks from)
    p.kerbside(6.6, .55, calm); p.gather(); p.courts(); plan.furniture(p, lambda x, y: not in_ward(x, y, 4))
    # The hospital's own ground: where its people leave their cars, palms along its edge; all of it clear of where the helicopter comes down.
    for x0, y, f in ((34, 50, 90), (34, -50, 270), (34, 56, 270), (34, -56, 90)):
        x = x0
        while x < 112:
            if p.R.random() < .55 and not (abs(x - 62) < 12 and y < 0): p.parked.append([round(x * 100), round(y * 100), f + round(p.R.uniform(-4, 4)), p.R.randrange(1000)])
            x += 2.9
    for k in range(13): x = -2 + k * 9.6; [p.put(HP + "palm", x + p.R.uniform(-1, 1), y, 0, p.R.uniform(0, 360), (1, 1, p.R.uniform(.85, 1.15))) for y in (-60.5, 60.5)]
    for y in (-44, -33, -22, 22, 33, 44): p.put(HP + "palm", 117, y, 0, p.R.uniform(0, 360), (1, 1, p.R.uniform(.85, 1.1)))
    roads(p); n = beyond(p); print("hosp city: %d houses round the streets, %d beyond them, %d pavement nodes, %d ways, %d loops, %d parked, %d standing" % (len(p.houses), n, len(p.nodes), len(p.edges), len(p.loops), len(p.parked), len(p.stand)))
    return p


def roads(p):
    """Asphalt with sand blown over it, one sheet a street (the crossing ones 8 mm higher), a worn broken line down the middle and stripes to walk over at the crossings."""
    X0, X1, Y0, Y1 = p.xs[0].at - 30, p.xs[-1].at + 30, p.ys[0].at - 30, p.ys[-1].at + 30
    def sheet(x0, y0, x1, y1, z, mat="Road_h", cull=0): p.put(BL + "SM_street", (x0 + x1) / 2, (y0 + y1) / 2, z, 0, ((x1 - x0) / 900, (y1 - y0) / 900, 1), solid=False, shadow=False, cull=cull, mats={"0": MI + mat})
    line = lambda a, b, c, d: p.put(BL + "SM_slab", (a + c) / 2, (b + d) / 2, .012, 0, (c - a, d - b, .02), solid=False, shadow=False, cull=14000, mats={"0": MI + "Line_h"}); W = .13
    for q in p.xs: sheet(q.at - q.road / 2 - .4, Y0, q.at + q.road / 2 + .4, Y1, 0)
    for q in p.ys: sheet(X0, q.at - q.road / 2 - .4, X1, q.at + q.road / 2 + .4, .008)
    clear = lambda v, others, m: all(abs(v - o.at) > o.road / 2 + m for o in others)
    for q in p.ys:
        if q.at == 0: spans = [(X0, -9)]
        else: spans = [(X0, X1)]
        for a, b in spans:
            x = a
            while x < b - 3:
                if clear(x + 1.5, p.xs, 7): line(x, q.at - W / 2, x + 3, q.at + W / 2)
                x += 9
    for q in p.xs:
        y = Y0
        while y < Y1 - 3:
            if clear(y + 1.5, p.ys, 7): line(q.at - W / 2, y, q.at + W / 2, y + 3)
            y += 9
    for a in p.xs:
        for b in p.ys:
            if abs(a.at + 40) > 330 or abs(b.at) > 240: continue
            for s in (-1, 1):
                n = int(b.road / 1.1); x = a.at + s * (a.road / 2 + 2.6)
                if not (b.at == 0 and x > -16): [line(x - 1.3, b.at - b.road / 2 + (k + .28) * b.road / n, x + 1.3, b.at - b.road / 2 + (k + .72) * b.road / n) for k in range(n)]
                n = int(a.road / 1.1); y = b.at + s * (b.road / 2 + 2.6)
                if not (a.at == -16 and abs(y) < 62): [line(a.at - a.road / 2 + (k + .28) * a.road / n, y - 1.3, a.at - a.road / 2 + (k + .72) * a.road / n, y + 1.3) for k in range(n)]


def entries(p):
    import json
    return [dict(m=k[0], c=int(k[1]), sh=int(k[2]), cull=k[3], mats=json.loads(k[4]), **({"box": [round(v * 100, 1) for v in k[5]]} if k[5] else {}), t=v) for k, v in p.inst.items()]


def life(p): return dict(nodes=p.nodes, edges=p.edges, loops=p.loops, parked=p.parked, stand=p.stand, doors=p.doors, signals=len(p.xs) * len(p.ys))
