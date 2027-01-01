# A cloth that is worn under helmets, drawn in at the nape so that it goes up inside the rim and not over it (head_tuck.py has taken away what was under it there).
#   blender -b --factory-startup --python Tools/Seal/nape_in.py -- --name face_balaclava [--by 0.010]      (run once after fit_gear.py has made the piece)
import bpy, sys, os
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); GEAR = ROOT + "/Saved/Blender/Seal/gear/"; argv = sys.argv[sys.argv.index("--") + 1:]; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2]))
n = "g_" + A["name"]; bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=GEAR + n + ".fbx"); arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); bpy.context.view_layer.update()
if ob.data.get("nape"): print("NAPE done before"); sys.exit(0)
H = arm.matrix_world @ arm.data.bones["head"].head_local; M = ob.matrix_world; I = M.inverted(); k = 0
for v in ob.data.vertices:
    p = M @ v.co; dx, dy = p.x - H.x, p.y - (H.y - 0.008); r = np.hypot(dx, dy); back = np.clip((dy / max(r, 1e-4) - 0.15) / 0.35, 0, 1); up = np.clip((p.z - (H.z - 0.005)) / 0.022, 0, 1) * np.clip((H.z + 0.125 - p.z) / 0.03, 0, 1); w = back * up * up * (3 - 2 * up)
    if w > 0.01: f = 1 - float(A.get("by", 0.010)) * w / r; p.x, p.y = H.x + dx * f, H.y - 0.008 + dy * f; v.co = I @ p; k += 1
ob.data["nape"] = 1; arm.name = arm.data.name = "root"; bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=GEAR + n + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
print("NAPE", n, k, "points drawn in, head joint at", tuple(round(c, 3) for c in H))
