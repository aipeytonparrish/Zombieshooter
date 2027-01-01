# A shirt that ends above the trousers gets its tail back: a band from its hem down inside all sixteen waists, in the shirt's own cloth.
#   blender -b --factory-startup --python Tools/Seal/shirt_tail.py -- --src the-short-one.fbx --part SK_ZS_OpI_Top      then import_kit.sh with its name
import bpy, sys, os, math, bmesh
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {argv[i].lstrip("-"): argv[i + 1] for i in range(0, len(argv) - 1, 2)}; P = A["part"]; NA = 120; LOW, STEP = 0.955, 0.008
bpy.ops.wm.read_factory_settings(use_empty=True)


def load(f):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update()
    return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


def names(ob): gn = [g.name for g in ob.vertex_groups]; return [{gn[g.group]: g.weight for g in v.groups if g.weight > 0.001} for v in ob.data.vertices]


arm, ob = load(A["src"]); W = ob.matrix_world.copy(); I = W.inverted(); V = [W @ v.co for v in ob.data.vertices]; tri = [tuple(p.vertices) for p in ob.data.polygons]; T = BVHTree.FromPolygons(V, tri); SW = names(ob)
Z = np.arange(LOW, 1.13, 0.002); D = [Vector((math.cos(2 * math.pi * a / NA), math.sin(2 * math.pi * a / NA), 0)) for a in range(NA)]; O = lambda z: Vector((0, 0.01, z))
legs = np.full((NA, len(Z)), 9.0); LW = None
for c in "ABCDEFGHIJKLMNOP":
    a_, l = load(CH + "SK_ZS_Op%s/SK_ZS_Op%s_Legs.fbx" % (c, c)); M = l.matrix_world; lv = [M @ v.co for v in l.data.vertices]; t = BVHTree.FromPolygons(lv, [tuple(p.vertices) for p in l.data.polygons])
    if LW is None:
        LW = names(l); LK = KDTree(len(lv)); [LK.insert(p, i) for i, p in enumerate(lv)]; LK.balance()
    for a in range(NA):
        for j, z in enumerate(Z):
            h = t.ray_cast(O(z), D[a], 0.3)
            if h[0] is not None: legs[a, j] = min(legs[a, j], h[3])
    for x in (a_, l): bpy.data.objects.remove(x)
shirt = np.full((NA, len(Z)), np.nan)
for a in range(NA):
    for j, z in enumerate(Z):
        h = T.ray_cast(O(z), D[a], 0.26)
        if h[0] is not None and h[3] > 0.06: shirt[a, j] = h[3]
hem = np.array([Z[np.where(~np.isnan(shirt[a]))[0].min()] for a in range(NA)]); hem = np.array([max(hem[(a + k) % NA] for k in (-2, -1, 0, 1, 2)) for a in range(NA)]) + 0.006      # (the band starts a little above the hem, behind it)
at = lambda R, a, z: float(R[a % NA, int(np.clip(round((z - LOW) / 0.002), 0, len(Z) - 1))]); rh = np.array([at(shirt, a, hem[a]) for a in range(NA)]); rh = np.where(np.isnan(rh), np.nanmedian(rh), rh)
g = np.array([1, 2, 3, 2, 1]) / 9; rh = sum(g[k] * np.roll(rh, k - 2) for k in range(5)) - 0.0015; waist = np.array([min(at(legs, a + k, z) for k in (-1, 0, 1) for z in np.arange(LOW, 1.012, 0.004)) for a in range(NA)]) - 0.004
waist = sum(g[k] * np.roll(waist, k - 2) for k in range(5)); N = 16; bm = bmesh.new(); bm.from_mesh(ob.data); uvl = bm.loops.layers.uv.active; dl = bm.verts.layers.deform.active; vg = {x.name: x.index for x in ob.vertex_groups}; KD = KDTree(len(V)); [KD.insert(p, i) for i, p in enumerate(V)]; KD.balance()
FS = list(bm.faces); G = []; PZ = {}
for a in range(NA):
    G.append([])
    for j in range(N + 1):
        u = j / N; z = hem[a] + (LOW - hem[a]) * u; k = np.clip((hem[a] - z) / max(0.02, hem[a] - 1.008), 0, 1); k = k * k * (3 - 2 * k); r = rh[a] * (1 - k) + min(waist[a], rh[a] + 0.01) * k; p = O(z) + D[a] * r; v = bm.verts.new(I @ p); w = {}
        for src, KT, f in ((SW, KD, 1 - k), (LW, LK, k)):
            near = KT.find_n(p if src is LW else O(hem[a]) + D[a] * rh[a], 6); tot = sum(1 / (0.004 + q[2]) for q in near)
            for _, i, e in near:
                for n_, x in src[i].items(): w[n_] = w.get(n_, 0) + f * x / (0.004 + e) / tot
        t_ = sum(w.values()) or 1
        for n_, x in w.items():
            if n_ not in vg: vg[n_] = ob.vertex_groups.new(name=n_).index
            if x / t_ > 0.003: v[dl][vg[n_]] = x / t_
        G[a].append(v); PZ[v] = (a, z)
made = 0; CL = float(A.get("cloth", hem.max() + 0.06))      # (from here up is plain cloth to copy)
for a in range(NA):
    b = (a + 1) % NA
    for j in range(N):
        zc = hem[a] + (LOW - hem[a]) * (j + 0.5) / N; up = CL + (hem[a] - zc); am = 2 * math.pi * (a + 0.5) / NA; d = Vector((math.cos(am), math.sin(am), 0)); h = T.ray_cast(O(up) + d * (rh[a] + 0.03), -d, 0.1)
        if h[0] is None: h = T.find_nearest(O(up) + d * rh[a])
        src = FS[h[2]]; q = [W @ l.vert.co for l in src.loops][:3]; uv = [l[uvl].uv.copy() for l in src.loops][:3]; e1, e2 = q[1] - q[0], q[2] - q[0]; d11, d12, d22 = e1.dot(e1), e1.dot(e2), e2.dot(e2); det = d11 * d22 - d12 * d12 or 1e-12
        for c3 in ((G[a][j], G[a][j + 1], G[b][j + 1]), (G[a][j], G[b][j + 1], G[b][j])):
            f = bm.faces.new(c3); f.smooth = True; f.material_index = src.material_index; made += 1
            for l in f.loops:
                aa, z = PZ[l.vert]; m = O(CL + (hem[a] - z)) + D[aa] * ((W @ l.vert.co - O(z)).length) - q[0]; x1, x2 = m.dot(e1), m.dot(e2); s = (x1 * d22 - x2 * d12) / det; t2 = (x2 * d11 - x1 * d12) / det; l[uvl].uv = uv[0] + (uv[1] - uv[0]) * s + (uv[2] - uv[0]) * t2
new = [f for f in bm.faces if f.verts[0] in PZ]; bm.normal_update(); f = new[0]; c = W @ f.calc_center_median()
if (W.to_3x3() @ f.normal).dot(Vector((c.x, c.y - 0.01, 0))) < 0: bmesh.ops.reverse_faces(bm, faces=new)
bm.normal_update(); bm.to_mesh(ob.data); bm.free()
for o in list(bpy.data.objects) + list(bpy.data.armatures):
    if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
arm.name = arm.data.name = "root"; ob.name = P
bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=CH + P[:9] + "/" + P + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("TAIL", P, "%d faces; hem was at %.3f to %.3f m, now %.3f" % (made, hem.min() - 0.006, hem.max() - 0.006, LOW), flush=True)
