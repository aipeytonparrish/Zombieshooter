# The hidden sleeve that runs on from each head down inside the collar (cut_body.py) took its colour edge by edge, so an open
# collar showed a neck in dark and light stripes. Here it gets one clean piece of that man's own neck, all round, and the ragged
# line where the scan ended is evened out. Every variant of every head; safe to run again.
#   blender -b --factory-startup --python Tools/Seal/neck_fix.py [-- --men BK] [--dry 1]      (after cut_body.py; then import_kit.sh)
import bpy, sys, os, glob, json
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))


def lin(c): return np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)


for X in A.get("men", "ABCDEFGHIJKLMNOP"):
    n = "SK_ZS_Op" + X; pic = None
    for f in sorted(glob.glob(CH + n + "/" + n + "_Head*.fbx")):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        im = bpy.data.images.load(CH + n + "/" + n + "_BaseColor.png"); im.scale(1024, 1024); px = np.empty(1024 * 1024 * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(1024, 1024, 4)[:, :, :3]
        bpy.ops.import_scene.fbx(filepath=f); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); me = ob.data; bpy.context.view_layer.update()
        T = np.array([list(p.vertices) for p in me.polygons]); uv = np.empty(len(me.loops) * 2); L = me.uv_layers[0].data; L.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2)
        M = np.array(ob.matrix_world); P = np.array([list(v.co) for v in me.vertices]) @ M[:3, :3].T + M[:3, 3]; c = P[T].mean(1); H = np.array(arm.matrix_world @ arm.data.bones["head"].head_local)
        area = np.abs(np.cross(uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0])); sl = (area < 1e-10) & (c[:, 2] < H[2] + 0.06)      # (a sleeve's faces have one spot of the picture each)
        m = uv.mean(1) % 1; xy = (m * 1023).astype(int); C = px[xy[:, 1], xy[:, 0]]; mx, mn = C.max(1), C.min(1); sat = (mx - mn) / np.maximum(mx, 1e-4); lum = C @ np.array([.3, .59, .11])
        hue = np.degrees(np.arctan2(1.7320508 * (C[:, 1] - C[:, 2]), 2 * C[:, 0] - C[:, 1] - C[:, 2])) % 360; skin = (hue > 4) & (hue < 34) & (sat > .26) & (sat < .8) & (lum > .08)
        if not sl.any(): print("NECK", os.path.basename(f), "no sleeve"); continue
        for band in ((-0.06, 0.03), (-0.08, 0.06), (-0.08, 0.10)):      # (his neck: as low as there is skin, under the jaw and behind)
            k = skin & ~sl & (c[:, 2] > H[2] + band[0]) & (c[:, 2] < H[2] + band[1]) & (np.hypot(c[:, 0], c[:, 1] - H[1]) < 0.12)
            if k.sum() > 150: break
        if k.sum() < 20: print("NECK", os.path.basename(f), "no skin found", int(k.sum())); continue
        i = np.where(k)[0]; best = None; want = np.array(json.load(open(CH + n + "/kit.json"))["face"]) * 0.93      # (his face's own tone, a shade down: the scan's neck has stubble and the collar's shadow in it)
        for j in i[np.argsort(np.abs(C[i] - want).sum(1))[:160]]:
            x, y = xy[j]; w = px[max(0, y - 7):y + 8, max(0, x - 7):x + 8].reshape(-1, 3); d = float(w.std(0).mean() + abs(w.mean(0) - C[j]).mean() + 0.35 * abs(C[j] - want).mean())
            if best is None or d < best[0]: best = (d, j)
        u = m[best[1]]; uv[sl] = u; L.foreach_set("uv", uv.ravel())
        # the ragged line: skin faces of the scan that touch the sleeve and are much darker than the neck go with it
        V = np.zeros(len(P), bool); V[T[sl].ravel()] = True; near = ~sl & V[T].any(1) & (lum < 0.72 * lum[best[1]]) & (c[:, 2] < H[2] + 0.03); uv[near] = u; L.foreach_set("uv", uv.ravel()); me.update()
        if f.endswith("_Head.fbx"): print("NECK", n, "sleeve", int(sl.sum()), "rag", int(near.sum()), "skin", int(k.sum()), "colour", np.round(lin(C[best[1]]), 3), "even %.3f" % best[0], flush=True)
        if A.get("dry"): continue
        me.materials.clear(); me.materials.append(bpy.data.materials.new("M_" + os.path.basename(f)[:-4])); ob.name = os.path.basename(f)[:-4]
        for o in bpy.data.objects: o.select_set(o in (arm, ob))
        bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("DONE")
