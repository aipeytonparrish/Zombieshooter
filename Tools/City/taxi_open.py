# The team's taxi: Meshy's closed car opened up, so that men can sit in it and get out of it. Real glass instead of painted windows, two doors on the
# kerb's side that swing, wheels that turn, an inside with seats and a dashboard.
#   blender -b --factory-startup --python Tools/City/taxi_open.py -- [shot]     ->  Saved/Blender/City/Taxi/taxi_*.fbx  (front along +x, metres, ground at 0)
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Matrix, Vector as V
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/City/Taxi/"; GLB = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/city/"
os.makedirs(OUT, exist_ok=True); shot = "shot" in sys.argv; LEN, THICK = 4.6, .035
bpy.ops.wm.read_factory_settings(use_empty=True); SC = bpy.context.scene
MATS = {n: bpy.data.materials.new(n) for n in ("Paint", "Glass", "Liner", "Trim", "Seat", "Bench", "Dash")}
for n, c in (("Paint", (.75, .55, .1, 1)), ("Glass", (.2, .35, .4, 1)), ("Liner", (.5, .48, .44, 1)), ("Trim", (.05, .05, .05, 1)), ("Seat", (.3, .25, .2, 1)), ("Bench", (.3, .25, .2, 1)), ("Dash", (.12, .12, .12, 1))): MATS[n].diffuse_color = c


def load(path, yaw=180.):
    bpy.ops.import_scene.gltf(filepath=path); ob = [o for o in bpy.context.selected_objects if o.type == "MESH"][0]
    bpy.context.view_layer.objects.active = ob; bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.data.transform(Matrix.Rotation(math.radians(yaw), 4, "Z")); return ob


def box(ob):
    c = np.array([v.co for v in ob.data.vertices]); return c.min(0), c.max(0)


ob = load(GLB + "car_taxi.glb"); a, b = box(ob); k = LEN / (b[0] - a[0]); ob.data.transform(Matrix.Scale(k, 4) @ Matrix.Translation((-(a[0] + b[0]) / 2, -(a[1] + b[1]) / 2, -a[2])))


def px(*p):      # (read off a picture of its side, 1830 x 960: Docs say how it was drawn nowhere, the numbers are the outlines one sees)
    return [((200 - x / 3) * .0056432, (160 - y / 3) * .0056432 + .832) for x, y in p]


DOORS = {"f": px((95, 392), (88, 600), (97, 728), (657, 728), (657, 600), (667, 385), (692, 150), (440, 152), (372, 185)),
         "r": px((657, 728), (657, 600), (667, 385), (692, 150), (1087, 148), (1197, 375), (1200, 495), (1110, 550), (1060, 620), (1014, 728))}
SIDE = [px((262, 383), (278, 345), (440, 190), (480, 174), (667, 168), (638, 378)), px((733, 170), (985, 166), (1000, 372), (721, 375)), px((1008, 169), (1072, 172), (1150, 368), (1014, 372)), px((1137, 169), (1505, 172), (1645, 356), (1214, 362))]
SCREEN = [(-.735, 1.085), (.735, 1.085), (.565, 1.435), (-.565, 1.435)]; REAR = [(-.70, 1.10), (.70, 1.10), (.60, 1.405), (-.60, 1.405)]


def inside(poly, u, v):
    hit = False
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
        if (y0 > v) != (y1 > v) and u < (x1 - x0) * (v - y0) / (y1 - y0) + x0: hit = not hit
    return hit


bm = bmesh.new(); bm.from_mesh(ob.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5); uvl = bm.loops.layers.uv.active


def region(f, kind):
    c, n = f.calc_center_median(), f.normal
    if kind in ("L", "R"): return c.y * (1 if kind == "L" else -1) > .5 and .3 < c.z < 1.5 and abs(n.x) < .9 and not (abs(c.y) > .9 and c.z > 1.0)
    if kind == "screen": return .3 < c.x < 1.3 and .98 < c.z < 1.5 and n.x > .2 and abs(c.y) < .85
    return c.x < -1.7 and .98 < c.z < 1.48 and n.x < -.3 and abs(c.y) < .85


