# D and I wear beards that hang below the jaw, so their scans have no jaw and no throat under them, and the heads they wear under a face covering (beard laid
# flat) showed shreds there. Here the two get a throat and the underside of a jaw shaped like P's, who is shaven, in their own skin, with their own beard on it.
#   blender -b --factory-startup --python Tools/Seal/throat_make.py -- --src folder-of-the-heads-before [--men DI]      then import_kit.sh with those names
# Round 8: C, E, F, H, K, L and O as well, whose made neck met the scan in teeth. The scan now ends in a straight cut that sinks into the throat, and the throat
# stays 5 mm inside the gas mask's straps and the half masks. --src Saved/HeadSheet/before_seam; --out folder to try it out.
import bpy, sys, os, bmesh, math
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
JAW = {"D": (1.640, 1.622), "I": (1.648, 1.622), "C": (1.634, 1.584), "E": (1.634, 1.584), "F": (1.634, 1.584), "H": (1.634, 1.584), "K": (1.634, 1.584), "L": (1.634, 1.584), "O": (1.634, 1.584)}; GEAR = ROOT + "/Saved/Blender/Seal/gear/"; HAIR = ""; CHEEK = "EHO"      # (whose skin is taken from the cheek: their neck was browner than their face)
NAPE = {"D": 1.664, "F": 1.655, "H": 1.655, "K": 1.650, "O": 1.673}      # (where the hair ends behind, if its own hem is ragged)# (the line of the jaw behind, y 0.02, and in front, y -0.11)
NA, STEP, B = 120, 0.003, 9
BAND = {"D": (0.011, 0.022), "I": (0.018, 0.026)}      # (how far inside the bandana the throat stays, and the most it is pressed in, where 5 and 12 mm were not enough)


def load(f):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update()
    return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


def soft(R, s):
    k = np.exp(-0.5 * (np.arange(-4, 5) / s) ** 2); k /= k.sum(); R = sum(k[i] * np.roll(R, i - 4, 0) for i in range(9)); P = np.pad(R, ((0, 0), (4, 4)), mode="edge"); return sum(k[i] * P[:, i:i + R.shape[1]] for i in range(9))


