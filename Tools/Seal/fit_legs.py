# Every pair of trousers over every pair of boots. cut_body.py tells boot from trouser by colour, which left the laces of dark
# shoes on three hems, streaked sleeves where a low shoe should have a top, and cloth inside the tall boots exactly as wide as
# they are. This takes each man's Legs and Feet from <name>_parts.blend and makes:
#   Legs      a clean slanted hem that clears every shoe (trousers bloused into tall boots: nothing below the cuff)
#   LegsLong  bloused trousers let down, for low shoes: the calf's own cloth mirrored below the cuff
#   Feet      the shoe with its own laces back and a plain sock in it
#   FeetIn    a tall boot drawn in, for under trousers that hang over it
#   blender -b --factory-startup --python Tools/Seal/fit_legs.py -- [--only ABC] [--dry 1] [--shot out.png]
import bpy, bmesh, sys, os, math
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"only": "", "dry": "0", "shot": "", "men": "ABCDEFGH"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
MEN = A["men"]; TALL = "BEQ"      # (tall boots and bloused trousers come from the same scans)
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
arms, legs, feet = {}, {}, {}
for X in MEN:
    n = "SK_ZS_Op" + X
    with bpy.data.libraries.load(CH + n + "/" + n + "_parts.blend") as (s, d): d.objects = [o for o in s.objects]
    for o in d.objects: sc.collection.objects.link(o)
    bpy.context.view_layer.update()
    arms[X] = [o for o in d.objects if o.type == "ARMATURE"][0]
    legs[X] = [o for o in d.objects if o.name.split(".")[0] == n + "_Legs"][0]; feet[X] = [o for o in d.objects if o.name.split(".")[0] == n + "_Feet"][0]
    for o in d.objects:
        if o not in (arms[X], legs[X], feet[X]): bpy.data.objects.remove(o)
J = {b.name: np.array(arms[MEN[0]].matrix_world @ b.head_local) for b in arms[MEN[0]].data.bones}
SIDES = {"l": np.sign(J["foot_l"][0]), "r": np.sign(J["foot_r"][0])}
def axis(s, z):
    a, b = J["foot_" + s], J["calf_" + s]; t = (np.asarray(z) - a[2]) / (b[2] - a[2]); t = np.clip(t, 0, 1.0)
    return a[:2] + (b[:2] - a[:2]) * t[..., None]
def hem(y, fwd=0.118, back=0.084):      # (the hem's height by how far back on the leg: higher over the instep)
    return np.interp(y, [-0.07, 0.07], [fwd, back])
NA = 48
def texture(X):
    im = bpy.data.images.load(CH + "SK_ZS_Op%s/SK_ZS_Op%s_BaseColor.png" % (X, X), check_existing=True); c = im.copy(); c.scale(1024, 1024)
    px = np.empty(1024 * 1024 * 4, np.float32); c.pixels.foreach_get(px); return px.reshape(1024, 1024, 4)[:, :, :3]
TEX = {X: texture(X) for X in MEN}
def lum_of(X, u, v): return float(TEX[X][int((v % 1) * 1023), int((u % 1) * 1023)] @ np.array([.3, .59, .11]))
def world(ob, bm): bm.transform(ob.matrix_world)
def face_info(X, bm):
    uv = bm.loops.layers.uv.active; out = []
    for f in bm.faces:
        q = [l[uv].uv for l in f.loops]; ar = abs((q[1] - q[0]).cross(q[2] - q[0])) if len(q) == 3 else 0
        c = sum(q, Vector((0, 0))) / len(q); out.append((ar < 1e-10, lum_of(X, c.x, c.y)))
    return out
def open_bm(ob): bm = bmesh.new(); bm.from_mesh(ob.data); world(ob, bm); bm.faces.ensure_lookup_table(); return bm

