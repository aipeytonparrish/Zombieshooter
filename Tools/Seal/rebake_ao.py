# The shading map (ambient occlusion) of each SEAL raid body, baked again from the finished body alone.
#   blender -b --factory-startup -P Tools/Seal/rebake_ao.py -- <out folder> [name ...]      (names: Assault Fighter_A ...; none = all)
# rig_char.py baked it with the full scan lying over the cut copy: the two surfaces shaded each other in zebra patches, and
# every face, hand and sleeve in the game wore them as blotches.
import bpy, glob, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
args = sys.argv[sys.argv.index("--") + 1:]
OUT, want = args[0], args[1:]
os.makedirs(OUT, exist_ok=True)
for blend in sorted(glob.glob(ROOT + "/Saved/Blender/Meshy/SK_ZS_Seal_*/SK_ZS_Seal_*.blend")):
    name = os.path.basename(blend)[:-6]
    if want and name.replace("SK_ZS_Seal_", "") not in want:
        continue
    bpy.ops.wm.open_mainfile(filepath=blend, load_ui=False, use_scripts=False)
    sc = bpy.context.scene
    meshes = [o for o in sc.objects if o.type == "MESH" and o.data.uv_layers and o.vertex_groups]
    print("REBAKE", name, [(o.name, len(o.data.polygons)) for o in sc.objects if o.type == "MESH"])
    body = max(meshes, key=lambda o: len(o.vertex_groups))
    for o in sc.objects:
        o.hide_render = o is not body
        o.hide_set(o is not body)
        o.select_set(False)
    body.select_set(True); bpy.context.view_layer.objects.active = body
    sc.render.engine = "CYCLES"
    pr = bpy.context.preferences.addons["cycles"].preferences
    for dev in ("OPTIX", "CUDA"):
        try:
            pr.compute_device_type = dev; pr.get_devices()
            if any(x.type == dev for x in pr.devices):
                for x in pr.devices: x.use = x.type == dev
                sc.cycles.device = "GPU"; break
        except Exception: pass
    sc.cycles.samples = 96
    if not sc.world: sc.world = bpy.data.worlds.new("w")
    sc.world.light_settings.distance = 0.18
    mt = bpy.data.materials.new("AOB"); mt.use_nodes = True
    im = bpy.data.images.new("AO", 2048, 2048, alpha=False); im.colorspace_settings.name = "Non-Color"
    n = mt.node_tree.nodes.new("ShaderNodeTexImage"); n.image = im; mt.node_tree.nodes.active = n
    body.data.materials.clear(); body.data.materials.append(mt)
    bpy.ops.object.bake(type="AO", margin=16, use_selected_to_active=False)
    im.filepath_raw = OUT + "/" + name + "_AO.png"; im.file_format = "PNG"; im.save()
    print("REBAKED", name)
