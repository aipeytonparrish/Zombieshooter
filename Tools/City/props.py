# The city's cars, stalls and the man's pack (Meshy .glb, taken apart by Tools/Seal/glb_extract.py) into game meshes: real size, front along +x,
# pivot at the bottom middle.   blender -b --factory-startup --python Tools/City/props.py -- [name ...] [shot]   ->  Saved/Blender/City/<name>.fbx
import bpy, math, os, sys
import numpy as np
from mathutils import Matrix, Vector
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); OUT = ROOT + "/Saved/Blender/City/"; GLB = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/city/"
# name: (metres, along which axis once turned, degrees to turn it so that its front looks along +x)
SPEC = {"car_corolla": (4.25, 0, 180), "car_taxi": (4.35, 0, 180), "car_hatch": (3.75, 0, 180), "car_van": (4.45, 0, 180), "car_pickup": (4.95, 0, 180), "car_bus": (8.6, 0, 180),
        "stall_a": (2.5, 2, -90), "stall_b": (2.5, 2, 90), "stall_c": (2.5, 2, 90), "stall_d": (2.5, 2, 90), "backpack": (.47, 2, 0)}
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; shot = "shot" in args; want = [a for a in args if a != "shot"]
for name, (size, ax, yaw) in SPEC.items():
    if want and name not in want: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=GLB + name + ".glb")
    ob = [o for o in bpy.data.objects if o.type == "MESH"][0]
    for o in bpy.data.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob; bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM"); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.data.transform(Matrix.Rotation(math.radians(yaw), 4, "Z")); co = np.empty(len(ob.data.vertices) * 3, np.float32); ob.data.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    mn, mx = co.min(0), co.max(0); k = size / float((mx - mn)[ax])
    ob.data.transform(Matrix.Scale(k, 4) @ Matrix.Translation(Vector((-float(mn[0] + mx[0]) / 2, -float(mn[1] + mx[1]) / 2, -float(mn[2]))))); ob.data.shade_smooth(); ob.name = "SM_" + name
    print("PROP", name, len(ob.data.polygons), "faces; metres", [round(float(v) * k, 2) for v in mx - mn], flush=True)
    if shot:
        s = bpy.context.scene; s.render.engine = "BLENDER_WORKBENCH"; s.display.shading.light = "STUDIO"; s.display.shading.color_type = "TEXTURE"; s.render.resolution_x = 480; s.render.resolution_y = 330
        d = float(max(mx - mn)) * k; cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); s.collection.objects.link(cam); s.camera = cam; h = float((mx - mn)[2]) * k
        for tag, at in (("x", (d * 1.5, -d * .25, h * .9)), ("y", (d * .1, -d * 1.5, h * .9))):      # (from in front of +x, and from -y)
            cam.location = at; cam.rotation_euler = (Vector((0, 0, h * .5)) - Vector(at)).to_track_quat("-Z", "Y").to_euler(); s.render.filepath = OUT + "shots/%s_%s.png" % (name, tag); bpy.ops.render.render(write_still=True)
    ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M"))
    bpy.ops.export_scene.fbx(filepath=OUT + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