def score(poly, kind):
    """Cuts the faces along the outline, so that the edge is a line and not a staircase."""
    ax = (0, 2) if kind in ("L", "R") else (1, 2)
    for (u0, v0), (u1, v1) in zip(poly, poly[1:] + poly[:1]):
        co, no = V((0, 0, 0)), V((0, 0, 0)); co[ax[0]], co[ax[1]] = u0, v0; no[ax[0]], no[ax[1]] = v1 - v0, u0 - u1; L2 = (u1 - u0) ** 2 + (v1 - v0) ** 2; fs = []
        for f in bm.faces:
            c = f.calc_center_median(); t = ((c[ax[0]] - u0) * (u1 - u0) + (c[ax[1]] - v0) * (v1 - v0)) / L2
            if -.12 < t < 1.12 and abs((c - co).dot(no.normalized())) < .09 and region(f, kind): fs.append(f)
        g = list({x for f in fs for x in (*f.verts, *f.edges)}) + fs
        if g: bmesh.ops.bisect_plane(bm, geom=g, plane_co=co, plane_no=no.normalized(), dist=1e-5)


for s in ("L", "R"):
    for p in SIDE + ([DOORS["f"], DOORS["r"]] if s == "R" else []): score(p, s)
score(SCREEN, "screen"); score(REAR, "rear"); bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4]); bm.faces.ensure_lookup_table(); bm.normal_update()
# ---- whose is each face ----
WHEEL = [(1.467, .334), (-1.232, .334)]; part, glass = {}, set()
for f in bm.faces:
    c = f.calc_center_median(); p = "body"
    for s in ("L", "R"):
        if region(f, s):
            if any(inside(q, c.x, c.z) for q in SIDE): glass.add(f)
            if s == "R": p = next((d for d in DOORS if inside(DOORS[d], c.x, c.z)), p)
    if (region(f, "screen") and inside(SCREEN, c.y, c.z)) or (region(f, "rear") and inside(REAR, c.y, c.z)): glass.add(f)
    for i, (x, z) in enumerate(WHEEL):
        if abs(c.y) > .60 and (c.x - x) ** 2 + (c.z - z) ** 2 < .338 ** 2: p = "w%d%s" % (i, "l" if c.y > 0 else "r")
    part[f] = p
bm.faces.index_update(); own = [part[f] for f in bm.faces]; gl = [f in glass for f in bm.faces]; me = bpy.data.meshes.new("all"); bm.to_mesh(me); bm.free(); bpy.data.objects.remove(ob)
print("TAXI faces", len(own), {p: own.count(p) for p in sorted(set(own))}, "glass", sum(gl))
parts = []


def take(name, test, mats, at=(0, 0, 0)):
    o = bpy.data.objects.new("SM_" + name, me.copy()); SC.collection.objects.link(o); o.data.materials.clear(); b = bmesh.new(); b.from_mesh(o.data); b.faces.ensure_lookup_table()
    for f in b.faces: f.material_index = 1 if gl[f.index] and "Glass" in mats else 0
    bmesh.ops.delete(b, geom=[f for f in b.faces if not test(f)], context="FACES")
    for m in mats: o.data.materials.append(MATS[m])
    b.to_mesh(o.data); b.free()
    o.data.transform(Matrix.Translation(-V(at))); o["at"] = at; parts.append(o); return o


def lining(o, test):
    """An inner skin a few centimetres in, and the rim between the two: a door with a thickness."""
    b = bmesh.new(); b.from_mesh(o.data); b.normal_update(); at = V(o["at"]); mid = V((-.4, 0, .95)); fs = [f for f in b.faces if f.material_index == 0 and (f.calc_center_median() + at).z < 1.05 and test(f, f.calc_center_median() + at)]; sel = set(fs); lay = b.loops.layers.uv.active
    vs = {v for f in fs for v in f.verts}; new = {}
    for v in vs:
        n = sum((f.normal for f in v.link_faces if f in sel), V()); n = n.normalized() if n.length > 1e-6 else V((0, 0, 1)); inw = (mid - (v.co + at)); inw.x *= .25
        if n.dot(inw) > 0: n = -n
        new[v] = b.verts.new(v.co - n * THICK)
    for f in fs:
        g = b.faces.new([new[v] for v in reversed(f.verts)]); z = (f.calc_center_median() + at).z; g.material_index = 2 if z > 1.06 else 3; g.smooth = True
    for e in {e for f in fs for e in f.edges}:
        if sum(1 for f in e.link_faces if f in sel) == 1:
            l = next(l for f in e.link_faces if f in sel for l in f.loops if l.edge == e); v0, v1 = l.vert, l.link_loop_next.vert; g = b.faces.new((v1, v0, new[v0], new[v1])); g.material_index = 3
    b.normal_update(); b.to_mesh(o.data); b.free()


