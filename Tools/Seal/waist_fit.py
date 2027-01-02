# Every shirt and jacket over every pair of trousers. The bodies were cut at the belt one man at a time, so one man's seat came
# through another's hem and some waistbands were torn cloth. Here all sixteen get one waist: trousers are trimmed above it and
# drawn in to a common shape under it, every top hangs over them (short hems let down), and both bend alike.
# --new QRST: men who came later are brought to the waist the first sixteen already share; nobody else is written.
#   blender -b --factory-startup --python Tools/Seal/waist_fit.py [-- --new QRST] [--dry 1]      (after fit_legs.py; then make_belt.py, import_kit.sh)
import bpy, bmesh, sys, os, json, shutil
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; SRC = ROOT + "/Saved/Blender/Seal/waist_src/"; os.makedirs(SRC, exist_ok=True)
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
NEW = A.get("new", ""); MEN = "ABCDEFGHIJKLMNOP" + NEW; NT = 96; CY = 0.008; DZ = 0.01; Z0, Z1 = 0.72, 1.22; NZ = int(round((Z1 - Z0) / DZ)) + 1; ZS = Z0 + np.arange(NZ) * DZ
CUT = 1.015; HEM = 0.950      # (where trousers end, out of sight; where the shortest hem comes down to)
bpy.ops.wm.read_factory_settings(use_empty=True); sc = bpy.context.scene
mark = SRC + "made.json"; MADE = json.load(open(mark)) if os.path.exists(mark) else {}


def source(n):      # (as fit_legs.py and cut_body.py left it, however often this is run)
    f = CH + n.rsplit("_", 1)[0] + "/" + n + ".fbx"
    if not os.path.exists(f): return None
    if not os.path.exists(SRC + n + ".fbx") or abs(MADE.get(n, 0) - os.path.getmtime(f)) > 0.5: shutil.copy2(f, SRC + n + ".fbx")
    return SRC + n + ".fbx"


class Piece:
    def __init__(s, n, f):
        old = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f); new = [o for o in bpy.data.objects if o not in old]; s.n = n
        s.arm = next(o for o in new if o.type == "ARMATURE"); s.ob = next(o for o in new if o.type == "MESH"); s.ob.name = n; bpy.context.view_layer.update(); s.read()
    def read(s):
        me = s.ob.data; s.M = np.array(s.ob.matrix_world); c = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", c); s.P = c.reshape(-1, 3) @ s.M[:3, :3].T + s.M[:3, 3]
        s.names = [g.name for g in s.ob.vertex_groups]; s.W = [{s.names[g.group]: g.weight for g in v.groups if g.weight > 1e-4} for v in me.vertices]
        s.body = np.array([sum(w for b, w in d.items() if b.split("_")[0] in ("upperarm", "lowerarm", "hand", "clavicle", "thumb", "index", "middle", "ring", "pinky")) < 0.35 for d in s.W])
    def write(s):
        q = (s.P - s.M[:3, 3]) @ np.linalg.inv(s.M[:3, :3]).T; s.ob.data.vertices.foreach_set("co", q.ravel()); s.ob.data.update()


def polar(P): d = P[:, :2] - (0, CY); return np.arctan2(d[:, 0], -d[:, 1]) % (2 * np.pi), np.hypot(d[:, 0], d[:, 1])


def outside(p):      # how far out its cloth reaches: by height and angle (0 where there is none)
    P = p.P; me = p.ob.data; me.calc_loop_triangles(); T = np.empty(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get("vertices", T); T = T.reshape(-1, 3); T = T[p.body[T].all(1)]
    B = np.stack(np.meshgrid(np.linspace(0, 1, 7), np.linspace(0, 1, 7)), -1).reshape(-1, 2); B = B[B.sum(1) <= 1.001]; a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]
    Q = np.concatenate([a + (b - a) * u + (c - a) * v for u, v in B]); Q = Q[(Q[:, 2] > Z0 - DZ / 2) & (Q[:, 2] < Z1 + DZ / 2)]; t, r = polar(Q)
    R = np.zeros((NZ, NT)); np.maximum.at(R, (np.clip(np.round((Q[:, 2] - Z0) / DZ).astype(int), 0, NZ - 1), np.round(t / (2 * np.pi) * NT).astype(int) % NT), r); return R


