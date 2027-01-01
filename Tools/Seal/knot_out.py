# What ties behind the neck, brought out of it: the back of a face cloth moves straight out from the neck's middle until it clears all sixteen
# necks, as the game has them (the heads' .fbx files). Folds and the knot move as one, so they keep their shape.
#   blender -b --factory-startup --python Tools/Seal/knot_out.py -- --gear g_face_bandana [--heads HeadGait] [--gap 0.003]      then import_kit.sh with its name
import bpy, sys, os, shutil
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:]; A = {"heads": "HeadGait", "gap": "0.003", "men": "ABCDEFGHIJKLMNOP"}
for i in range(0, len(argv) - 1, 2): A[argv[i].lstrip("-")] = argv[i + 1]
gap = float(A["gap"]); G = A["gear"]; f = GEAR + G + ".fbx"; NA, DZ = 72, 0.004; bpy.ops.wm.read_factory_settings(use_empty=True)


def load(p):
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=p); new = [o for o in bpy.data.objects if o not in was]; bpy.context.view_layer.update()
    return next(o for o in new if o.type == "ARMATURE"), next(o for o in new if o.type == "MESH")


if not os.path.exists(GEAR + G + "_before_knot.fbx"): shutil.copyfile(f, GEAR + G + "_before_knot.fbx")
arm, ob = load(GEAR + G + "_before_knot.fbx"); W = ob.matrix_world.copy(); H, N1 = (np.array(arm.matrix_world @ arm.data.bones[b].head_local) for b in ("head", "neck_01"))
V = np.array([(W @ v.co)[:] for v in ob.data.vertices]); z0, z1 = V[:, 2].min() - DZ, V[:, 2].max() + DZ; zs = np.arange(z0, z1, DZ); cy = np.interp(zs, [N1[2], H[2]], [N1[1] - 0.008, H[1] - 0.008]); an = (np.arange(NA) + 0.5) * 2 * np.pi / NA
skin = np.zeros((len(zs), NA))
for c in A["men"]:
    n = "SK_ZS_Op" + c; a_, h = load(CH + n + "/" + n + "_" + A["heads"] + ".fbx"); M = h.matrix_world; T = BVHTree.FromPolygons([M @ v.co for v in h.data.vertices], [tuple(p.vertices) for p in h.data.polygons])
    for i, z in enumerate(zs):
        for j, t in enumerate(an):
            if np.sin(t) < -0.3: continue      # (his front stays as it is)
            o = Vector((0, cy[i], z)); d = Vector((np.cos(t), np.sin(t), 0)); q = T.ray_cast(o + d * 0.14, -d, 0.14)
            if q[0] is not None and q[3] < 0.13: skin[i, j] = max(skin[i, j], 0.14 - q[3])
    for x in (a_, h): bpy.data.objects.remove(x)
iz = np.clip(((V[:, 2] - z0) / DZ).astype(int), 0, len(zs) - 1); dx, dy = V[:, 0], V[:, 1] - np.interp(V[:, 2], zs, cy); R = np.hypot(dx, dy); th = np.arctan2(dy, dx) % (2 * np.pi); ja = np.minimum((th / (2 * np.pi) * NA).astype(int), NA - 1)
need = np.zeros((len(zs), NA))
for i in range(len(zs)):
    for j in range(NA):
        k = (iz == i) & (ja == j)
        if k.any() and skin[i, j] > 0: need[i, j] = max(0, skin[i, j] + gap - np.percentile(R[k], 15))
wide = need.copy()      # (the most asked for nearby, then eased: nothing is left short)
for s in (1, 2): wide = np.maximum.reduce([np.roll(wide, a, 1) for a in (-1, 0, 1)] + [np.vstack([wide[1:], wide[-1:]]), np.vstack([wide[:1], wide[:-1]])])
g = np.exp(-(np.arange(-6, 7) / 2.0) ** 2 / 2); g /= g.sum(); wide = np.apply_along_axis(lambda y: np.convolve(np.r_[y[-6:], y, y[:6]], g, "valid"), 1, wide); wide = np.apply_along_axis(lambda y: np.convolve(np.pad(y, 6, mode="edge"), g, "valid"), 0, wide)
fz = np.clip((V[:, 2] - z0) / DZ - 0.5, 0, len(zs) - 1.001); i0 = fz.astype(int); u = fz - i0; fa = th / (2 * np.pi) * NA - 0.5; j0 = np.floor(fa).astype(int); v = fa - j0; at = lambda i, j: wide[i, j % NA]
mv = (1 - u) * ((1 - v) * at(i0, j0) + v * at(i0, j0 + 1)) + u * ((1 - v) * at(i0 + 1, j0) + v * at(i0 + 1, j0 + 1)); mv *= np.clip((np.sin(th) + 0.25) / 0.35, 0, 1)
P = V.copy(); P[:, 0] += dx / np.maximum(R, 1e-4) * mv; P[:, 1] += dy / np.maximum(R, 1e-4) * mv; inv = W.inverted()
for vt, p in zip(ob.data.vertices, P): vt.co = inv @ Vector(p.tolist())
for o in list(bpy.data.objects) + list(bpy.data.armatures):
    if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
arm.name = arm.data.name = "root"; ob.name = G
bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("KNOT", G, "the back moved out by up to %.1f mm; %d of %d points" % (1000 * mv.max(), int((mv > 0.0005).sum()), len(mv)), flush=True)
