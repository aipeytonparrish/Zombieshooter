"""The scans' sights are solid: this cuts the way through the small reflex's window and the long tube, so he sees the world in
them. Works on Saved/Blender/Meshy/SM_ZS_<name>/SM_ZS_<name>.fbx in place, keeping the first one as _whole.fbx.
  blender -b --factory-startup --python Tools/Seal/sight_open.py"""
import bpy, os, shutil, math
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
WAY = {"SFReflex": ("box", 0.0, 2.63, 0.98, 0.80), "SFTube": ("tube", 0.24, 0.36, 1.06, 1.06)}      # cm: right, up, half width, half height
for name, (kind, y, z, hw, hh) in WAY.items():
    f = ROOT + "/Saved/Blender/Meshy/SM_ZS_%s/SM_ZS_%s" % (name, name)
    if not os.path.exists(f + "_whole.fbx"): shutil.copyfile(f + ".fbx", f + "_whole.fbx")
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f + "_whole.fbx"); o = [x for x in bpy.data.objects if x.type == "MESH"][0]
    bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); n0 = len(o.data.polygons)
    if kind == "tube": bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.01, depth=0.4, rotation=(math.pi / 2, 0, 0))
    else:
        bpy.ops.mesh.primitive_cube_add(size=0.02); c = bpy.context.object; c.scale = (1, 20, 1); bpy.ops.object.transform_apply(scale=True); m = c.modifiers.new("b", "BEVEL"); m.width = 0.0025; m.segments = 5; bpy.ops.object.modifier_apply(modifier="b")
    c = bpy.context.object; bpy.ops.object.transform_apply(rotation=True); c.scale = (hw, 1, hh); c.location = (-y / 100, 0, z / 100); bpy.ops.object.transform_apply(location=True, scale=True)
    # (the walls of the cut take the colour of a dark, plain spot)
    P = np.empty(len(o.data.polygons) * 3, np.float32); o.data.polygons.foreach_get("center", P); P = P.reshape(-1, 3) * 100; i = int(np.argmin(np.abs(P[:, 2] + 2.0) + np.abs(P[:, 1])))
    uvn = o.data.uv_layers.active.name; duv = o.data.uv_layers.active.data[o.data.polygons[i].loop_start].uv.copy(); ly = c.data.uv_layers.active or c.data.uv_layers.new(name=uvn); ly.name = uvn
    for l in ly.data: l.uv = duv
    for x in c.data.polygons: x.use_smooth = kind == "tube"
    bpy.context.view_layer.objects.active = o; b = o.modifiers.new("way", "BOOLEAN"); b.operation = "DIFFERENCE"; b.solver = "EXACT"; b.use_self = True; b.use_hole_tolerant = True; b.object = c; bpy.ops.object.modifier_apply(modifier="way"); bpy.data.objects.remove(c)
    dg = bpy.context.evaluated_depsgraph_get(); hit = [bpy.context.scene.ray_cast(dg, (-(y + a * hw) / 100, 0.3, (z + b_ * hh) / 100), (0, -1, 0))[0] for a in (-.7, 0, .7) for b_ in (-.7, 0, .7)]
    print("CUT", name, n0, "->", len(o.data.polygons), "clear" if not any(hit) else "STILL SHUT at %d of 9" % sum(hit)); bpy.ops.object.select_all(action="DESELECT"); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=f + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