def smooth(F, st=1.5, sz=1.5):
    for ax, s in ((1, st), (0, sz)):
        k = np.exp(-(np.arange(-6, 7) / s) ** 2 / 2); k /= k.sum(); n = F.shape[ax]
        idx = (np.arange(n)[:, None] + np.arange(-6, 7)); idx = idx % n if ax else np.clip(idx, 0, n - 1); F = np.moveaxis((np.moveaxis(F, ax, 0)[idx] * k.reshape((1, -1) + (1,) * (F.ndim - 1))).sum(1), 0, ax)
    return F


def grow(F): return np.max([np.roll(np.pad(F, ((1, 1), (0, 0)), "edge")[1 + i:F.shape[0] + 1 + i], j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1)], 0)


def at(F, P):      # the field's worth at each spot
    t, _ = polar(P); x = t / (2 * np.pi) * NT; i = np.floor(x).astype(int); u = x - i; y = np.clip((P[:, 2] - Z0) / DZ, 0, NZ - 1.001); j = y.astype(int); v = y - j
    if F.ndim == 3: u, v = u[:, None], v[:, None]
    return F[j, i % NT] * (1 - u) * (1 - v) + F[j, (i + 1) % NT] * u * (1 - v) + F[j + 1, i % NT] * (1 - u) * v + F[j + 1, (i + 1) % NT] * u * v


def push(P, D):      # out (or in) by D, along the way out
    d = P[:, :2] - (0, CY); l = np.maximum(np.hypot(d[:, 0], d[:, 1]), 1e-4); P[:, :2] += d / l[:, None] * D[:, None]


def off_the_arms(p):
    """Pockets and flaps that hang beside the arms were tied to them: only what lies round the arm's own bones moves with it."""
    J = {b.name: np.array(p.arm.matrix_world @ b.head_local) for b in p.arm.data.bones}; g = {x.name: x for x in p.ob.vertex_groups}; n = 0
    for s in "lr":
        chain = [J[b + s] for b in ("upperarm_", "lowerarm_", "hand_")]; d = np.full(len(p.P), 9.0)
        for a, b in zip(chain[:-1], chain[1:]): u = b - a; t = np.clip(((p.P - a) @ u) / (u @ u), 0, 1); d = np.minimum(d, np.linalg.norm(p.P - a - t[:, None] * u, axis=1))
        side = np.sign(chain[0][0]); inner = np.abs(p.P[:, 0]) < np.abs(np.interp(p.P[:, 2], [chain[2][2], chain[1][2], chain[0][2]], [chain[2][0], chain[1][0], chain[0][0]])); k = np.where((p.P[:, 0] * side > 0) & inner & (d > 0.088) & (p.P[:, 2] < chain[0][2] - 0.13))[0]
        for i in k:
            w = p.W[i]; arm = {b: x for b, x in w.items() if b.split("_")[0] in ("upperarm", "lowerarm", "hand")}; f = float(step((d[i] - 0.088) / 0.022))
            if not arm or f <= 0: continue
            moved = 0
            for b, x in arm.items(): w[b] = x * (1 - f); moved += x * f; g[b].add([int(i)], w[b], "REPLACE")
            b = "spine_03" if p.P[i, 2] > (J["spine_03"][2] + J["spine_02"][2]) / 2 else "spine_02"
            if b not in g: g[b] = p.ob.vertex_groups.new(name=b)
            w[b] = w.get(b, 0) + moved; g[b].add([int(i)], w[b], "REPLACE"); n += moved > 0.05
        # (what still hangs from the sleeve lies close round it: no flag under his arm when he lifts it)
        A_ = np.zeros(len(p.P)); best = np.full(len(p.P), 9.0); foot = np.zeros((len(p.P), 3))
        for i, w in enumerate(p.W): A_[i] = sum(x for b, x in w.items() if b.split("_")[0] in ("upperarm", "lowerarm", "hand"))
        for a, b in zip(chain[:-1], chain[1:]):
            u = b - a; t = np.clip(((p.P - a) @ u) / (u @ u), 0, 1); q = a + t[:, None] * u; e = np.linalg.norm(p.P - q, axis=1); k = e < best; best[k] = e[k]; foot[k] = q[k]
        k = (p.P[:, 0] * side > 0) & inner & (A_ > 0.45) & (best > 0.078) & (p.P[:, 2] < chain[0][2] - 0.15); near = 0.078 + (best - 0.078) * 0.15; near = near + (best - near) * (1 - step((A_ - 0.45) / 0.3))
        p.P[k] = foot[k] + (p.P[k] - foot[k]) * (near[k] / best[k])[:, None]
    p.write(); p.read(); return n


