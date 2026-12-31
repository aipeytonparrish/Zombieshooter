"""A body's shade map baked again, from its finished .blend: blender -b --python bake_ao.py -- NAME"""
import bpy, os, sys
NAME = sys.argv[sys.argv.index("--") + 1]; D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Saved", "Blender", "Meshy", NAME)
bpy.ops.wm.open_mainfile(filepath=os.path.join(D, NAME + ".blend"))
ms = [o for o in bpy.data.objects if o.type == "MESH"]; lo = max(ms, key=lambda o: len(o.data.polygons)); print("RIG", NAME, [(o.name, len(o.data.polygons)) for o in ms])
for o in ms: o.hide_render = o is not lo
sc = bpy.context.scene; sc.render.engine = "CYCLES"; sc.cycles.samples = 64
pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
for x in pr.devices: x.use = x.type == "OPTIX"
sc.cycles.device = "GPU"; sc.world = bpy.data.worlds.new("w"); sc.world.light_settings.distance = 0.14
im = bpy.data.images.new("AO", 2048, 2048, alpha=False); im.colorspace_settings.name = "Non-Color"
mt = bpy.data.materials.new("AO"); mt.use_nodes = True; n = mt.node_tree.nodes.new("ShaderNodeTexImage"); n.image = im; mt.node_tree.nodes.active = n
lo.data.materials.clear(); lo.data.materials.append(mt)
lo.hide_set(False); bpy.ops.object.select_all(action="DESELECT"); lo.select_set(True); bpy.context.view_layer.objects.active = lo
bpy.ops.object.bake(type="AO", use_selected_to_active=False, margin=16)
im.filepath_raw = os.path.join(D, NAME + "_AO.png"); im.file_format = "PNG"; im.save(); print("RIG baked")