# ---- 1. sort the faces: sleeves of cut_body out, laces from the hem back to the shoe
L_, F_ = {}, {}
for X in MEN:
    lb, fb = open_bm(legs[X]), open_bm(feet[X]); li, fi = face_info(X, lb), face_info(X, fb)
    cloth = float(np.median([l for (sl, l), f in zip(li, lb.faces) if not sl and 0.35 < f.calc_center_median().z < 0.9]))
    # dark or coloured scraps at the hem
    sc_ = [f for f, (sl, l) in zip(lb.faces, li) if not sl and f.calc_center_median().z < 0.17 and l < cloth * 0.55]
    n0 = len(sc_)
    if X not in TALL and sc_:
        keep = {f.index for f in sc_}; vmap = {}; uvl, uvf = lb.loops.layers.uv.active, fb.loops.layers.uv.active; dl, df = lb.verts.layers.deform.active, fb.verts.layers.deform.active
        gl = {g.index: g.name for g in legs[X].vertex_groups}; gf = {g.name: g.index for g in feet[X].vertex_groups}
        for f in sc_:
            vs = []
            for v in f.verts:
                if v not in vmap:
                    w = fb.verts.new(v.co); vmap[v] = w
                    for g, x in v[dl].items():
                        if gl[g] in gf: w[df][gf[gl[g]]] = x
                vs.append(vmap[v])
            try: nf = fb.faces.new(vs)
            except ValueError: continue
            nf.smooth = True
            for a, b in zip(nf.loops, f.loops): a[uvf].uv = b[uvl].uv
    gone = [f for f, (sl, l) in zip(lb.faces, li) if (sl and f.calc_center_median().z < 0.6)]
    bmesh.ops.delete(lb, geom=list(set(gone) | set(sc_ if X not in TALL else [])), context="FACES")
    if X not in TALL: bmesh.ops.delete(fb, geom=[f for f, (sl, l) in zip(list(fb.faces)[:len(fi)], fi) if sl], context="FACES")
    L_[X], F_[X] = lb, fb; print("LEGS", X, "cloth %.2f laces moved %d sleeves out %d" % (cloth, n0, len(gone)), flush=True)

def polar(P, s):
    c = axis(s, P[:, 2]); d = P[:, :2] - c; return np.hypot(d[:, 0], d[:, 1]), (np.arctan2(d[:, 1], d[:, 0]) + math.pi) / (2 * math.pi) * NA
def side_of(bm, s): return [v for v in bm.verts if np.sign(v.co.x) == SIDES[s]]
def pts(vs): return np.array([list(v.co) for v in vs]) if vs else np.zeros((0, 3))
def wts(ob, bm, names):      # how much of each point follows the foot
    dl = bm.verts.layers.deform.active; ids = {g.index for g in ob.vertex_groups if g.name.startswith(names)}
    return lambda v: sum(x for g, x in v[dl].items() if g in ids)
def setw(ob, bm, v, w):      # w: {bone: weight}
    dl = bm.verts.layers.deform.active; v[dl].clear()
    for n, x in w.items():
        if x > 1e-4: v[dl][(ob.vertex_groups.get(n) or ob.vertex_groups.new(name=n)).index] = x

# ---- 2. the shoes: what stands above the ankle stays inside one shape that every trouser leg clears
def limit(theta, z):      # the largest a boot may be there (metres from the shin line), by direction; front is -Y
    a = theta / NA * 2 * math.pi - math.pi; cx, sy = np.cos(a), np.sin(a)
    rx = 0.051; ry = np.where(sy < 0, 0.056, 0.061); r = 1 / np.sqrt((cx / rx) ** 2 + (sy / ry) ** 2)
    low = np.clip((0.150 - z) / 0.045, 0, 1); return r + low * np.where(sy < 0, 0.050, 0.012)      # (the instep comes out of it below)
def sock(X, bm, ob, top):
    uv = bm.loops.layers.uv.active; info = face_info(X, bm); fs = list(bm.faces); mids = [(l, f) for (sl, l), f in zip(info, fs) if not sl and l > 0.012]; mids.sort(key=lambda q: q[0]); f = mids[int(len(mids) * 0.10)][1]
    u = sum((l[uv].uv for l in f.loops), Vector((0, 0))) / 3
    for s in "lr":
        rings = []; zs = np.linspace(0.075, top, 12)
        for z in zs:
            c = axis(s, z); g = np.interp(z, [0.075, 0.13, 0.30], [0.90, 0.86, 1.0]); ring = []
            for k in range(20):
                a = k / 20 * 2 * math.pi; v = bm.verts.new((c[0] + 0.041 * g * math.cos(a), c[1] + (0.046 if math.sin(a) > 0 else 0.041) * g * math.sin(a), z))
                w = float(np.clip((z - 0.085) / 0.05, 0, 1)); setw(ob, bm, v, {"calf_" + s: w, "foot_" + s: 1 - w}); ring.append(v)
            rings.append(ring)
        for a, b in zip(rings, rings[1:]):
            for k in range(20):
                f = bm.faces.new((a[k], a[(k + 1) % 20], b[(k + 1) % 20], b[k])); f.smooth = True
                for l in f.loops: l[uv].uv = u
