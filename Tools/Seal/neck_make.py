# A neck for every head. cut_body.py ends each head in a hidden sleeve that runs straight down from the ragged line where the scan
# stopped, and an open collar shows it: a plain pipe with teeth. Here the sleeve goes and a real neck takes its place: round,
# just inside the scan all the way up, drawn in under the jaw, in that man's own skin. Runs after neck_fix.py (which marks the
# sleeves by giving their faces one spot of the picture); a head that is done has no sleeve left and is passed over.
#   blender -b --factory-startup --python Tools/Seal/neck_make.py [-- --men BK]      then import_kit.sh with those names
import bpy, sys, os, glob, json, math
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
SCRAP = {"O": (0.034, 0.012)}      # (collar still on the scan: how high behind him and in front, above the head joint)
TONE = {"K": 0.84, "H": 0.80}      # (of his face's tone, where the picker took too light or too dark a neck)
NA, STEP = 72, 0.004      # columns round the neck, height of a row (metres)


def ring(a, s):      # soft round the ring, whatever is missing left out
    k = np.exp(-0.5 * (np.arange(-3 * int(s + 1), 3 * int(s + 1) + 1) / s) ** 2); h = len(k) // 2; w = np.isfinite(a).astype(float); b = np.where(w > 0, a, 0)
    top = sum(k[i] * np.roll(b, i - h, 0) for i in range(len(k))); bot = sum(k[i] * np.roll(w, i - h, 0) for i in range(len(k))); return np.where(bot > 1e-6, top / np.maximum(bot, 1e-6), np.nan)