body = take("taxi_body", lambda f: own[f.index] == "body", ("Paint", "Glass", "Liner", "Trim"))
lining(body, lambda f, c: -2.05 < c.x < 1.0 and .36 < c.z < 1.56 and ((abs(c.y) > .5 and abs(f.normal.y) > .35) or (c.z > 1.33 and abs(c.y) < .66 and f.normal.z > .5 and c.x < .55 and c.z < 1.535) or (c.z > 1.0 and abs(c.y) < .8)) and abs(c.y) < .9)
HINGE = {"f": (px((95, 400))[0][0], -.80, 0), "r": (px((667, 400))[0][0], -.80, 0)}
for d in "fr": o = take("taxi_door_" + d, lambda f: own[f.index] == d, ("Paint", "Glass", "Liner", "Trim"), HINGE[d]); lining(o, lambda f, c: abs(c.y) < .9)
def seal(o, poly, kind, r=.021):
    """The rubber round a pane: a tube along its outline, laid on the car's own skin. It covers whatever the cut left ragged, from both sides."""
    from mathutils.bvhtree import BVHTree
    global TREE
    if "TREE" not in globals(): t = bmesh.new(); t.from_mesh(me); TREE = BVHTree.FromBMesh(t); t.free()
    pts = []
    for (u0, v0), (u1, v1) in zip(poly, poly[1:] + poly[:1]):
        n = max(2, int(math.hypot(u1 - u0, v1 - v0) / .03))
        for i in range(n):
            u, v = u0 + (u1 - u0) * i / n, v0 + (v1 - v0) * i / n; best = None
            for du, dv in ((0, 0), (.02, 0), (-.02, 0), (0, .02), (0, -.02)):
                at, way = {"L": ((u + du, 2, v + dv), (0, -1, 0)), "R": ((u + du, -2, v + dv), (0, 1, 0)), "screen": ((3, u + du, v + dv), (-1, 0, 0)), "rear": ((-4, u + du, v + dv), (1, 0, 0))}[kind]
                h = TREE.ray_cast(V(at), V(way))[0]
                if h and ((kind in "LR" and .5 < abs(h.y) < .9) or (kind == "screen" and .2 < h.x < 1.35) or (kind == "rear" and h.x < -1.6)): best = V((u, h.y, v)) if kind in "LR" else V((h.x, u, v)); break
            if best: pts.append(best)
    for _ in range(3): pts = [(pts[i - 1] + pts[i] * 2 + pts[(i + 1) % len(pts)]) / 4 for i in range(len(pts))]
    b = bmesh.new(); b.from_mesh(o.data); mid = sum(pts, V()) / len(pts); rings = []; at0 = V(o["at"]); side = {"L": V((0, 1, 0)), "R": V((0, -1, 0)), "screen": V((.75, 0, .66)), "rear": V((-.75, 0, .66))}[kind]
    for i, p in enumerate(pts):
        t = (pts[(i + 1) % len(pts)] - pts[i - 1]).normalized(); a = side - t * side.dot(t); a.normalize(); c = t.cross(a)
        rings.append([b.verts.new(p - at0 - a * .005 + a * (r * .8 * math.sin(k * math.pi / 3)) + c * (r * math.cos(k * math.pi / 3))) for k in range(6)])
    for i in range(len(rings)):
        q, w = rings[i], rings[(i + 1) % len(rings)]
        for k in range(6): f = b.faces.new((q[k], q[(k + 1) % 6], w[(k + 1) % 6], w[k])); f.material_index = 3; f.smooth = True
    b.normal_update(); b.to_mesh(o.data); b.free()