def level(X, bm):
    # some men stood on their toes in the scan: toes 3 cm in the ground, heel up through every hem. Flat on the floor, all of them.
    for sd in "lr":
        vs = [v for v in side_of(bm, sd) if v.co.z < 0.22]; P = pts(vs); j = J["foot_" + sd]; first = None
        for _ in range(3):
            def low(a, b): q = P[(P[:, 1] > a) & (P[:, 1] < b)]; return float(np.percentile(q[:, 2], 1.0)), float((a + b) / 2)
            (zb, yb), (zh, yh) = low(-0.11, -0.07), low(0.05, 0.09); ang = -math.atan2(zh - zb, yh - yb); first = first or (zb, zh)
            W = np.clip((0.17 - P[:, 2]) / 0.07, 0, 1); P = bend(P, W, sd, math.degrees(ang)); P[:, 2] -= W * min(low(-0.11, -0.07)[0], low(0.05, 0.09)[0])
        for v, p in zip(vs, P): v.co = p
        print("LEVEL", X, sd, "ball %.1f heel %.1f cm" % (first[0] * 100, first[1] * 100), "-> %.1f %.1f" % (low(-0.11, -0.07)[0] * 100, low(0.05, 0.09)[0] * 100), flush=True)
def bend(P, W, s, deg):      # the points as the foot tips (toes down +), by how much of each follows it
    a = math.radians(deg); c = J["foot_" + s]; q = P - c; y = q[:, 1] * math.cos(a) - q[:, 2] * math.sin(a); z = q[:, 1] * math.sin(a) + q[:, 2] * math.cos(a)
    return P * (1 - W[:, None]) + (np.stack([q[:, 0], y, z], 1) + c) * W[:, None]
def heel(X, bm):      # (and no heel longer than the longest that every hem clears)
    for v in bm.verts:
        if v.co.y > 0.116 and v.co.z < 0.2: v.co.y = 0.116 + 0.012 * math.tanh((v.co.y - 0.116) / 0.012)
for X in MEN: level(X, F_[X]); heel(X, F_[X])
IN = {}
for X in MEN:
    if X in TALL:
        IN[X] = F_[X].copy(); bm = IN[X]
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z > 0.250], context="VERTS")
    else: bm = F_[X]
    ob = feet[X]
    for s in "lr":
        vs = [v for v in side_of(bm, s) if v.co.z > 0.095]; P = pts(vs); r, t = polar(P, s); m = limit(t, P[:, 2]); c = axis(s, P[:, 2]); dl = bm.verts.layers.deform.active
        soft = np.where(r > m * 0.9, m * 0.9 + (m * 0.1) * np.tanh((r - m * 0.9) / (m * 0.1)), r)
        for v, p, r0, r1, c0 in zip(vs, P, r, soft, c):
            v.co.x, v.co.y = c0 + (p[:2] - c0) * (r1 / max(r0, 1e-5))
            w = float(np.clip((p[2] - 0.11) / 0.06, 0, 1))      # (above the ankle it goes with the shin, as the cloth over it does)
            if w > 0:
                old = {ob.vertex_groups[g].name: x * (1 - w) for g, x in v[dl].items()}; old["calf_" + s] = old.get("calf_" + s, 0) + w; setw(ob, bm, v, old)
    sock(X, bm, ob, 0.255)      # (no higher than the cloth is let out: at 0.30 it stood out of three shins)