for X in A.get("men", "ABCDEFGHIJKLMNOP"):
    n = "SK_ZS_Op" + X; neck = None; px = None
    for f in [CH + n + "/" + n + "_Head.fbx"] + [g for g in sorted(glob.glob(CH + n + "/" + n + "_Head*.fbx")) if not g.endswith("_Head.fbx")]:
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); me = ob.data; bpy.context.view_layer.update()
        T = np.array([list(p.vertices) for p in me.polygons]); uv = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2)
        M = np.array(ob.matrix_world); P = np.array([list(v.co) for v in me.vertices]) @ M[:3, :3].T + M[:3, 3]; c = P[T].mean(1); H = np.array(arm.matrix_world @ arm.data.bones["head"].head_local); N1 = np.array(arm.matrix_world @ arm.data.bones["neck_01"].head_local)
        area = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])); sl = (area < 1e-10) & (c[:, 2] < H[2] + 0.06)
        if sl.sum() < 20: print("NECK", os.path.basename(f), "is done"); continue
        names = [g.name for g in ob.vertex_groups]; W = np.zeros((len(P), len(names)))
        for v in me.vertices:
            for g in v.groups: W[v.index, g.group] = g.weight
        # cloth of the old collar that stayed on the scan: blue, grey or green spots low on the head
        if px is None: im = bpy.data.images.load(CH + n + "/" + n + "_BaseColor.png"); im.scale(2048, 2048); px = np.empty(2048 * 2048 * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(2048, 2048, 4)[:, :, :3]
        m = uv.mean(1) % 1; xy = np.clip((m * 2047).astype(int), 30, 2017); C = px[xy[:, 1], xy[:, 0]]; mx, mn = C.max(1), C.min(1); sat = (mx - mn) / np.maximum(mx, 1e-4); lum = C @ np.array([.3, .59, .11]); hue = np.degrees(np.arctan2(1.7320508 * (C[:, 1] - C[:, 2]), 2 * C[:, 0] - C[:, 1] - C[:, 2])) % 360
        rag = ~sl & (c[:, 2] < H[2] + 0.055) & (hue > 60) & (hue < 320) & (lum > 0.13) & (c[:, 1] > H[1] - 0.045) & (X != "I")      # (his is a grey beard)
        if X in SCRAP: back_, front_ = SCRAP[X]; rag |= (c[:, 2] < H[2] + back_) & (c[:, 1] > H[1] - 0.05); rag |= (c[:, 2] < H[2] + front_) & (c[:, 1] <= H[1] - 0.05) & (lum < 0.22) & (np.hypot(c[:, 0] - H[0], c[:, 1] - H[1]) < 0.098)
        sl = sl | rag; rest = np.hypot(c[:, 0] - H[0], c[:, 1] - H[1]) < 0.098      # (beyond that it is his beard or chin, which stays)
        if neck is not None:      # (and the flared edge, where the first head was trimmed)
            col = np.round(np.arctan2(c[:, 0] - H[0], c[:, 1] - cy(c[:, 2])) / (2 * math.pi) * NA).astype(int) % NA; sl = sl | ((c[:, 2] < rimz[col]) & rest)
        if neck is None:      # (made once, on the whole head, and worn by all its variants)
            keep = np.where(~sl)[0]; bvh = BVHTree.FromPolygons([Vector(p) for p in P], [tuple(int(i) for i in T[k]) for k in keep])
            used = np.zeros(len(P), bool); used[T[keep].ravel()] = True; sv = P[np.unique(T[sl])]; zlow = np.percentile(sv[:, 2], 6)
            cy = lambda z: np.interp(z, [N1[2], H[2], H[2] + 0.06], [N1[1] - 0.008, H[1] - 0.008, H[1] - 0.008])      # (the line up the middle of the neck)
            Z = np.arange(zlow, H[2] + 0.075, STEP); th = np.arange(NA) / NA * 2 * math.pi; D = np.stack([np.sin(th), np.cos(th)], 1)      # (0 is behind him, half round is his throat)
            R = np.full((NA, len(Z)), np.nan)
            for a in range(NA):
                d = Vector((D[a, 0], D[a, 1], 0))
                for j, z in enumerate(Z):
                    hit = bvh.ray_cast(Vector((H[0], cy(z), z)), d, 0.16)
                    if hit[0] is not None: R[a, j] = hit[3]
            # where the scan ends, column by column: the lowest row from which it runs on up without a gap of over two rows
            rim = np.full(NA, len(Z) - 1)
            for a in range(NA):
                ok = np.isfinite(R[a]); j = len(Z) - 1; miss = 0
                while j >= 0 and miss <= 2:
                    if ok[j]: rim[a] = j; miss = 0
                    else: miss += 1
                    j -= 1
            r0 = Z[rim]; rim = np.minimum(rim + 3, len(Z) - 1); flat = ring(rim.astype(float), 1.5); rim = np.clip(np.ceil(np.maximum(flat, rim - 1)), 0, len(Z) - 1).astype(int)      # (the last centimetre flares out into the old collar)
            back = np.array([R[a, rim[a]] for a in range(NA) if D[a, 1] > 0.2 and np.isfinite(R[a, rim[a]])]); wide = float(np.clip(np.median(back) if len(back) else 0.062, 0.060, 0.072))
            shape = wide * np.where(D[:, 1] < 0, 0.96, 1.0) * (1 - 0.05 * np.abs(D[:, 0]) ** 2)      # (a neck: a little flat at the sides)
            at = np.array([R[a, rim[a]] for a in range(NA)]); at = np.where(np.isfinite(at), at, shape); rimz = Z[rim]
            Q = np.empty_like(R)
            for a in range(NA):
                t = np.clip((rimz[a] - Z) / 0.035, 0, 1); t = t * t * (3 - 2 * t); Q[a] = (1 - t) * at[a] + t * shape[a]; up = np.arange(len(Z)) >= rim[a]; Q[a, up] = np.where(np.isfinite(R[a, up]), R[a, up], at[a])
            Q = ring(Q, 2.0); lim = np.where(np.isfinite(R), R, 9); lim = np.minimum(lim, np.minimum(np.roll(lim, 1, 0), np.roll(lim, -1, 0))); lim[:, 1:] = np.minimum(lim[:, 1:], lim[:, :-1]); Q = np.minimum(Q - 0.0008, lim - 0.0016); Q = np.maximum(Q, 0.03)
            Q *= 1 + 0.05 * np.clip((N1[2] + 0.02 - Z) / 0.05, 0, 1)[None, :]
            V = np.stack([H[0] + Q * D[:, :1], np.array([cy(z) for z in Z])[None, :] + Q * D[:, 1:], np.repeat(Z[None, :], NA, 0)], -1)
            F = []; J = []
            for a in range(NA):
                b = (a + 1) % NA; top = min(max(rim[a], rim[b]) + 5, len(Z) - 1)
                for j in range(top): F += [((a, j), (b, j), (b, j + 1)), ((a, j), (b, j + 1), (a, j + 1))]; J += [a, a]
            # his skin: the evenest piece of the picture near the colour of what is just above the line
            face = np.array(json.load(open(CH + n + "/kit.json"))["face"]); skin = ~sl & (hue > 4) & (hue < 38) & (sat > .2) & (sat < .85) & (lum > 0.72 * (face @ np.array([.3, .59, .11])))
            ang = np.arctan2(c[:, 0] - H[0], c[:, 1] - H[1]); col = np.round(ang / (2 * math.pi) * NA).astype(int) % NA; low = skin & (c[:, 2] < rimz[col] + 0.02) & (c[:, 2] > rimz[col] - 0.01) & (np.hypot(c[:, 0] - H[0], c[:, 1] - H[1]) < 0.10)
            want = np.median(C[low & (lum >= np.median(lum[low]))], 0) if low.sum() > 60 else face * 0.93
            if want @ np.array([.3, .59, .11]) < 0.70 * (face @ np.array([.3, .59, .11])): want = face * 0.93      # (stubble, or the shadow of a collar)
            if X in TONE: want = face * TONE[X]
            i = np.where(skin & (c[:, 2] < H[2] + 0.26))[0]; best = None; B = 10
            for k in i[np.argsort(np.abs(C[i] - want).sum(1))[:3000:3]]:
                x, y = xy[k]; w = px[y - B:y + B + 1, x - B:x + B + 1].reshape(-1, 3); e = float(w.std(0).mean() * (1.2 if X in TONE else 2.5) + np.abs(w.mean(0) - want).mean() + 0.3 * (w.max(0) - w.min(0)).mean())
                if best is None or e < best[0]: best = (e, x, y, w.mean(0))
            tri = lambda t: 2 * np.abs(t - np.floor(t + 0.5))      # (there and back again, so no edge shows)
            U = np.empty((NA + 1, len(Z), 2)); span = (B - 1) * 2 / 2048
            for a in range(NA + 1): U[a, :, 0] = (best[1] - B + 1) / 2048 + span * tri(a / NA * 6); U[a, :, 1] = (best[2] - B + 1) / 2048 + span * tri((Z - Z[0]) / 0.07)
            kd = KDTree(len(P)); [kd.insert(Vector(p), q) for q, p in enumerate(P)]; kd.balance(); NW = {}
            for a in range(NA):
                for j in range(len(Z)):
                    w = np.zeros(len(names)); [w.__iadd__(W[q] / (0.004 + d)) for _, q, d in kd.find_n(Vector(V[a, j]), 14)]; NW[(a, j)] = {names[g]: w[g] for g in range(len(names)) if w[g] > 0}
            neck = (V, F, J, U, NW); print("NECK", n, "faces", len(F), "wide %.1f cm" % (wide * 200), "skin", np.round(want, 2), "got", np.round(best[3], 2), "even %.3f" % best[0], flush=True)
            col = np.round(np.arctan2(c[:, 0] - H[0], c[:, 1] - cy(c[:, 2])) / (2 * math.pi) * NA).astype(int) % NA; sl = sl | ((c[:, 2] < rimz[col]) & rest)
        V, F, J, U, NW = neck; keep = np.where(~sl)[0]
        # the scan's last centimetre and a half is laid down on the neck, so there is no lip
        for q in np.unique(T[keep]):
            p = P[q]
            if p[2] > H[2] + 0.075 or p[2] < Z[0]: continue
            d = np.array([p[0] - H[0], p[1] - cy(p[2])]); r = np.hypot(*d); a = math.atan2(d[0], d[1]) / (2 * math.pi) * NA; a0 = int(math.floor(a)) % NA; h = p[2] - rimz[a0]
            if r < 0.02 or r > 0.098 or h > 0.016: continue
            z = (p[2] - Z[0]) / STEP; j = min(int(z), len(Z) - 2); fa = a - math.floor(a); fz = z - j; want_r = (1 - fa) * ((1 - fz) * Q[a0, j] + fz * Q[a0, j + 1]) + fa * ((1 - fz) * Q[(a0 + 1) % NA, j] + fz * Q[(a0 + 1) % NA, j + 1]) + 0.0004
            k = float(np.clip(1 - h / 0.016, 0, 1)); k = k * k * (3 - 2 * k)
            if abs(r - want_r) < 0.03: P[q, :2] = np.array([H[0], cy(p[2])]) + d / r * (r + (want_r - r) * k)
        # (scraps of the old collar that hang loose below the line, held by nothing, go too)
        par = np.arange(len(P))
        def find(q):
            while par[q] != q: par[q] = par[par[q]]; q = par[q]
            return q
        pos = {}; [par.__setitem__(find(q), find(pos.setdefault(tuple(np.round(P[q], 5)), q))) for q in range(len(P))]
        for k in keep: a, b, d = T[k]; par[find(a)] = find(b); par[find(b)] = find(d)
        root = np.array([find(T[k][0]) for k in keep]); r, cnt = np.unique(root, return_counts=True); top = {q: P[T[keep[root == q]].ravel()][:, 2].max() for q in r}; bad = [q for q, s in zip(r, cnt) if s < 400 and top[q] < H[2] + 0.05]; keep = keep[~np.isin(root, bad)]
        idx = {}; Vn = [tuple(p) for p in P]; Mi = np.linalg.inv(M); tris = [tuple(int(q) for q in T[k]) for k in keep]; uvs = [uv[k] for k in keep]
        for (t, a0) in zip(F, J):
            for q in t:
                if q not in idx: idx[q] = len(Vn); Vn.append(tuple(V[q]))
            tris.append(tuple(idx[q] for q in t)); uvs.append(np.array([U[NA if (q[0] == 0 and a0 == NA - 1) else q[0], q[1]] for q in t]))
        A_ = np.array(Vn) @ Mi[:3, :3].T + Mi[:3, 3]; e1 = V[F[0][1]] - V[F[0][0]]; e2 = V[F[0][2]] - V[F[0][0]]; out = V[F[0][0]] - np.array([H[0], H[1], V[F[0][0]][2]])
        if np.cross(e1, e2) @ out < 0: k0 = len(keep); tris[k0:] = [t[::-1] for t in tris[k0:]]; uvs[k0:] = [u[::-1] for u in uvs[k0:]]
        nm = bpy.data.meshes.new(os.path.basename(f)[:-4]); nm.from_pydata([tuple(p) for p in A_], [], tris); L = nm.uv_layers.new(name="UVMap"); L.data.foreach_set("uv", np.array(uvs).ravel()); nm.polygons.foreach_set("use_smooth", [True] * len(tris))
        nm.materials.append(bpy.data.materials.new("M_" + os.path.basename(f)[:-4])); ob.data = nm; ob.vertex_groups.clear(); [ob.vertex_groups.new(name=q) for q in names]
        for g in range(len(names)):
            for q in np.where(W[:, g] > 0)[0]: ob.vertex_groups[g].add([int(q)], float(W[q, g]), "REPLACE")
        for q, i in idx.items():
            s = sum(NW[q].values()) or 1
            for g, w in NW[q].items(): ob.vertex_groups[g].add([i], float(w / s), "REPLACE")
        import bmesh; bm = bmesh.new(); bm.from_mesh(nm); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS"); bm.to_mesh(nm); bm.free(); ob.name = os.path.basename(f)[:-4]
        for o in bpy.data.objects: o.select_set(o in (arm, ob))
        bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("DONE")