OF = {o.name: o for o in parts}
for i, p in enumerate(SIDE): seal(body, p, "L"); seal(OF[("SM_taxi_door_f", "SM_taxi_door_r", "SM_taxi_door_r", "SM_taxi_body")[i]], p, "R")
seal(body, SCREEN, "screen"); seal(body, REAR, "rear")


# ---- the cloth over the pillars, round the windows and under the roof: even surfaces fitted to the car's own shape. (Until round 10 the ragged skin itself,
# moved inwards: from the back seat the pillars looked torn and the roof had a hole.)
def fit(samples):
    """A smooth surface through what the rays hit: value over two coordinates, the strays thrown out."""
    p = np.array(samples); A = lambda u, v: np.stack([np.ones_like(u), u, v, u * u, u * v, v * v], -1); keep = np.ones(len(p), bool)
    for _ in range(6): c = np.linalg.lstsq(A(p[keep, 0], p[keep, 1]), p[keep, 2], rcond=None)[0]; e = np.abs(A(p[:, 0], p[:, 1]) @ c - p[:, 2]); keep = e < max(.006, 2.2 * np.median(e[keep]))
    print("TAXI fit: %d of %d, mean miss %.1f mm" % (keep.sum(), len(p), e[keep].mean() * 1000)); return lambda u, v: float(A(np.float64(u), np.float64(v)) @ c)


def rays(us, vs, start, way, value):
    got = []
    for u in us:
        for v in vs:
            h = TREE.ray_cast(V(start(u, v)), V(way))[0]
            if h: got.append((u, v, value(h)))
    return got


WIDE = fit(rays(np.linspace(-2.0, .7, 40), np.linspace(1.03, 1.42, 14), lambda x, z: (x, 0, z), (0, 1, 0), lambda h: h.y) + rays(np.linspace(-2.0, .7, 40), np.linspace(1.03, 1.42, 14), lambda x, z: (x, 0, z), (0, -1, 0), lambda h: -h.y))
ROOF = fit([r for r in rays(np.linspace(-2.0, .25, 34), np.linspace(-.52, .52, 15), lambda x, y: (x, y, 1.2), (0, 0, 1), lambda h: h.z) if r[2] > 1.36])
FRONT = fit(rays(np.linspace(-.6, .6, 15), np.linspace(1.1, 1.42, 12), lambda y, z: (-.2, y, z), (1, 0, 0), lambda h: h.x)); BACK = fit(rays(np.linspace(-.6, .6, 15), np.linspace(1.12, 1.4, 10), lambda y, z: (-1.3, y, z), (-1, 0, 0), lambda h: h.x))
CLOTH = .042


def edge_way(poly, u, v):
    best = 9.
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
        L = max((x1 - x0) ** 2 + (y1 - y0) ** 2, 1e-12); t = min(1., max(0., ((u - x0) * (x1 - x0) + (v - y0) * (y1 - y0)) / L)); best = min(best, math.hypot(u - x0 - t * (x1 - x0), v - y0 - t * (y1 - y0)))
    return best


def fine(poly, step=.02):
    out = []
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
        n = max(1, int(math.hypot(x1 - x0, y1 - y0) / step)); out += [(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n) for i in range(n)]
    return out


def under(p, deep=.012):
    """Never through the skin: where the fitted surface runs out past the car's own (the roof's edges, the front corners), it lies just under it."""
    at, n, *_ = TREE.find_nearest(p); n = -n if n.dot(at - V((-.4, 0, .95))) < 0 else n; return at - n * deep if (p - at).dot(n) > -deep else p


