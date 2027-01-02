# No shirt or jacket comes through a vest: each vest's front and back are moved out, softly, wherever any top it is worn over stands outside it.
# The plain size is worn over the ten thin tops, the "_l" size over the ten thick ones (ZSSealKit::Dress).
#   blender -b --factory-startup --python Tools/Seal/over_tops.py -- [--gear g_pc_breacher,g_pc_breacher_l] [--fix 1]      then import_kit.sh with the names it changed
import bpy, sys, os, glob, shutil
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; GEAR = ROOT + "/Saved/Blender/Seal/gear/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = {argv[i].lstrip("-"): argv[i + 1] for i in range(0, len(argv) - 1, 2)}
THIN, THICK, GAP = "ABCEGILQST", "DFHJKMNOPR", 0.0035; names = A["gear"].split(",") if "gear" in A else [os.path.basename(f)[:-4] for f in sorted(glob.glob(GEAR + "g_pc_*.fbx") + glob.glob(GEAR + "g_rig_*.fbx")) if "before" not in f]
X = np.arange(-0.15, 0.1501, 0.005); Z = np.arange(1.00, 1.50, 0.005)


def load(f):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); M = ob.matrix_world
    return arm, ob, BVHTree.FromPolygons([M @ v.co for v in ob.data.vertices], [tuple(p.vertices) for p in ob.data.polygons])


def depth(t, s):      # (how far out it stands behind, s = 1, or in front, s = -1)
    d = Vector((0, -s, 0)); return np.array([[(lambda h: s * h[0].y if h[0] is not None else np.nan)(t.ray_cast(Vector((x, s * 0.6, z)), d, 0.6)) for x in X] for z in Z])


TD = {}
for c in "ABCDEFGHIJKLMNOPQRST": t = load(CH + "SK_ZS_Op%s/SK_ZS_Op%s_Top.fbx" % (c, c))[2]; TD[c] = {s: depth(t, s) for s in (1, -1)}
blur = lambda R, n: R if n == 0 else blur(sum(np.roll(np.roll(np.pad(R, 2, mode="edge"), i, 0), j, 1) for i in (-1, 0, 1) for j in (-1, 0, 1))[2:-2, 2:-2] / 9, n - 1)
for n in names:
    arm, ob, t = load(GEAR + n + ".fbx"); W = ob.matrix_world.copy(); I = W.inverted(); V = np.array([(W @ v.co)[:] for v in ob.data.vertices]); said = []; P = V.copy()
    for s in (1, -1):
        D = depth(t, s); need = np.zeros(D.shape); bad = np.zeros(D.shape); ok = D > 0.045
        for c in (THICK if n.endswith("_l") else THIN):
            q = TD[c][s] - D; q = np.where(ok & ~np.isnan(q) & (q < 0.016), q, -1)      # (more than that is a gap the vest leaves open, not cloth coming through)
            if (q > 0).any(): said.append("%s %s %.1f mm at %d" % ("behind" if s > 0 else "in front", c, 1000 * q.max(), (q > 0).sum()))
            need = np.maximum(need, np.where(q > -GAP, q + GAP, 0))
        if A.get("fix") != "1" or not (need > GAP).any(): continue
        wide = need.copy()
        for _ in range(2): wide = np.maximum.reduce([np.roll(np.roll(np.pad(wide, 1, mode="edge"), i, 0), j, 1)[1:-1, 1:-1] for i in (-1, 0, 1) for j in (-1, 0, 1)])
        wide = np.maximum(blur(wide, 3), need); wide = blur(wide, 1); fx = np.clip((V[:, 0] - X[0]) / 0.005, 0, len(X) - 1.001); fz = np.clip((V[:, 2] - Z[0]) / 0.005, 0, len(Z) - 1.001); i, j = fz.astype(int), fx.astype(int); u, v = fz - i, fx - j
        mv = (1 - u) * ((1 - v) * wide[i, j] + v * wide[i, j + 1]) + u * ((1 - v) * wide[i + 1, j] + v * wide[i + 1, j + 1]); P[:, 1] += s * mv * np.clip((s * V[:, 1] - 0.02) / 0.04, 0, 1) * np.clip((0.15 - np.abs(V[:, 0])) / 0.03, 0, 1)
    print("VEST", n, "; ".join(said) or "clear of every top", "-> moved by up to %.1f mm" % (1000 * np.abs(P - V).max()) if (P != V).any() else "", flush=True)
    if (P == V).all(): continue
    if not os.path.exists(GEAR + "before_over/" + n + ".fbx"): os.makedirs(GEAR + "before_over", exist_ok=True); shutil.copyfile(GEAR + n + ".fbx", GEAR + "before_over/" + n + ".fbx")
    for x, p in zip(ob.data.vertices, P): x.co = I @ Vector(p.tolist())
    for o in list(bpy.data.objects) + list(bpy.data.armatures):
        if o.name.startswith("root") and o not in (arm, arm.data): o.name = "old_root"
    arm.name = arm.data.name = "root"; ob.name = n
    bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=GEAR + n + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
