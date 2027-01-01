# The maritime carrier came from Meshy with an open back. Here it gets the panel that belongs there: a curved plate pocket behind the arch, in the
# vest's own plain cloth, clear of every top it is worn over, its edges under the arch's.      (run after over_tops.py, from the copies in gear/before_over)
#   blender -b --factory-startup --python Tools/Seal/vest_back.py      then import_kit.sh g_pc_maritime g_pc_maritime_l
import bpy, sys, os, bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"; B = 26
best = None
for n, tops in (("g_pc_maritime", "ABCEGIL"), ("g_pc_maritime_l", "DFHJKMNOP")):
    X = np.arange(-0.15, 0.1501, 0.005); Z = np.arange(1.072, 1.4751, 0.005); T = np.full((len(Z), len(X)), 0.0)
    for c in tops:
        bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=CH + "SK_ZS_Op%s/SK_ZS_Op%s_Top.fbx" % (c, c)); o = next(o for o in bpy.data.objects if o.type == "MESH"); M = o.matrix_world
        t = BVHTree.FromPolygons([M @ v.co for v in o.data.vertices], [tuple(p.vertices) for p in o.data.polygons])
        for j, z in enumerate(Z):
            for i, x in enumerate(X):
                h = t.ray_cast(Vector((x, 0.6, z)), Vector((0, -1, 0)), 0.6)
                if h[0] is not None: T[j, i] = max(T[j, i], h[0].y)
    bpy.ops.wm.read_factory_settings(use_empty=True); src = GEAR + n + "_open.fbx"
    if not os.path.exists(src): import shutil; shutil.copyfile(GEAR + n + ".fbx", src)
    bpy.ops.import_scene.fbx(filepath=src); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); W = ob.matrix_world.copy(); I = W.inverted(); V = [W @ v.co for v in ob.data.vertices]
    for _ in range(3): P = np.pad(T, 1, mode="edge"); T = np.maximum(T, sum(np.roll(np.roll(P, a, 0), b, 1) for a in (-1, 0, 1) for b in (-1, 0, 1))[1:-1, 1:-1] / 9)
    for _ in range(4): P = np.pad(T, 1, mode="edge"); T = sum(np.roll(np.roll(P, a, 0), b, 1) for a in (-1, 0, 1) for b in (-1, 0, 1))[1:-1, 1:-1] / 9
    T += 0.007
    bm = bmesh.new(); bm.from_mesh(ob.data); uvl = bm.loops.layers.uv.active; dl = bm.verts.layers.deform.active; VT = BVHTree.FromPolygons(V, [tuple(p.vertices) for p in ob.data.polygons])
    # (beyond the arch's edge the panel dives under it: never outside what is there)
    for j, z in enumerate(Z):
        for i, x in enumerate(X):
            h = VT.ray_cast(Vector((x, 0.6, z)), Vector((0, -1, 0)), 0.6)
            if h[0] is not None and h[0].y > 0.03: T[j, i] = min(T[j, i], h[0].y - 0.006)
    # the evenest piece of its own cloth
    im = bpy.data.images.load(GEAR + "g_pc_maritime_BaseColor.png"); im.scale(2048, 2048); px = np.empty(2048 * 2048 * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(2048, 2048, 4)[:, :, :3]; known = best is not None; tone = np.median(np.array([px[int(l[uvl].uv.y % 1 * 2047), int(l[uvl].uv.x % 1 * 2047)] for f in bm.faces if (W @ f.calc_center_median()).y > 0.06 for l in f.loops][::7]), 0)
    for f in list(bm.faces)[::3]:
        c = W @ f.calc_center_median()
        if known or c.y < 0.05 or abs(c.x) > 0.2: continue
        u = np.mean([l[uvl].uv[:] for l in f.loops], 0); x, y = int(u[0] % 1 * 2047), int(u[1] % 1 * 2047); q = px[max(0, y - B):y + B + 1, max(0, x - B):x + B + 1].reshape(-1, 3)
        if len(q) < (2 * B + 1) ** 2: continue
        e = float(q.std(0).mean() * 2 + 0.3 * (q.max(0) - q.min(0)).mean() + np.abs(q.mean(0) - tone).mean())
        if best is None or e < best[0]: best = (e, x, y)
    K = KDTree(len(V)); [K.insert(p, i) for i, p in enumerate(V)]; K.balance(); VW = [{g: w for g, w in v[dl].items()} for v in bm.verts]; u0 = (np.array(best[1:]) - B + 2) / 2048; u1 = (np.array(best[1:]) + B - 2) / 2048; tri = lambda t: 2 * abs(t - np.floor(t + 0.5))
    sides = []
    for off in (0.0, -0.005):
        G = []
        for j, z in enumerate(Z):
            G.append([])
            for i, x in enumerate(X):
                # (sewn lines: a hem above, two ribs of webbing below)
                rib = 0.0025 * max(0, 1 - abs(z - 1.14) / 0.012) + 0.0025 * max(0, 1 - abs(z - 1.19) / 0.012) if off == 0 else 0; p = Vector((x, T[j, i] + off + rib, z)); v = bm.verts.new(I @ p); w = {}; near = K.find_n(p, 10); tot = sum(1 / (0.006 + q[2]) for q in near)
                for _, a, r in near:
                    for g, k in VW[a].items(): w[g] = w.get(g, 0) + k / (0.006 + r) / tot
                for g, k in w.items():
                    if k > 0.004: v[dl][g] = k
                G[-1].append(v)
        sides.append(G)
    made = []
    def quad(q, uv):
        f = bm.faces.new(q); f.smooth = True; made.append(f)
        for l, (a, b) in zip(f.loops, uv): l[uvl].uv = (u0[0] + (u1[0] - u0[0]) * tri(a * 0.005 / 0.10), u0[1] + (u1[1] - u0[1]) * tri(b * 0.005 / 0.10))
    for G, flip in zip(sides, (False, True)):
        for j in range(len(Z) - 1):
            for i in range(len(X) - 1):
                r = [(j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1)]; r = r[::-1] if flip else r
                quad([G[a][b] for a, b in r], [(b, a) for a, b in r])
    bm.normal_update(); f = made[len(made) // 4]
    if (W.to_3x3() @ f.normal).y < 0: bmesh.ops.reverse_faces(bm, faces=made)
    bmesh.ops.triangulate(bm, faces=made); bm.normal_update(); bm.to_mesh(ob.data); bm.free()
    for o in list(bpy.data.objects) + list(bpy.data.armatures):
        if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
    arm.name = arm.data.name = "root"; ob.name = n
    bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=GEAR + n + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    print("BACK", n, "a panel of %d pieces" % len(made), flush=True)