def sheet(outer, holes, cuts, place, whose, inward, mat=lambda u, v: 3 if v < 1.052 else 2, step=.022, deep=CLOTH, top=lambda u, v: v > 1.418):
    """A cloth panel: outer outline, windows left out of it, cut along `cuts`; place(u, v, in) -> where that point lies, `in` metres inside the skin."""
    from mathutils.geometry import delaunay_2d_cdt
    vs, es = [], []
    for poly in [outer] + holes + cuts:
        q = fine(poly); a = len(vs); vs += [V(p) for p in q]; es += [(a + i, a + (i + 1) % len(q)) for i in range(len(q))]
    lo, hi = np.min(np.array(outer), 0), np.max(np.array(outer), 0)
    for u in np.arange(lo[0] + step / 2, hi[0], step):
        for v in np.arange(lo[1] + step / 2, hi[1], step):
            if inside(outer, u, v) and not any(inside(h, u, v) for h in holes) and min(edge_way(q, u, v) for q in [outer] + holes + cuts) > step * .45: vs.append(V((u, v)))
    vo, _, fo, *_ = delaunay_2d_cdt(vs, es, [], 0, 1e-6); bms = {}
    def where(p):
        d = min((edge_way(h, p[0], p[1]) for h in holes), default=1.); k = min(1., d / .035); return place(p[0], p[1], .008 + (deep - .008) * math.sqrt(1 - (1 - k) ** 2))
    at3 = [under(V(where(p))) if top(p[0], p[1]) else V(where(p)) for p in vo]      # (only along the roof: round the windows the skin is ragged)
    for f in fo:
        c = sum((vo[i] for i in f), V((0, 0))) / len(f)
        if not inside(outer, c.x, c.y) or any(inside(h, c.x, c.y) for h in holes): continue
        o = whose(c.x, c.y)
        if o not in bms: b = bmesh.new(); b.from_mesh(OF[o].data); bms[o] = (b, {})
        b, mine = bms[o]; off = V(OF[o]["at"]); q = [mine.setdefault(i, None) or mine.__setitem__(i, b.verts.new(at3[i] - off)) or mine[i] for i in f]; n = (at3[f[1]] - at3[f[0]]).cross(at3[f[2]] - at3[f[0]])
        if n.length < 1e-9: continue
        g = b.faces.new(q if n.dot(V(inward)) > 0 else q[::-1]); g.material_index = mat(c.x, c.y); g.smooth = True
    for o, (b, _) in bms.items(): b.normal_update(); b.to_mesh(OF[o].data); b.free()


LOW, TOP = 1.02, 1.438
for s, y in (("L", 1), ("R", -1)):
    zs_ = np.linspace(LOW, TOP, 12); outer = [(FRONT(y * .66, z) + .01, z) for z in zs_] + [(BACK(y * .6, z) - .01, z) for z in zs_[::-1]]
    sheet(outer, SIDE, [DOORS["f"], DOORS["r"]] if s == "R" else [], lambda u, v, i, y=y: (u, y * (WIDE(u, v) - i), v),
          lambda u, v, s=s: "SM_taxi_body" if s == "L" else next(("SM_taxi_door_" + d for d in DOORS if inside(DOORS[d], u, v)), "SM_taxi_body"), (0, -y, 0))
# (the doors' own cards below the glass: dark, with a strip of cloth, an armrest and a handle; the ragged lining stays behind them as the doors' thickness)
CARD = fit(rays(np.linspace(-1.35, .9, 40), np.linspace(.40, 1.0, 16), lambda x, z: (x, 0, z), (0, 1, 0), lambda h: h.y) + rays(np.linspace(-1.35, .9, 40), np.linspace(.40, 1.0, 16), lambda x, z: (x, 0, z), (0, -1, 0), lambda h: -h.y))
INSERT = [(-.02, .62, .62, .88), (-1.02, -.22, .62, .88)]      # (x from, to; z from, to: front door, rear door)
for s, y in (("L", 1), ("R", -1)):
    sheet([(-1.42, .30), (1.0, .30), (1.0, 1.045), (-1.42, 1.045)], [], [DOORS["f"], DOORS["r"]] + [[(a, c), (b_, c), (b_, d), (a, d)] for a, b_, c, d in INSERT], lambda u, v, i, y=y: (u, y * (CARD(u, v) - .066), v),
          lambda u, v, s=s: "SM_taxi_body" if s == "L" else next(("SM_taxi_door_" + d for d in DOORS if inside(DOORS[d], u, v)), "SM_taxi_body"), (0, -y, 0),
          lambda u, v: 2 if any(a < u < b_ and c < v < d for a, b_, c, d in INSERT) else 3, .025)