# ---- 3. the trousers
SHOES = {X: (IN[X] if X in TALL else F_[X], feet[X]) for X in MEN}
NZ = 40; ZS = np.linspace(0.08, 0.275, NZ); need = {s: np.zeros((NZ, NA)) for s in "lr"}
SH = {}
for X, (bm, ob) in SHOES.items():
    fw = wts(ob, bm, ("foot_", "ball_"))
    for s in "lr":
        vs = side_of(bm, s); P = pts(vs); W = np.array([min(1, fw(v)) for v in vs]); SH[X, s] = (P, W)
        for deg in (-18, -9, 0, 9, 18, 26):
            Q = bend(P, W, s, deg); Q = Q[(Q[:, 2] > hem(Q[:, 1]) - 0.004) & (Q[:, 2] < 0.27)]; r, t = polar(Q, s); Q, t, r = Q[r < 0.10], t[r < 0.10], np.minimum(r[r < 0.10], 0.088)
            iz = np.clip(np.round((Q[:, 2] - ZS[0]) / (ZS[1] - ZS[0])).astype(int), 0, NZ - 1); np.maximum.at(need[s], (iz, t.astype(int) % NA), r)
for s in "lr":
    n = need[s]
    for _ in range(2): n = np.maximum.reduce([n, np.roll(n, 1, 1), np.roll(n, -1, 1), np.pad(n, ((1, 0), (0, 0)))[:-1], np.pad(n, ((0, 1), (0, 0)))[1:]])
    for _ in range(3): n = (n + np.roll(n, 1, 1) + np.roll(n, -1, 1) + np.pad(n, ((1, 0), (0, 0)), mode="edge")[:-1] + np.pad(n, ((0, 1), (0, 0)), mode="edge")[1:]) / 5
    need[s] = n + 0.006
def widen(bm):
    for s in "lr":
        vs = [v for v in side_of(bm, s) if v.co.z < 0.30]; P = pts(vs); r, t = polar(P, s); it = t.astype(int) % NA
        iz = (P[:, 2] - ZS[0]) / (ZS[1] - ZS[0]); iz = np.clip(np.round(iz).astype(int), 0, NZ - 1)
        # by direction and height: how far the inmost fold has to come out, eased over its neighbours so the folds stay folds
        push = np.zeros((NZ, NA)); d = np.maximum(need[s][iz, it] - r, 0); np.maximum.at(push, (iz, it), d)
        for _ in range(3): push = np.maximum(push, (push + np.roll(push, 1, 1) + np.roll(push, -1, 1) + np.pad(push, ((1, 0), (0, 0)), mode="edge")[:-1] + np.pad(push, ((0, 1), (0, 0)), mode="edge")[1:]) / 5)
        c = axis(s, P[:, 2]); fade = np.clip((0.30 - P[:, 2]) / 0.04, 0, 1); r1 = np.maximum(r + push[iz, it] * fade, 0); print("    widened %s by up to %.1f cm" % (s, 100 * push.max()))
        for v, p, a, b, c0 in zip(vs, P, r, r1, c): v.co.x, v.co.y = c0 + (p[:2] - c0) * (b / max(a, 1e-5))
