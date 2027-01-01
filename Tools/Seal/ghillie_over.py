# A second, wider cut of the ghillie hood for jackets with a hood or a high collar, which came through it: its neck and cape go out over them.
#   blender -b --factory-startup --python Tools/Seal/ghillie_over.py      -> g_hat_ghillie_l.fbx (the pictures are the first one's)
import bpy, sys, os, math
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"
NA, Z = 90, np.arange(1.40, 1.70, 0.006); YC = 0.022


def load(f):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=f); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update(); return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


bpy.ops.wm.read_factory_settings(use_empty=True); R = np.zeros((NA, len(Z)))
for X in "ABCDEFGHIJKLMNOP":
    a, o = load(CH + "SK_ZS_Op%s/SK_ZS_Op%s_Top.fbx" % (X, X)); M = o.matrix_world; P = np.array([(M @ v.co)[:] for v in o.data.vertices]); T = BVHTree.FromPolygons([Vector(p) for p in P], [tuple(f.vertices) for f in o.data.polygons]); mine = np.zeros_like(R)
    for i in range(NA):
        d = Vector((math.sin(i / NA * 2 * math.pi), math.cos(i / NA * 2 * math.pi), 0))      # (0 is behind him)
        for j, z in enumerate(Z):
            h = T.ray_cast(Vector((0, YC, z)) + d * 0.24, -d, 0.23)
            if h[3] is not None: mine[i, j] = 0.24 - h[3]
    hood = mine[:, Z > 1.535].max(); print("TOP", X, "reaches %.3f m at 1.56" % mine[:, np.argmin(abs(Z - 1.56))].max(), "%.3f at 1.60" % mine[:, np.argmin(abs(Z - 1.60))].max(), flush=True); R = np.maximum(R, mine)
    for q in (a, o): bpy.data.objects.remove(q)
arm, ob = load(GEAR + "g_hat_ghillie.fbx"); M = ob.matrix_world; I = M.inverted(); P = np.array([(M @ v.co)[:] for v in ob.data.vertices]); dx, dy = P[:, 0], P[:, 1] - YC; r = np.hypot(dx, dy); an = np.arctan2(dx, dy) / (2 * math.pi) * NA % NA
ci = an.astype(int) % NA; cj = np.clip(((P[:, 2] - Z[0]) / 0.006).astype(int), 0, len(Z) - 1); ins = (P[:, 2] > Z[0]) & (P[:, 2] < Z[-1]); need = np.zeros_like(R)
for i in range(NA):
    for j in range(len(Z)):
        k = ins & (np.abs((ci - i + NA // 2) % NA - NA // 2) <= 1) & (np.abs(cj - j) <= 1)
        if k.sum() < 4 or R[i, j] < 0.03: continue
        need[i, j] = max(0.0, min(R[i, j], 0.235) + 0.012 - np.percentile(r[k], 12))
need = np.minimum(need, 0.11)
mx = np.max([np.pad(np.roll(need, a_, 0), ((0, 0), (3, 3)))[:, 3 + b_:3 + b_ + len(Z)] for a_ in range(-2, 3) for b_ in range(-3, 4)], 0); g = np.exp(-0.5 * (np.arange(-4, 5) / 1.8) ** 2); g /= g.sum()
mx = sum(g[i] * np.roll(mx, i - 4, 0) for i in range(9)); q = np.pad(mx, ((0, 0), (4, 4)), mode="edge"); mx = sum(g[i] * q[:, i:i + len(Z)] for i in range(9))
fi = an; i0 = np.floor(fi).astype(int) % NA; i1 = (i0 + 1) % NA; fa = fi - np.floor(fi); fj = np.clip((P[:, 2] - Z[0]) / 0.006, 0, len(Z) - 1.001); j0 = fj.astype(int); fb = fj - j0
go = (1 - fa) * ((1 - fb) * mx[i0, j0] + fb * mx[i0, j0 + 1]) + fa * ((1 - fb) * mx[i1, j0] + fb * mx[i1, j0 + 1]); go *= np.clip((1.70 - P[:, 2]) / 0.03, 0, 1) * np.clip((P[:, 2] - 1.38) / 0.03, 0, 1)
# (the edge round his face stays: in front only what is below the chin goes out)
front = np.clip((-dy / np.maximum(r, 1e-4) - 0.55) / 0.2, 0, 1); go *= 1 - front * np.clip((P[:, 2] - 1.555) / 0.02, 0, 1)
f = 1 + go / np.maximum(r, 0.02)
for v, x, y, z, k in zip(ob.data.vertices, dx, dy, P[:, 2], f): v.co = I @ Vector((x * k, YC + y * k, z))
arm.name = arm.data.name = "root"; ob.name = "g_hat_ghillie_l"; bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=GEAR + "g_hat_ghillie_l.fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
bpy.data.libraries.write(GEAR + "g_hat_ghillie_l.blend", {ob, arm}); print("GHILLIE", "most out %.3f m, %d points moved" % (go.max(), (go > 0.002).sum()))