body_ = lambda u, v: "SM_taxi_body"
sheet([(-.76, LOW), (.76, LOW), (.62, 1.47), (-.62, 1.47)], [SCREEN], [], lambda u, v, i: (FRONT(u, v) - i, u, v), body_, (-1, 0, 0))
sheet([(-.72, LOW), (.72, LOW), (.62, 1.45), (-.62, 1.45)], [REAR], [], lambda u, v, i: (BACK(u, v) + i, u, v), body_, (1, 0, 0))
xf, xb = FRONT(0, 1.43) + .02, BACK(0, 1.40) - .02
sheet([(xb, -.64), (xf, -.64), (xf, .64), (xb, .64)], [], [], lambda u, v, i: (u, v, ROOF(u, v) - .035 - .03 * max(0., (abs(v) - .5) / .14) ** 2), body_, (0, 0, -1), lambda u, v: 2, .04, top=lambda u, v: abs(v) > .56 or u > xf - .10 or u < xb + .10)
# ---- what hangs from it: two sun visors, the mirror, a handle over each passenger's window ----
b = bmesh.new(); b.from_mesh(body.data)


def bar(mat, size, at, turn=(0, 0, 0), round_=.006):
    from mathutils import Euler
    was = set(b.faces); g = bmesh.ops.create_cube(b, size=1, matrix=Matrix.Translation(at) @ Euler([math.radians(a) for a in turn]).to_matrix().to_4x4() @ Matrix.Diagonal((*size, 1)))
    es = list({e for v in g["verts"] for e in v.link_edges}); bmesh.ops.bevel(b, geom=es, offset=min(round_, min(size) * .45), segments=3, profile=.5, affect="EDGES")
    for f in set(b.faces) - was: f.material_index = mat; f.smooth = True


tilt = math.degrees(math.atan2(FRONT(.3, 1.40) - FRONT(.3, 1.20), .20))
for y in (.33, -.33): z = 1.365; bar(2, (.016, .40, .125), (FRONT(y, z) - .075, y, z), (0, tilt + 10, 0), .008)
bar(3, (.022, .215, .062), (FRONT(0, 1.36) - .085, .0, 1.345), (0, -6, 4), .01); bar(3, (.012, .014, .07), (FRONT(0, 1.40) - .06, 0, 1.385), (0, 30, 0), .004)
for x, y in ((-.28, .1), (-1.22, .1), (-.28, -.1), (-1.22, -.1)):
    sgn = 1 if y > 0 else -1; w = WIDE(x, 1.41) - CLOTH; bar(3, (.15, .014, .018), (x, sgn * (w - .030), 1.400), (0, 0, 0), .006)
    for e in (-.068, .068): bar(3, (.016, .036, .018), (x + e, sgn * (w - .014), 1.404), (0, 0, 0), .005)
for a, b_, c, d in INSERT:      # (the driver's side: armrest, handle, window crank)
    x = (a + b_) / 2; w = CARD(x, .66) - .07; bar(3, (.34, .055, .05), (x - .04, w - .022, .665), (0, 0, 0), .015); bar(3, (.10, .016, .022), (x + .20, w - .008, .83), (0, 0, 0), .006); bar(3, (.018, .03, .09), (x + .16, w - .012, .60), (0, 22, 0), .006)
b.normal_update(); b.to_mesh(body.data); b.free()
for d_, (a, b_, c, d) in zip("fr", INSERT):      # (and on the two doors that swing)
    o = OF["SM_taxi_door_" + d_]; at0 = V(o["at"]); b = bmesh.new(); b.from_mesh(o.data); x = (a + b_) / 2; w = CARD(x, .66) - .07
    for size, p, turn, r in (((.34, .055, .05), (x - .04, -(w - .022), .665), (0, 0, 0), .015), ((.10, .016, .022), (x + .20, -(w - .008), .83), (0, 0, 0), .006), ((.018, .03, .09), (x + .16, -(w - .012), .60), (0, 22, 0), .006)): bar(3, size, tuple(V(p) - at0), turn, r)
    b.normal_update(); b.to_mesh(o.data); b.free()
for i, (x, z) in enumerate(WHEEL):
    for s in "lr": take("taxi_wheel_%d%s" % (i, s), lambda f: own[f.index] == "w%d%s" % (i, s), ("Paint",), (x, .74 if s == "l" else -.74, z))
# ---- the inside ----
ins = []