def carry_down(bm, X):      # (a leg that ends above the boot's collar, as a dry suit's does: cut level where it still is cloth all round, and carried on down to where a hem can be cut)
    uv = bm.loops.layers.uv.active
    for s in "lr" if X in A["only"] else "":
        low = lambda: [e for e in bm.edges if e.is_boundary and np.sign(e.verts[0].co.x) == SIDES[s] and max(v.co.z for v in e.verts) < 0.26]
        ed = [e for e in low() if min(v.co.z for v in e.verts) > 0.08]
        if not ed: continue
        z0 = float(np.percentile([v.co.z for e in ed for v in e.verts], 92)) + 0.004
        gs = [f for f in bm.faces if np.sign(f.calc_center_median().x) == SIDES[s] and f.calc_center_median().z < 0.35]; ge = {e for f in gs for e in f.edges}; gv = {v for f in gs for v in f.verts}
        bmesh.ops.bisect_plane(bm, geom=gs + list(ge) + list(gv), dist=1e-5, plane_co=Vector((0, 0, z0)), plane_no=Vector((0, 0, 1)), clear_inner=True)
        ed = [e for e in low() if max(abs(v.co.z - z0) for v in e.verts) < 0.002]; made_ = []
        q = [f for f in bm.faces if np.sign(f.calc_center_median().x) == SIDES[s] and z0 < f.calc_center_median().z < z0 + 0.10]; l_ = [lum_of(X, *(sum((l[uv].uv for l in f.loops), Vector((0, 0))) / len(f.loops))) for f in q]; plain = sum((l[uv].uv for l in q[int(np.argsort(l_)[len(l_) // 2])].loops), Vector((0, 0))) / 3
        for k_ in range(6):
            r = bmesh.ops.extrude_edge_only(bm, edges=ed); nv = [v for v in r["geom"] if isinstance(v, bmesh.types.BMVert)]; ed = [e for e in r["geom"] if isinstance(e, bmesh.types.BMEdge)]; made_ += [f for f in r["geom"] if isinstance(f, bmesh.types.BMFace)]
            P = pts(nv); z1 = P[:, 2] + (0.07 - P[:, 2]) / (6 - k_); move = axis(s, z1) - axis(s, P[:, 2]); near = {v: [e.other_vert(v).co.copy() for e in v.link_edges if e.is_boundary] for v in nv}
            for v, z, m_ in zip(nv, z1, move):
                c = v.co.lerp(sum(near[v], Vector()) / len(near[v]), 0.5) if near[v] else v.co; v.co = (c.x + m_[0], c.y + m_[1], z)      # (and its folds die out on the way)
        for f in made_:
            f.smooth = True
            for l in f.loops: l[uv].uv = plain
        print("    leg %s cut level at %.1f cm and carried down" % (s, 100 * z0))
def finish_hem(bm, ob, X):
    # cut along the slanted plane, even the ring, then turn it in and up like a real hem
    fwd, back = 0.118, 0.084
    n = Vector((0, -(fwd - back) / 0.14 * -1, 1)); 
    for s in "lr":
        c = J["foot_" + s]; y0 = float(axis(s, 0.1)[1]); gs = [f for f in bm.faces if np.sign(f.calc_center_median().x) == SIDES[s] and f.calc_center_median().z < 0.25]
        ge = {e for f in gs for e in f.edges}; gv = {v for f in gs for v in f.verts}
        bmesh.ops.bisect_plane(bm, geom=gs + list(ge) + list(gv), dist=1e-5, plane_co=Vector((c[0], y0, (fwd + back) / 2)), plane_no=n, clear_inner=True)
    # scraps cut loose
    seen = set(); bm.verts.ensure_lookup_table()
    for v0 in list(bm.verts):
        if v0 in seen or not v0.is_valid: continue
        st, isle = [v0], []; seen.add(v0)
        while st:
            v = st.pop(); isle.append(v)
            for e in v.link_edges:
                w = e.other_vert(v)
                if w not in seen: seen.add(w); st.append(w)
        if len(isle) < 150 and max(v.co.z for v in isle) < 0.3: bmesh.ops.delete(bm, geom=isle, context="VERTS")
    uv = bm.loops.layers.uv.active; lined = []
    for s in "lr":
        ed = [e for e in bm.edges if e.is_boundary and np.sign(e.verts[0].co.x) == SIDES[s] and max(v.co.z for v in e.verts) < 0.135]
        # (the ring itself, evened: every fold ended in a frill of its own, like a lettuce leaf)
        ring = list({v for e in ed for v in e.verts}); near = [v for v in side_of(bm, s) if v.co.z < 0.165]; RP, NP = pts(ring), pts(near); rr, rt = polar(RP, s); nr, nt = polar(NP, s)
        env = np.full(NA, np.nan)
        for k in range(NA):
            d = np.abs((rt - k - 0.5 + NA / 2) % NA - NA / 2) < 1.5
            if d.any(): env[k] = np.percentile(rr[d], 70)
        ok = np.isfinite(env); ks = np.arange(NA); env = np.interp(ks, np.concatenate([ks[ok] - NA, ks[ok], ks[ok] + NA]), np.tile(env[ok], 3))
        for _ in range(12): env = (np.roll(env, 1) + 2 * env + np.roll(env, -1)) / 4
        want = np.interp(nt, np.arange(-1, NA + 1) + 0.5, np.concatenate([env[-1:], env, env[:1]])); up = NP[:, 2] - hem(NP[:, 1], fwd, back); k = np.clip(1 - up / 0.045, 0, 1) ** 1.5 * 0.92; c = axis(s, NP[:, 2])
        iz = np.clip(np.round((NP[:, 2] - ZS[0]) / (ZS[1] - ZS[0])).astype(int), 0, NZ - 1); want = np.maximum(want, need[s][iz, nt.astype(int) % NA] - 0.002)      # (never back inside a shoe)
        for v, p, a, b, q, c0 in zip(near, NP, nr, want, k, c): v.co.x, v.co.y = c0 + (p[:2] - c0) * ((a + (b - a) * q) / max(a, 1e-5))
        for step, (dr, dz) in enumerate(((-0.003, -0.0015), (-0.007, 0.008), (-0.006, 0.014))):
            r = bmesh.ops.extrude_edge_only(bm, edges=ed); lined += [f for f in r["geom"] if isinstance(f, bmesh.types.BMFace)]; nv = [v for v in r["geom"] if isinstance(v, bmesh.types.BMVert)]; ed = [e for e in r["geom"] if isinstance(e, bmesh.types.BMEdge)]
            P = pts(nv); rr, _ = polar(P, s); c = axis(s, P[:, 2])
            for v, p, a, c0 in zip(nv, P, rr, c): v.co.x, v.co.y = c0 + (p[:2] - c0) * ((a + dr) / max(a, 1e-5)); v.co.z += dz
    q = [f for f in bm.faces if 0.25 < f.calc_center_median().z < 0.45]; l_ = [lum_of(X, *(sum((l[uv].uv for l in f.loops), Vector((0, 0))) / len(f.loops))) for f in q]; u = sum((l[uv].uv for l in q[int(np.argsort(l_)[len(l_) // 3])].loops), Vector((0, 0))) / 3
    for f in lined:      # (one plain piece of cloth inside: the edge it came from had a little of the old boot in it)
        f.smooth = True
        for l in f.loops: l[uv].uv = u
def let_down(bm, ob, X):
    # bloused trousers, let down: the cuff goes, and the leg above it comes again below it, upside down, narrowing to the hem
    cut, top = 0.385, 0.62
    bmesh.ops.bisect_plane(bm, geom=list(bm.verts) + list(bm.edges) + list(bm.faces), dist=1e-5, plane_co=(0, 0, cut), plane_no=(0, 0, 1), clear_inner=True)
    geo = [f for f in bm.faces if f.calc_center_median().z < top + 0.10]; d = bmesh.ops.duplicate(bm, geom=geo + list({e for f in geo for e in f.edges}) + list({v for f in geo for v in f.verts}))
    nv = [v for v in d["geom"] if isinstance(v, bmesh.types.BMVert)]; nf = [f for f in d["geom"] if isinstance(f, bmesh.types.BMFace)]
    for s in "lr":
        vs = [v for v in nv if np.sign(v.co.x) == SIDES[s]]; P = pts(vs); c = axis(s, P[:, 2]); z1 = 2 * cut - P[:, 2]; c1 = axis(s, z1); rel = P[:, :2] - c
        r = np.hypot(rel[:, 0], rel[:, 1]); med = np.array([np.median(r[np.abs(P[:, 2] - z) < 0.01]) if (np.abs(P[:, 2] - z) < 0.01).any() else 0.08 for z in np.linspace(cut, top + .1, 24)]); m = np.interp(P[:, 2], np.linspace(cut, top + .1, 24), med)
        want = np.interp(z1, [0.08, 0.20, cut], [0.074, 0.076, med[0]]); q = np.clip(want / m, 0.4, 1.3)[:, None]
        for v, z, a, k in zip(vs, z1, c1, rel * q):
            v.co = (a[0] + k[0], a[1] + k[1], z); w = float(np.clip((0.40 - z) / 0.05, 0, 1)); setw(ob, bm, v, {"calf_" + s: 1.0})
    bmesh.ops.reverse_faces(bm, faces=nf); bmesh.ops.delete(bm, geom=[f for f in nf if f.is_valid and f.calc_center_median().z < 0.06], context="FACES")
    bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts if abs(v.co.z - cut) < 0.002], dist=0.0006)
    for k_ in range(14):      # (where the two meet, the folds would bounce back: eased)
        near = [v for v in bm.verts if abs(v.co.z - cut) < 0.03 and not v.is_boundary]; new = [(v, v.co.lerp(sum((e.other_vert(v).co for e in v.link_edges), Vector()) / len(v.link_edges), 0.6 * (1 - abs(v.co.z - cut) / 0.03))) for v in near]
        for v, c in new: v.co = c
def cuff(X, bm):      # bloused cuffs stand clear of both pairs of tall boots, not only of the pair they were scanned with
    zs = np.linspace(0.20, 0.44, 25)
    for s in "lr":
        n = np.zeros((25, NA))
        for Y in TALL:
            P = pts(side_of(F_[Y], s)); P = P[(P[:, 2] > 0.19) & (P[:, 2] < 0.45)]; r, t = polar(P, s); iz = np.clip(np.round((P[:, 2] - zs[0]) / 0.01).astype(int), 0, 24); np.maximum.at(n, (iz, t.astype(int) % NA), r)
        for _ in range(2): n = np.maximum.reduce([n, np.roll(n, 1, 1), np.roll(n, -1, 1), np.pad(n, ((1, 0), (0, 0)))[:-1], np.pad(n, ((0, 1), (0, 0)))[1:]])
        vs = [v for v in side_of(bm, s) if v.co.z < 0.45]; P = pts(vs); r, t = polar(P, s); iz = np.clip(np.round((P[:, 2] - zs[0]) / 0.01).astype(int), 0, 24); it = t.astype(int) % NA; push = np.zeros((25, NA))
        out = r > 0.75 * np.interp(P[:, 2], zs, np.median(n, 1)); np.maximum.at(push, (iz[out], it[out]), np.maximum(n[iz, it] + 0.004 - r, 0)[out])
        for _ in range(4): push = np.maximum(push, (push + np.roll(push, 1, 1) + np.roll(push, -1, 1) + np.pad(push, ((1, 0), (0, 0)), mode="edge")[:-1] + np.pad(push, ((0, 1), (0, 0)), mode="edge")[1:]) / 5)
        c = axis(s, P[:, 2]); r1 = r + push[iz, it] * np.clip((0.45 - P[:, 2]) / 0.05, 0, 1); print("    cuff %s %s out by up to %.1f cm" % (X, s, push.max() * 100))
        for v, p, a, b, c0 in zip(vs, P, r, r1, c): v.co.x, v.co.y = c0 + (p[:2] - c0) * (b / max(a, 1e-5))
LONG = {}
for X in MEN:
    print("HEM", X, flush=True)
    if X in TALL:
        bm = L_[X].copy(); let_down(bm, legs[X], X); LONG[X] = bm; cuff(X, L_[X])
    else: bm = L_[X]
    dl = bm.verts.layers.deform.active; ob = legs[X]
    carry_down(bm, X); widen(bm); finish_hem(bm, ob, X)
    for v in bm.verts:      # (the last of the leg goes with the shin, all of it: a hem that followed the foot opened up at the heel)
        if v.co.z < 0.30:
            s = "l" if np.sign(v.co.x) == SIDES["l"] else "r"; w = float(np.clip((0.30 - v.co.z) / 0.08, 0, 1)); old = {ob.vertex_groups[g].name: x * (1 - w) for g, x in v[dl].items()}
            old["calf_" + s] = old.get("calf_" + s, 0) + w; setw(ob, bm, v, old)

# ---- 4. measured: every trouser leg over every shoe, the foot level and tipped both ways
def tree(bm):
    t = bm.copy(); bmesh.ops.triangulate(t, faces=t.faces[:]); b = BVHTree.FromBMesh(t); t.free(); return b
worst = {}
for X in MEN:
    t = tree(LONG.get(X, L_[X])); row = []
    for Y in MEN:
        w_, n_ = 0.0, 0
        for s in "lr":
            P, W = SH[Y, s]
            for deg in (-18, 0, 18, 26):
                Q = bend(P, W, s, deg); k = (Q[:, 2] > hem(Q[:, 1]) + 0.006) & (Q[:, 2] < 0.29); c = axis(s, Q[:, 2])
                for q, c0 in zip(Q[k][::3], c[k][::3]):
                    d = Vector((q[0] - c0[0], q[1] - c0[1], 0)); l = d.length
                    if l < 0.02: continue
                    h = t.ray_cast(Vector(tuple(q)), d / l, 0.08)
                    if h[0] is None:      # (nothing over it that way: is the cloth further in?)
                        b = t.ray_cast(Vector((c0[0], c0[1], q[2])), d / l, 0.12)
                        if b[0] is not None and l < 0.095: w_ = max(w_, l - b[3]); n_ += (l - b[3]) > 0.001
        row.append("%s %.1f/%d" % (Y, w_ * 100, n_))
    print("THROUGH", X, "|", "  ".join(row), flush=True)

# ---- 5. out
def put(src_ob, bm, name):
    ob = src_ob.copy(); ob.data = src_ob.data.copy(); ob.name = name; sc.collection.objects.link(ob); t = bm.copy(); t.transform(src_ob.matrix_world.inverted()); bmesh.ops.triangulate(t, faces=[f for f in t.faces if len(f.verts) > 3])
    t.normal_update(); t.to_mesh(ob.data); t.free(); ob.data.shade_smooth(); return ob
made = []
for X in MEN:
    n = "SK_ZS_Op" + X + "_"
    legs[X].name += "_src"; feet[X].name += "_src"
    made += [(X, put(legs[X], L_[X], n + "Legs")), (X, put(feet[X], F_[X], n + "Feet"))]
    if X in LONG: made += [(X, put(legs[X], LONG[X], n + "LegsLong")), (X, put(feet[X], IN[X], n + "FeetIn"))]
if A["dry"] != "1":
    for X, ob in made:
        if A["only"] and X not in A["only"]: continue
        keep = ob.data.materials[0] if ob.data.materials else None; ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M_" + ob.name))
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arms[X].select_set(True); bpy.context.view_layer.objects.active = arms[X]
        bpy.ops.export_scene.fbx(filepath=CH + "SK_ZS_Op%s/%s.fbx" % (X, ob.name), use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                                 use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("OUT", ob.name, len(ob.data.polygons), flush=True)
if A["shot"]:
    for o in list(sc.objects): o.hide_render = True
    col = 0; done = {ob.name: ob for _, ob in made}
    combos = [(X, Y) for X in MEN for Y in ("A", "B", "C", "H")] if len(MEN) == 8 else [(X, Y) for X in (A["only"] or MEN) for Y in "ABCHJKOP" if Y in MEN]
    for i, (X, Y) in enumerate(combos):
        tall = Y in TALL; ln = "SK_ZS_Op%s_%s" % (X, "LegsLong" if X in LONG and not tall else "Legs"); fn = "SK_ZS_Op%s_%s" % (Y, "FeetIn" if tall and X not in LONG else "Feet")
        for nm, src in ((ln, X), (fn, Y)):
            o = done[nm].copy(); o.data = done[nm].data.copy(); sc.collection.objects.link(o); M = o.matrix_world.copy(); o.modifiers.clear(); o.parent = None; o.matrix_world = M; o.location.x += (i % 8) * 0.62; o.location.z -= (i // 8) * 0.66; o.hide_render = False
            m = bpy.data.materials.new(nm); m.use_nodes = True; t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(CH + "SK_ZS_Op%s/SK_ZS_Op%s_BaseColor.png" % (src, src), check_existing=True); m.node_tree.nodes.active = t; o.data.materials.clear(); o.data.materials.append(m)
            bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[v for v in bm.verts if (M @ v.co).z > 0.60], context="VERTS"); bm.to_mesh(o.data); bm.free()
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; rows = (len(combos) + 7) // 8; c.ortho_scale = 5.0 if rows * 0.66 < 5.0 else rows * 0.66 + 0.1; co = bpy.data.objects.new("c", c); sc.collection.objects.link(co); sc.camera = co
    sc.render.engine = "BLENDER_WORKBENCH"; sh = sc.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"; sh.show_backface_culling = False; sc.view_settings.view_transform = "Standard"
    sc.render.resolution_x = 2000; sc.render.resolution_y = int(2000 * rows * 0.66 / 5.0) + 20; mid = 0.6 - rows * 0.33
    for nm, x, y, rz in (("front", 2.17, -6, 0), ("side", 2.17 - 3.2, -5.4, -0.55), ("back", 2.17, 6, math.pi)):
        co.location = (x, y, mid); co.rotation_euler = (math.pi / 2, 0, rz); sc.render.filepath = A["shot"].replace(".png", "_%s.png" % nm); bpy.ops.render.render(write_still=True)
print("DONE")