for X in A.get("men", "DI"):
    n = "SK_ZS_Op" + X
    for part in ("HeadGait", "HeadGaitCap", "HeadGaitLow"):
        bpy.ops.wm.read_factory_settings(use_empty=True); da, do = load(CH + "SK_ZS_OpP/SK_ZS_OpP_%s.fbx" % part); M = do.matrix_world; DT = BVHTree.FromPolygons([M @ v.co for v in do.data.vertices], [tuple(p.vertices) for p in do.data.polygons]); DH = da.matrix_world @ da.data.bones["head"].head_local
        for o in list(bpy.data.objects): bpy.data.objects.remove(o)
        GT = []
        for g in ("face_mask", "face_half", "face_mesh", "face_bandana"):
            _, go = load(GEAR + "g_" + g + ".fbx"); GT.append(BVHTree.FromPolygons([go.matrix_world @ v.co for v in go.data.vertices], [tuple(p.vertices) for p in go.data.polygons])); [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]
        for a in list(bpy.data.armatures): bpy.data.armatures.remove(a)
        f = "%s_%s.fbx" % (n, part); arm, ob = load(A.get("src", ROOT + "/Saved/HeadSheet/before_seam") + "/" + f); W = ob.matrix_world; I = W.inverted(); H, N1 = (arm.matrix_world @ arm.data.bones[b].head_local for b in ("head", "neck_01"))
        bm = bmesh.new(); bm.from_mesh(ob.data); uvl = bm.loops.layers.uv.active; dl = bm.verts.layers.deform.active; par = {}
        def find(p):
            while par.setdefault(p, p) != p: par[p] = par[par[p]]; p = par[p]
            return p
        key = lambda v: tuple(round(c, 5) for c in v.co)
        for g in bm.faces: k = [key(v) for v in g.verts]; par[find(k[0])] = find(k[1]); par[find(k[1])] = find(k[2])
        # (the scan cut along its jaw line and up and down behind it, so that what is taken away ends in a line and not in teeth)
        root_ = find(key(min(bm.verts, key=lambda v: (W @ v.co).z))); neck = [g for g in bm.faces if find(key(g.verts[0])) == root_]; ns = set(neck); scan = [g for g in bm.faces if g not in ns]
        for at, to in ((Vector((0, 0.02, JAW[X][0])), Vector((0, 0.13, JAW[X][0] - JAW[X][1])).cross(Vector((1, 0, 0)))), (Vector((0, 0.022, 0)), Vector((0, 1, 0))), (Vector((0, 0, NAPE.get(X, 1.618))), Vector((0, 0, 1)))):
            geo = scan + list({e for g in scan for e in g.edges}) + list({v for g in scan for v in g.verts}); bmesh.ops.bisect_plane(bm, geom=geo, dist=1e-6, plane_co=I @ at, plane_no=(W.to_3x3().transposed() @ to).normalized()); scan = [g for g in bm.faces if g not in ns]
        nuv = np.array([l[uvl].uv[:] for g in neck for l in g.loops]); mid = np.median(nuv, 0); skin0, skin1 = mid - 0.0036, mid + 0.0036; zlow = min((W @ v.co).z for g in neck for v in g.verts)
        old = list(bm.verts); oi = {v: i for i, v in enumerate(old)}; KD = KDTree(len(old)); [KD.insert(W @ v.co, i) for i, v in enumerate(old)]; KD.balance(); w_old = [dict(v[dl].items()) for v in old]; co_old = [W @ v.co for v in old]
        ST = BVHTree.FromPolygons(co_old, [tuple(oi[v] for v in g.verts) for g in scan]); NT = BVHTree.FromPolygons(co_old, [tuple(oi[v] for v in g.verts) for g in neck])
        line = lambda y: float(np.interp(y, [-0.11, 0.02], [JAW[X][1], JAW[X][0]])); cx = lambda z: float(np.interp(z, [N1.z, H.z, H.z + 0.06], [N1.y - 0.008, H.y - 0.008, H.y - 0.008]))
        # his beard: the evenest dark piece of it on his cheek
        im = bpy.data.images.load(CH + n + "/" + n + "_BaseColor.png"); im.scale(2048, 2048); px = np.empty(2048 * 2048 * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(2048, 2048, 4)[:, :, :3]; best = None
        for g in scan:
            c = W @ g.calc_center_median()
            if not (line(c.y) + 0.004 < c.z < line(c.y) + 0.035 and -0.085 < c.y < -0.02): continue
            u = np.mean([l[uvl].uv[:] for l in g.loops], 0); x, y = int(u[0] % 1 * 2047), int(u[1] % 1 * 2047); q = px[max(0, y - B):y + B + 1, max(0, x - B):x + B + 1].reshape(-1, 3)
            e = float((q.max(1) - 0).std() + 0.5 * q.mean())
            if len(q) == (2 * B + 1) ** 2 and (best is None or e < best[0]): best = (e, x, y, q.mean(0))
        # his skin: the evenest piece of his made neck, in the picture the game uses
        im = bpy.data.images.load(ROOT + "/Saved/Blender/Seal/kit/T_" + n + "_C.png"); im.scale(2048, 2048); im.pixels.foreach_get(pk := np.empty(2048 * 2048 * 4, np.float32)); pk = pk.reshape(2048, 2048, 4)[:, :, :3]; C = np.clip((nuv % 1 * 2047).astype(int), 12, 2035); tone = np.median(pk[C[:, 1], C[:, 0]], 0); pick = None
        for x, y in np.unique(C, axis=0)[::3]:
            q = pk[y - 7:y + 8, x - 7:x + 8].reshape(-1, 3); e = float(q.std(0).mean() * 2 + 0.5 * (q.max(0) - q.min(0)).mean() + np.abs(q.mean(0) - tone).mean())
            if pick is None or e < pick[0]: pick = (e, x, y)
        skin0 = (np.array(pick[1:]) - 6) / 2048; skin1 = (np.array(pick[1:]) + 6) / 2048
        b0 = np.array([best[1] - B + 1, best[2] - B + 1]) / 2048; b1 = b0 + (2 * B - 2) / 2048
        if X in CHEEK:
            uv = np.array([np.mean([l[uvl].uv[:] for l in g.loops], 0) for g in scan if (lambda c: line(c.y) < c.z < line(c.y) + 0.05 and -0.09 < c.y < -0.01)(W @ g.calc_center_median())]); C = np.clip((uv % 1 * 2047).astype(int), 12, 2035); jaw = np.median(pk[C[:, 1], C[:, 0]], 0); pick = None
            for x, y in C[::2]:
                q = pk[y - 7:y + 8, x - 7:x + 8].reshape(-1, 3); e = float(q.std(0).mean() * 3 + np.abs(q.mean(0) - jaw).mean())
                if pick is None or e < pick[0]: pick = (e, x, y)
            skin0 = (np.array(pick[1:]) - 6) / 2048; skin1 = (np.array(pick[1:]) + 6) / 2048
        # the nape under his hair: the evenest piece of the hair there
        ht = None
        for g in scan:
            c = W @ g.calc_center_median()
            if not (c.y > 0.06 and 1.672 < c.z < 1.72): continue
            u = np.mean([l[uvl].uv[:] for l in g.loops], 0); x, y = int(u[0] % 1 * 2047), int(u[1] % 1 * 2047); q = pk[max(0, y - B):y + B + 1, max(0, x - B):x + B + 1].reshape(-1, 3); e = float(q.std(0).mean() + 0.2 * q.mean())
            if len(q) == (2 * B + 1) ** 2 and (ht is None or e < ht[0]): ht = (e, x, y)
        h0, h1 = ((np.array(ht[1:]) + k_ * 7) / 2048 for k_ in (-1, 1)) if ht else (skin0, skin1)
        # the shape: P's, seen from outside all round, row by row, moved to this man's joints; above his own jaw it stays inside him
        Z = np.arange(zlow, H.z + 0.105, STEP); th = np.arange(NA) / NA * 2 * math.pi; D = np.stack([np.sin(th), np.cos(th)], 1); R = np.empty((NA, len(Z))); off = DH - H
        for a in range(NA):
            d = Vector((D[a, 0], D[a, 1], 0))
            for j, z in enumerate(Z):
                o = Vector((H.x, cx(z), z)); hit = DT.ray_cast(o + off + d * 0.17, -d, 0.17); R[a, j] = 0.17 - hit[3] if hit[3] is not None else np.nan
            bad = np.isnan(R[a]); R[a, bad] = np.interp(np.where(bad)[0], np.where(~bad)[0], R[a, ~bad]) if (~bad).any() else 0.06
        for _ in range(2): R = np.median(np.stack([np.pad(np.roll(R, q, 0), ((0, 0), (3, 3)), mode="edge")[:, 3 + r:3 + r + R.shape[1]] for q in range(-4, 5) for r in range(-3, 4)]), 0)      # (no scrap of his, no spike)
        for _ in range(3): R = soft(R, 2.2)
        for a in range(NA):
            d = Vector((D[a, 0], D[a, 1], 0))
            for j, z in enumerate(Z):
                o = Vector((H.x, cx(z), z)); hit = ST.ray_cast(o + d * 0.2, -d, 0.2); y = o.y + D[a, 1] * R[a, j]
                if hit[3] is not None and (z > line(y) + 0.002 or y > 0.02): R[a, j] = min(R[a, j], 0.2 - hit[3] - 0.0025)
                if y > 0.01 or z < H.z - 0.045:
                    h2 = NT.ray_cast(o + d * 0.2, -d, 0.2)      # (behind and low down his neck as it was)
                    if h2[3] is not None and 0.2 - h2[3] < R[a, j] + 0.003: R[a, j] = 0.2 - h2[3]
        R = np.maximum(soft(soft(R, 2.0), 2.0), 0.03)
        if X in "CI":      # (a dent in the scan's nape: the back of the neck between the collar and the hair drawn evenly across it)
            S_ = R
            for _ in range(14): S_ = soft(S_, 3.0)
            k_ = np.clip((D[:, 1:2] - 0.15) / 0.35, 0, 1) * np.clip((NAPE.get(X, 1.618) + 0.004 - Z[None, :]) / 0.012, 0, 1); R = R + (S_ - R) * k_
        In = np.zeros_like(R)      # (inside what he wears on his face, with room for the head to turn: how much he is pressed in, spread out softly)
        for a in range(NA):
            d = Vector((D[a, 0], D[a, 1], 0))
            for j, z in enumerate(Z):
                for k_, g in enumerate(GT):
                    if z < H.z - (0.03 if k_ < 3 else 0.10) or (k_ == 3 and D[a, 1] > (-0.12 if X == "I" else -0.25)): continue
                    hit = g.ray_cast(Vector((H.x, cx(z), z)) + d * 0.03, d, 0.15)
                    if hit[3] is not None: In[a, j] = max(In[a, j], min(R[a, j] - (0.03 + hit[3] - (BAND.get(X, (0.005, 0.012)) if k_ == 3 else (0.005, 0.012))[0]), (BAND.get(X, (0.005, 0.012)) if k_ == 3 else (0.005, 0.012))[1]))
        for _ in range(3): In = np.max(np.stack([np.pad(np.roll(In, q, 0), ((0, 0), (1, 1)), mode="edge")[:, 1 + r_:1 + r_ + In.shape[1]] for q in (-1, 0, 1) for r_ in (-1, 0, 1)]), 0)
        R = np.maximum(R - soft(soft(In, 2.0), 2.0), 0.03); R[:, -1] *= 0.9
        gone = neck + [g for g in scan if (lambda c: c.z < line(c.y) and c.y < 0.022 or c.z < 1.618 or c.z < NAPE.get(X, 0) and c.y > 0.022)(W @ g.calc_center_median())]; cut = len(gone) - len(neck); bmesh.ops.delete(bm, geom=gone, context="FACES"); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        for v in {v for g in bm.faces for v in g.verts}:
            p = W @ v.co; over_ = p.z - line(p.y) if p.y < 0.022 else p.z - NAPE.get(X, 1.618) if p.y > 0.03 else min(p.z - NAPE.get(X, 1.618), p.y - 0.022)
            if not -0.002 < over_ < 0.014: continue
            dx, dy = p.x - H.x, p.y - cx(p.z); r_ = math.hypot(dx, dy); aa = math.atan2(dx, dy) / (2 * math.pi) * NA; j = min(max((p.z - Z[0]) / STEP, 0), len(Z) - 1.001); a0, j0 = int(math.floor(aa)), int(j); fa, fj = aa - a0, j - j0
            t = sum(R[(a0 + q) % NA, j0 + k] * (fa if q else 1 - fa) * (fj if k else 1 - fj) for q in (0, 1) for k in (0, 1)) - 0.0012; w = 1 - min(max(over_ / 0.014, 0), 1); w = w * w * (3 - 2 * w)
            if abs(r_ - t) < 0.02: q_ = (r_ + (t - r_) * w) / max(r_, 1e-4); p.x, p.y = H.x + dx * q_, cx(p.z) + dy * q_; v.co = I @ p
        G = []
        for a in range(NA):
            G.append([])
            for j, z in enumerate(Z):
                p = Vector((H.x + D[a, 0] * R[a, j], cx(z) + D[a, 1] * R[a, j], z)); v = bm.verts.new(I @ p); G[-1].append(v); w = {}
                near = KD.find_n(p, 14); tot = sum(1 / (0.004 + q[2]) for q in near)
                for _, i, r in near:
                    for g_, x in w_old[i].items(): w[g_] = w.get(g_, 0) + x / (0.004 + r) / tot
                for g_, x in w.items():
                    if x > 0.004: v[dl][g_] = x
        tri = lambda t: 2 * abs(t - math.floor(t + 0.5)); k = 0
        for a in range(NA):
            b = (a + 1) % NA
            for j in range(len(Z) - 1):
                c = Vector((0, cx(Z[j]) + D[a, 1] * R[a, j], Z[j])); edge = -0.004 * math.sin(a * 1.7) - 0.003 * math.sin(a * 0.61 + 1); hair = X in HAIR and c.z > line(c.y) - 0.020 + edge and c.y < 0.0 and (R[a, j] > 0.066)
                u0, u1 = (b0, b1) if hair else (h0, h1) if c.z > NAPE.get(X, 1.618) + 0.030 and c.y > 0.045 else (skin0, skin1)
                for quad in (((a, j), (b, j + 1), (b, j)), ((a, j), (a, j + 1), (b, j + 1))):      # (looking outwards: see skin_out.py)
                    g = bm.faces.new([G[q][r] for q, r in quad]); g.smooth = True; k += 1
                    for l, (q, r) in zip(g.loops, quad): aa = NA if q == 0 and a == NA - 1 else q; l[uvl].uv = (u0[0] + (u1[0] - u0[0]) * tri(aa / NA * 10), u0[1] + (u1[1] - u0[1]) * tri(r * STEP / 0.06))
        bm.normal_update(); bm.to_mesh(ob.data); bm.free()
        for o in list(bpy.data.objects) + list(bpy.data.armatures):
            if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
        arm.name = arm.data.name = "root"; bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=(A["out"] if "out" in A else CH + n) + "/" + f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("THROAT", f, "%d faces of shreds gone, %d of throat made, beard colour %s" % (cut, k, np.round(best[3], 2)), flush=True)