step = lambda x: np.clip(x, 0, 1) ** 2 * (3 - 2 * np.clip(x, 0, 1))
legs, tops = {}, {}
for X in MEN:
    for part, d in (("Legs", legs), ("LegsLong", legs), ("Top", tops)):
        n = "SK_ZS_Op%s_%s" % (X, part); f = source(n)
        if f: d[X + part[4:] if part != "Top" else X] = Piece(n, f)

# ---- 1. the common waist: middling of all the trousers, and how it bends
def mend_sides(p):
    """Where a sleeve lay against his side the scan had one skin for both, and cutting them apart left holes in the shirt."""
    bm = bmesh.new(); bm.from_mesh(p.ob.data); M = p.ob.matrix_world; bm.verts.ensure_lookup_table()
    arm_ = np.array([sum(x for b, x in w.items() if b.split("_")[0] in ("upperarm", "lowerarm", "hand")) for w in p.W])      # (below the armpit cloth is his side or his sleeve: what is half of each hung between them)
    k = (arm_ > 0.2) & (np.abs(p.P[:, 0]) < np.where(arm_ < 0.8, 0.235, 0.216)) & (p.P[:, 2] < 1.245); bmesh.ops.delete(bm, geom=[bm.verts[int(i)] for i in np.where(k)[0]], context="VERTS"); uv = bm.loops.layers.uv.active; dl = bm.verts.layers.deform.active; todo = {e for e in bm.edges if e.is_boundary}; n = bad = 0; arms_ = {g.index: g.name.split("_")[0] in ("upperarm", "lowerarm", "hand") for g in p.ob.vertex_groups}
    while todo:
        loop = {todo.pop()}; go = list(loop)
        while go:
            for v in go.pop().verts:
                for e in v.link_edges:
                    if e in todo: todo.discard(e); loop.add(e); go.append(e)
        q = np.array([M @ v.co for e in loop for v in e.verts]); mid = (q.min(0) + q.max(0)) / 2; size = (q.max(0) - q.min(0)).max()
        if not (0.96 < mid[2] < 1.42 and 0.05 < abs(mid[0]) < 0.27 and 0.01 < size < 0.44 and q[:, 2].min() > 0.955 and np.abs(q[:, 0]).max() < 0.36): continue
        lp = next(iter(loop)).link_loops[0]; u0 = lp[uv].uv.copy(); c0 = lp.vert.co.copy()
        # (round the hole in order; the side and the sleeve are closed each for itself, or a web would hang between them)
        left = set(loop); rings = []; new = []
        while left:      # (a knot where two corners touch: taken apart into plain rings)
            e = left.pop(); walk = [e.verts[0], e.verts[1]]
            while True:
                e = next((x for x in walk[-1].link_edges if x in left), None)
                if e is None: bad += 1; break
                left.discard(e); v = e.other_vert(walk[-1])
                if v in walk:
                    a = walk.index(v); rings.append(walk[a:]); del walk[a + 1:]
                    if len(walk) < 2: break
                else: walk.append(v)
        for ring in rings:
            if len(ring) < 3: continue
            on = np.array([sum(w for g, w in v[dl].items() if arms_[g]) for v in ring]); on = np.convolve(np.r_[on[-3:], on, on[:3]], np.ones(7) / 7, "valid") > 0.5; m = len(ring); cuts = [i for i in range(m) if on[i] != on[i - 1]]
            runs = [ring] if not cuts else [[ring[j % m] for j in range(a, b if b > a else b + m)] for a, b in zip(cuts, cuts[1:] + cuts[:1])]
            for r in runs:
                if len(r) < 3: continue
                try: fc = bm.faces.new(r)
                except ValueError: continue
                e0 = next(e for e in fc.edges if e in loop); other = [x for x in e0.link_faces if x is not fc]
                if other:      # (turned the way its neighbour is)
                    l1 = next(l for l in fc.loops if l.edge is e0); l2 = next(l for l in other[0].loops if l.edge is e0)
                    if l1.vert is l2.vert: fc.normal_flip()
                new += bmesh.ops.triangulate(bm, faces=[fc], quad_method="BEAUTY", ngon_method="BEAUTY")["faces"]
        for f in new:
            f.smooth = True; f.material_index = 0
            for l in f.loops: d = l.vert.co - c0; l[uv].uv = (u0[0] + (d.x + d.y) * 1e-4, u0[1] + d.z * 1e-4)
        n += len(new) > 0
    bm.normal_update(); bm.to_mesh(p.ob.data); bm.free(); p.read(); return "%d (%d too knotted, %d points taken out)" % (n, bad, k.sum())