def furn(name, mat, want, at, yaw):
    """want: wide across the car, metres; at: where its front edge's middle and its underside go."""
    o = load(GLB + name + ".glb", yaw); a, b = box(o); k = want / (b[1] - a[1]); o.data.transform(Matrix.Scale(k, 4) @ Matrix.Translation((-(a[0] + b[0]) / 2, -(a[1] + b[1]) / 2, -a[2]))); o.data.transform(Matrix.Translation(at)); o.data.materials.clear(); o.data.materials.append(MATS[mat])
    a, b = box(o); print("TAXI", name, "x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % (a[0], b[0], a[1], b[1], a[2], b[2])); ins.append(o)


YAW = dict(seat=float(os.environ.get("YSEAT", 90)), bench=float(os.environ.get("YBENCH", 90)), dash=float(os.environ.get("YDASH", -90)))
for y in (.37, -.37): furn("taxi_seat", "Seat", .52, (-.02, y, .27), YAW["seat"])
furn("taxi_bench", "Bench", 1.36, (-.98, 0, .27), YAW["bench"]); furn("taxi_dash", "Dash", 1.40, (.80, 0, .36), YAW["dash"])
bpy.ops.object.select_all(action="DESELECT"); fl = bpy.data.meshes.new("floor"); b = bmesh.new()
for x0, x1, y0, y1, z0, z1 in ((-2.05, 1.27, -.74, .74, .24, .27), (1.24, 1.27, -.74, .74, .27, .94), (-1.42, -1.38, -.72, .72, .27, .98), (-2.1, -1.4, -.72, .72, .60, .62), (.93, 1.27, .675, .70, .27, 1.02), (.96, 1.27, -.70, -.675, .27, 1.02)):
    bmesh.ops.create_cube(b, size=1, matrix=Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)) @ Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1)))
b.loops.layers.uv.new("UVMap"); b.to_mesh(fl); b.free(); o = bpy.data.objects.new("floor", fl); SC.collection.objects.link(o); fl.materials.append(MATS["Trim"]); ins.append(o)
for o in ins: o.select_set(True)
bpy.context.view_layer.objects.active = ins[0]; bpy.ops.object.join(); ins[0].name = "SM_taxi_inside"; ins[0]["at"] = (0, 0, 0); parts.append(ins[0])
if shot:
    SC.render.engine = "BLENDER_WORKBENCH"; SC.display.shading.light = "STUDIO"; SC.display.shading.color_type = "MATERIAL"; SC.render.resolution_x, SC.render.resolution_y = 900, 560; SC.display.shading.show_backface_culling = True
    for o in parts:
        o.location = V(o["at"])
        if "door" in o.name: o.rotation_euler.z = math.radians(-58)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); SC.collection.objects.link(cam); SC.camera = cam; cam.data.lens = 30; cam.data.clip_start = .01
    for i, (at, to, hide) in enumerate((((-.80, .43, 1.24), (2, -.25, 1.05), ()), ((-.80, -.43, 1.24), (.3, .9, 1.1), ()), ((2.9, -3.4, 1.7), (0, -.2, .8), ()), ((-2.6, -3.0, 2.2), (-.2, 0, .8), ()), ((-.62, -.05, 1.25), (2, -.1, 1.0), ()), ((.6, -2.2, 3.0), (-.1, 0, 1.3), ()), ((1.8, 1.6, 2.6), (0, 0, 1.3), ()), ((0, -4.4, 1.0), (0, 0, .85), ("SM_taxi_body", "SM_taxi_door_f", "SM_taxi_door_r")))):
        for o in parts: o.hide_render = o.name in hide
        cam.data.lens = 18 if i in (0, 1, 4) else 30; cam.location = at; cam.rotation_euler = (V(to) - V(at)).to_track_quat("-Z", "Y").to_euler(); SC.render.filepath = OUT + "shot%d.png" % i; bpy.ops.render.render(write_still=True)
    for o in parts: o.rotation_euler.z = 0; o.hide_render = False
rows = {}
for o in parts:
    o.location = (0, 0, 0); rows[o.name] = [round(float(x), 4) for x in o["at"]]; bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=OUT + o.name[3:] + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False); print("TAXI", o.name, len(o.data.polygons), "at", rows[o.name])
