# The prep puts a gun's middle by its box, so a charging handle or a bolt pushes the barrel off the centre line and a sight on the line
# stands beside it. Moves each named gun sideways until its muzzle's middle is on the line (Y 0), and says by how much.
#   blender -b --factory-startup --python Tools/Seal/centre_guns.py -- SFSPR SFEBR ...
import bpy, sys, os, json, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
for g in sys.argv[sys.argv.index("--") + 1:]:
    d = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/" % g; f = d + "SM_ZS_%s.fbx" % g
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f)
    obs = [o for o in bpy.data.objects if o.type == "MESH"]; bpy.ops.object.select_all(action="DESELECT")
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]; bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    V = np.concatenate([np.array([v.co for v in o.data.vertices]) for o in obs]); m = V[V[:, 1] < V[:, 1].min() + 0.02]     # (the muzzle is at -Y here; X is the side)
    off = float(m[:, 0].min() + m[:, 0].max()) / 2
    for o in obs: o.data.transform(__import__("mathutils").Matrix.Translation((-off, 0, 0)))
    bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
    j = d + "bounds.json"; b = json.load(open(j))
    if "min" in b: b["min"][1] += off * 100; b["max"][1] += off * 100; json.dump(b, open(j, "w"), indent=1)
    print("CENTRE %-8s moved %.2f cm right" % (g, off * 100), flush=True)