def cut_webs(p):
    """What is pulled out like chewing gum when he lifts his arms is no cloth: gone."""
    import math; from mathutils import Matrix, Euler
    for n, e in {"upperarm_l": (0, -45, 55), "upperarm_r": (0, 45, -45), "lowerarm_l": (0, 0, 75), "lowerarm_r": (0, 0, -80)}.items():
        pb = p.arm.pose.bones[n]; m = p.arm.matrix_world @ pb.matrix; q = Euler([math.radians(x) for x in e]).to_matrix().to_4x4(); t = Matrix.Translation(m.translation); pb.matrix = p.arm.matrix_world.inverted() @ t @ q @ t.inverted() @ m; bpy.context.view_layer.update()
    ev = p.ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); c = np.empty(len(ev.vertices) * 3); ev.vertices.foreach_get("co", c); Q = c.reshape(-1, 3) @ p.M[:3, :3].T
    for pb in p.arm.pose.bones: pb.matrix_basis = Matrix()
    bpy.context.view_layer.update(); E = np.array([e.vertices[:] for e in p.ob.data.edges]); l0 = np.linalg.norm(p.P[E[:, 0]] - p.P[E[:, 1]], axis=1); l1 = np.linalg.norm(Q[E[:, 0]] - Q[E[:, 1]], axis=1); k = np.where((l1 > 0.035) & (l1 > l0 * 3) & (p.P[E].mean(1)[:, 2] < 1.32))[0]
    bm = bmesh.new(); bm.from_mesh(p.ob.data); bm.edges.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[bm.edges[int(i)] for i in k], context="EDGES"); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    todo = set(bm.verts); n = 0      # (and the crumbs that leaves)
    while todo:
        a = [todo.pop()]; part = list(a)
        while a:
            for e in a.pop().link_edges:
                for v in e.verts:
                    if v in todo: todo.discard(v); a.append(v); part.append(v)
        if len(part) < 60 and len(k): bmesh.ops.delete(bm, geom=part, context="VERTS"); n += 1
    bm.to_mesh(p.ob.data); bm.free(); p.read(); return "%d edges" % len(k)


for k, p in tops.items(): mend_sides(p); print("TOP", k, cut_webs(p), "of web cut", flush=True)
for k, p in tops.items(): print("TOP", k, mend_sides(p), "holes at the sides mended", flush=True)
for k, p in tops.items(): print("TOP", k, off_the_arms(p), "spots taken off the arms", flush=True)
RL = {k: outside(p) for k, p in legs.items()}; S_ = np.stack([np.where(r > 0, r, np.nan) for k, r in RL.items() if k[0] not in NEW]); STD = np.nanmedian(S_, 0)
for j in range(NZ):      # (above the lowest waistband: as wide as the last height most of them reach)
    if j and np.isfinite(S_[:, j]).mean() < 0.7: STD[j] = STD[j - 1]
    k = np.isfinite(STD[j]); STD[j] = np.interp(np.arange(NT), np.where(k)[0], STD[j][k], period=NT)
STD = smooth(STD)
bones = sorted({b for p in list(legs.values()) + list(tops.values()) for d in p.W for b in d}); bi = {b: i for i, b in enumerate(bones)}
Wf = np.zeros((NZ, NT, len(bones))); Wn = np.full((NZ, NT), 1e-6)
for group, lo, hi in ((legs, 0, 1.03), (tops, 0.97, 9)):
    for p in [q for k_, q in group.items() if k_[0] not in NEW]:
        k = np.where(p.body & (p.P[:, 2] > max(lo, Z0 - .005)) & (p.P[:, 2] < min(hi, Z1 + .005)))[0]; t, _ = polar(p.P[k]); j = np.clip(np.round((p.P[k, 2] - Z0) / DZ).astype(int), 0, NZ - 1); i = np.round(t / (2 * np.pi) * NT).astype(int) % NT
        for a, jj, ii in zip(k, j, i):
            for b, w in p.W[a].items(): Wf[jj, ii, bi[b]] += w
            Wn[jj, ii] += 1
Wf = smooth(Wf, 2, 2) / smooth(Wn, 2, 2)[..., None]; Wf /= np.maximum(Wf.sum(-1, keepdims=True), 1e-6)


def bend_alike(p, share):
    k = np.where(p.body & (share > 0.01))[0]; F = at(Wf, p.P[k]); g = {x.name: x for x in p.ob.vertex_groups}
    for a, f in zip(k, F):
        s = share[a]; d = {b: w * (1 - s) for b, w in p.W[a].items()}
        for i in np.where(f > 0.004)[0]: d[bones[i]] = d.get(bones[i], 0) + float(f[i]) * s
        d = dict(sorted(d.items(), key=lambda x: -x[1])[:8]); tot = sum(d.values())
        for b in p.W[a]:
            if b not in d: g[b].remove([int(a)])
        for b, w in d.items():
            if b not in g: g[b] = p.ob.vertex_groups.new(name=b)
            g[b].add([int(a)], w / tot, "REPLACE")
        p.W[a] = d


