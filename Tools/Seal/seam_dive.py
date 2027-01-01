# Where a head's own skin ends in a ragged hem over the neck made for it, the hem dives under the neck's skin: what is left to see is the smooth line
# where two round surfaces meet, not the teeth of the cut.     blender -b --factory-startup --python Tools/Seal/seam_dive.py -- --men I [--only HeadGait] [--reach 0.022] [--in 0.003]
import bpy, sys, os, bmesh, shutil, math
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; OLD = ROOT + "/Saved/HeadSheet/dive_before/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2])); REACH = float(A.get("reach", 0.022)); IN = float(A.get("in", 0.003)); SIDE = float(A.get("side", 0.95))
os.makedirs(OLD, exist_ok=True)
for X in A["men"]:
    n = "SK_ZS_Op" + X
    for f in sorted(os.listdir(CH + n)):
        if not (f.startswith(n + "_Head") and f.endswith(".fbx")) or "Hood" in f or A.get("only", "") not in f: continue
        if not os.path.exists(OLD + f): shutil.copyfile(CH + n + "/" + f, OLD + f)
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=OLD + f); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); bpy.context.view_layer.update()
        H, N1 = ((arm.matrix_world @ arm.data.bones[b].head_local) for b in ("head", "neck_01")); W = ob.matrix_world.copy(); I = W.inverted(); bm = bmesh.new(); bm.from_mesh(ob.data)
        key = lambda v: tuple(round(c, 5) for c in v.co); P = {}; near = {}; faces = []
        for v in bm.verts: P.setdefault(key(v), []).append(v)
        for e in bm.edges: a, b = key(e.verts[0]), key(e.verts[1]); near.setdefault(a, set()).add(b); near.setdefault(b, set()).add(a)
        cnt = {}
        for g in bm.faces:
            k = [key(v) for v in g.verts]; faces.append(k)
            for i in range(len(k)): e = tuple(sorted((k[i], k[i - 1]))); cnt[e] = cnt.get(e, 0) + 1
        C = {k: W @ v[0].co for k, v in P.items()}; comp = {}
        for s in P:
            if s in comp: continue
            st = [s]; comp[s] = s
            while st:
                for b in near.get(st.pop(), ()):
                    if b not in comp: comp[b] = s; st.append(b)
        size = {}
        for k, c in comp.items(): size.setdefault(c, []).append(k)
        big = sorted(size, key=lambda c: -len(size[c]))[:2]
        if len(big) < 2: print("ONE PIECE", f); continue
        neck = min(big, key=lambda c: min(C[k].z for k in size[c])); head = next(c for c in big if c != neck)
        axis = lambda z: N1.y + (H.y - N1.y) * min(1, max(0, (z - N1.z) / (H.z - N1.z))) - 0.008; ix = {k: i for i, k in enumerate(C)}; L = list(C.values())
        # the neck first: it stepped in under the hem. From three centimetres below the hem it goes up in one sweep to just inside the head.
        TH = BVHTree.FromPolygons(L, [[ix[k] for k in g] for g in faces if comp[g[0]] == head]); TN = BVHTree.FromPolygons(L, [[ix[k] for k in g] for g in faces if comp[g[0]] == neck])
        def reach(t, a, z):
            d = Vector((math.sin(a), math.cos(a), 0)); q = t.ray_cast(Vector((0, axis(z), z)) + d * 0.16, -d, 0.15); return 0.16 - q[3] if q[3] is not None else None
        N = 180; plan = []
        for i in range(N):
            a = 2 * math.pi * i / N; h = None
            for j in range(60):
                z = 1.56 + 0.0025 * j; rh = reach(TH, a, z); rn = reach(TN, a, z)
                if rh and rn and abs(rh - rn) < 0.022: h = z; break
            plan.append(h)
        plan = [None if plan[i] is None or abs(math.sin(math.pi * i / N)) > SIDE else sorted(q for q in (plan[(i + k) % N] for k in range(-4, 5)) if q)[0] for i in range(N)]
        def even(q, w):      # (round the neck nothing may jump from one column to the next)
            o = []
            for i in range(N):
                g = [q[(i + k) % N] for k in range(-w, w + 1)]; g = [x for x in g if x is not None]; o.append(sum(g) / len(g) if q[i] is not None and g else None)
            return o
        plan = even(even(plan, 7), 5); R0 = [None if h is None else reach(TN, 2 * math.pi * i / N, h - 0.032) for i, h in enumerate(plan)]; R1 = [None if h is None else reach(TH, 2 * math.pi * i / N, h + 0.016) for i, h in enumerate(plan)]; R0 = even(R0, 3); R1 = even(even(R1, 6), 4)
        laid = 0; worst = 0
        for k in size[neck]:
            c = C[k]; a = math.atan2(c.x, c.y - axis(c.z)) % (2 * math.pi); i = int(round(a / (2 * math.pi) * N)) % N; h = plan[i]
            if h is None: continue
            z0, z1 = h - 0.032, h + 0.016
            if c.z < z0: continue
            o = Vector((0, axis(c.z), c.z)); d = Vector((math.sin(a), math.cos(a), 0)); r = Vector((c.x, c.y - o.y, 0)).length; r0, r1 = R0[i], R1[i]
            if r0 is None or r1 is None: continue
            if c.z <= z1: t = (c.z - z0) / (z1 - z0); want = r0 + (r1 - 0.004 - r0) * t * t * (3 - 2 * t)
            else: rh = reach(TH, a, c.z); want = min((rh or r) - 0.004, r1 - 0.004)
            side = min(1, max(0, (SIDE - abs(math.sin(a / 2))) / 0.10)); want = r + (want - r) * side; worst = max(worst, abs(want - r)); laid += 1; C[k] = o + d * want
            for v in P[k]: v.co = I @ C[k]
        print("LAID %s: %d points of the neck, by up to %.1f mm" % (f, laid, 1000 * worst), flush=True); L = list(C.values()); T = BVHTree.FromPolygons(L, [[ix[k] for k in g] for g in faces if comp[g[0]] == neck])
        rim = {k for e, c in cnt.items() if c == 1 for k in e if comp[k] == head}; axis = lambda z: N1.y + (H.y - N1.y) * min(1, max(0, (z - N1.z) / (H.z - N1.z))) - 0.008
        # how far along the skin each point is from the hem
        far = {k: 0.0 for k in rim if C[k].z < H.z + 0.03}; todo = list(far)
        while todo:
            nxt = []
            for a in todo:
                for b in near[a]:
                    d = far[a] + (C[a] - C[b]).length
                    if d < REACH and d < far.get(b, 9): far[b] = d; nxt.append(b)
            todo = nxt
        M = {}
        for k, d in far.items():
            c = C[k]; o = Vector((0, axis(c.z), c.z)); out = Vector((c.x, c.y - o.y, 0)); r = out.length
            if r < 0.02: continue
            out /= r; q = T.ray_cast(o + out * 0.16, -out, 0.15)
            if q[3] is None: continue
            rn = 0.16 - q[3]
            if abs(r - rn) > 0.022: continue
            edge = min(1, max(0, (SIDE - abs(math.sin(math.atan2(c.x, c.y - o.y) / 2))) / 0.10))
            w = 1 - d / REACH; w = w * w * (3 - 2 * w) * edge; M[k] = (r + (min(r, rn - IN) - r) * w - r, out)
        S = {k: m[0] for k, m in M.items()}
        for _ in range(3): S = {k: s if k in rim else 0.5 * s + 0.5 * sum(S.get(b, 0) for b in near[k]) / len(near[k]) for k, s in S.items()}
        for k, s in S.items():
            for v in P[k]: v.co = I @ (C[k] + M[k][1] * s)
        bm.normal_update(); bm.to_mesh(ob.data); bm.free(); arm.name = arm.data.name = "root"; ob.name = f[:-4]
        bpy.context.view_layer.objects.active = ob
        with bpy.context.temp_override(object=ob, mesh=ob.data): bpy.ops.mesh.customdata_custom_splitnormals_clear()
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=CH + n + "/" + f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("DIVED %s: hem %d points, moved %d, in by up to %.1f mm" % (f, len([k for k in far if far[k] == 0]), len(S), -1000 * min(S.values(), default=0)), flush=True)
print("SEAM DIVE done", flush=True)