# ---- 2. trousers: trimmed, and drawn in where a hem hangs over them
for k, p in legs.items():
    bm = bmesh.new(); bm.from_mesh(p.ob.data); inv = p.ob.matrix_world.inverted(); from_ = inv @ __import__("mathutils").Vector((0, 0, CUT)); no = (inv.to_3x3().inverted().transposed() @ __import__("mathutils").Vector((0, 0, 1))).normalized()
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=from_, plane_no=no, clear_outer=True); bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3]); bm.to_mesh(p.ob.data); bm.free(); p.read()
    R = outside(p); D = np.where(R > 0, np.minimum(0, STD - R), 0) * step((ZS - 0.82) / 0.08)[:, None]; D = smooth(-grow(-D)); push(p.P, at(D, p.P) * p.body)
    bend_alike(p, step((p.P[:, 2] - 0.86) / 0.07)); p.write(); print("LEGS", k, "drawn in up to %.1f cm" % (-100 * D.min()), flush=True)
MAX = np.max([outside(p) for p in legs.values()], 0)
for j in range(NZ):
    if ZS[j] > CUT - .005: MAX[j] = MAX[j - 1]
MAX = np.maximum(MAX, smooth(grow(MAX)))

# ---- 3. tops: hems let down to where they cover, then out over all of that
for k, p in tops.items():
    P = p.P; t, _ = polar(P); b = (t / (2 * np.pi) * NT).astype(int) % NT; low = np.full(NT, np.nan); near = p.body & (P[:, 2] < 1.2)
    for i in range(NT):
        z = P[near & (b == i), 2]
        if len(z): low[i] = np.percentile(z, 2)
    ok = np.isfinite(low); low = np.interp(np.arange(NT), np.where(ok)[0], low[ok], period=NT); low = np.minimum(low, np.median(low) + 0.05); ls = smooth(np.tile(low, (13, 1)), 3)[6]
    down = np.maximum(0, ls - HEM); x = t / (2 * np.pi) * NT; i = np.floor(x).astype(int); dv = down[i % NT] * (1 - (x - i)) + down[(i + 1) % NT] * (x - i); lv = ls[i % NT]
    far = max(0.24, 1.8 * down.max()); P[:, 2] -= dv * np.clip((lv + far - P[:, 2]) / far, 0, 1) * near
    # (the hem's own edge drawn level: it was cut by colour, and came out ragged)
    e = np.zeros(len(P), int); me = p.ob.data; ek = {}
    for f in me.polygons:
        for a in f.edge_keys: ek[a] = ek.get(a, 0) + 1
    rim = {v for a, c in ek.items() if c == 1 for v in a}; goal = np.where(dv > 0.001, HEM, lv)
    for v in rim:
        if near[v] and abs(P[v, 2] - goal[v]) < 0.035: P[v, 2] = goal[v]
    for r_ in range(3):
        R = outside(p); need = np.where(R > 0, np.maximum(0, MAX + 0.004 - R), 0) * (1 - step((ZS - 1.02) / 0.09))[:, None]; D = smooth(grow(need), 1.2, 1.2); push(P, at(D, P) * near)
        if r_ == 0: first = need.max()
    bend_alike(p, (1 - step((P[:, 2] - 1.04) / 0.12)) * near); p.write(); print("TOP %s hem %.3f..%.3f let down %.1f cm, out by up to %.1f cm, left %.1f mm" % (k, ls.min(), ls.max(), 100 * down.max(), 100 * first, 1000 * need.max()), flush=True)

# ---- 4. out
if A.get("dry") != "1":
    for p in [q for d in (legs, tops) for k_, q in d.items() if not NEW or k_[0] in NEW]:
        f = CH + p.n.rsplit("_", 1)[0] + "/" + p.n + ".fbx"; p.ob.data.shade_smooth(); p.arm.name = "Armature"
        bpy.ops.object.select_all(action="DESELECT"); p.ob.select_set(True); p.arm.select_set(True); bpy.context.view_layer.objects.active = p.arm
        bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        MADE[p.n] = os.path.getmtime(f); p.arm.name = "done"
    json.dump(MADE, open(mark, "w"))
print("DONE")
