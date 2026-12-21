# The Bionic 47 pack's ten 1940s cars (the owner's pack: GLB, one mesh and one PBR material each, metres, length along
# +X, wheels on the ground, centred) made ready for Tools/Import/import_bionic_cars.py, the same way as the Meshy props:
# one FBX per car and its maps as PNGs - the colour, the normal map, and the glTF metal/roughness map split into a
# roughness and a metal map (glTF keeps roughness in green, metal in blue) - so the game's M_ZS_MeshyPBR (whose Tint
# burns a wreck dark) can wear them. Also a small side picture of each (front to the right if bounds.json says
# front=+X) and its bounds in the game's centimetres.
# Run: blender -b --factory-startup --python Tools/Blender/prep_bionic_cars.py [-- <stem> ...]
# Reads SourceArt/ThirdParty/Bionic47/Bionic 47/06_Cars_1940s copy/GLB/*.glb; writes Saved/Blender/Bionic47Cars/<Name>/.
import bpy, glob, json, os, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "SourceArt", "ThirdParty", "Bionic47", "Bionic 47", "06_Cars_1940s copy", "GLB")
OUT = os.path.join(ROOT, "Saved", "Blender", "Bionic47Cars")
ONLY = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
os.makedirs(OUT, exist_ok=True)


def save_image(img, path, channel=None, size=None):
    """Write img to path as PNG; channel 1/2 = that channel alone as grey."""
    w, h = img.size
    if channel is None and size is None:
        img.filepath_raw = path
        img.file_format = 'PNG'
        img.save()
        return
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    g = px[:, :, channel]
    out = np.stack([g, g, g, np.ones_like(g)], axis=-1)
    o = bpy.data.images.new(os.path.basename(path), w, h, alpha=False, float_buffer=False)
    o.colorspace_settings.name = 'Non-Color'
    o.pixels.foreach_set(out.ravel())
    o.filepath_raw = path
    o.file_format = 'PNG'
    o.save()
    bpy.data.images.remove(o)


def source_image(node_input):
    """The image feeding a shader socket, through Separate/Normal Map nodes."""
    if not node_input.is_linked:
        return None
    n = node_input.links[0].from_node
    for _ in range(4):
        if n.type == 'TEX_IMAGE':
            return n.image
        ins = [i for i in n.inputs if i.is_linked]
        if not ins:
            return None
        n = ins[-1].links[0].from_node if n.type == 'NORMAL_MAP' else ins[0].links[0].from_node
    return None


summary = {}
for path in sorted(glob.glob(os.path.join(SRC, "*.glb"))):
    stem = os.path.splitext(os.path.basename(path))[0]
    if ONLY and stem not in ONLY:
        continue
    name = "SM_B47_Car_" + "".join(stem.split("_")[1:])
    od = os.path.join(OUT, name)
    os.makedirs(od, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=path)
    meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    # Unparent (the glTF root node) keeping the transform, then bake it in.
    bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    ob.name = name
    ob.data.name = name
    # The maps.
    mat = ob.data.materials[0]
    bsdf = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    base = source_image(bsdf.inputs['Base Color'])
    rough = source_image(bsdf.inputs['Roughness'])
    metal = source_image(bsdf.inputs['Metallic'])
    normal = source_image(bsdf.inputs['Normal'])
    if base:
        save_image(base, os.path.join(od, name + "_BaseColor.png"))
    if normal:
        save_image(normal, os.path.join(od, name + "_Normal.png"))
    if rough:
        save_image(rough, os.path.join(od, name + "_Roughness.png"), channel=1)
    if metal:
        save_image(metal, os.path.join(od, name + "_Metallic.png"), channel=2)
    # Bounds (cm, Unreal axes: Blender's Y flipped) and which end is the front: the end whose lowest faces sit higher
    # (the bumper and the grille's overhang) is hard to tell; the bonnet end is lower than the cab/roof end, so the
    # front is the end whose top in its last 20 per cent of length is lower.
    vs = np.empty(len(ob.data.vertices) * 3, dtype=np.float32)
    ob.data.vertices.foreach_get("co", vs)
    vs = vs.reshape(-1, 3)
    mn, mx = vs.min(axis=0), vs.max(axis=0)
    L = mx[0] - mn[0]
    top_pos = vs[vs[:, 0] > mx[0] - 0.2 * L][:, 2].max()
    top_neg = vs[vs[:, 0] < mn[0] + 0.2 * L][:, 2].max()
    front = "+X" if top_pos < top_neg else "-X"
    info = {"min_cm": [round(float(mn[0]) * 100, 1), round(float(-mx[1]) * 100, 1), round(float(mn[2]) * 100, 1)],
            "max_cm": [round(float(mx[0]) * 100, 1), round(float(-mn[1]) * 100, 1), round(float(mx[2]) * 100, 1)],
            "front": front, "end_tops_m": [round(float(top_neg), 2), round(float(top_pos), 2)],
            "faces": len(ob.data.polygons), "maps": [bool(base), bool(normal), bool(rough), bool(metal)]}
    json.dump(info, open(os.path.join(od, "bounds.json"), "w"), indent=1)
    summary[name] = info
    # The FBX (the same settings as the Meshy props).
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(od, name + ".fbx"), use_selection=True, object_types={'MESH'},
                             apply_unit_scale=True, global_scale=1.0, mesh_smooth_type='FACE', path_mode='STRIP')
    # A side picture (workbench, textured), looking along +Y so +X is to the right.
    sc = bpy.context.scene
    cam_d = bpy.data.cameras.new("cam")
    cam_d.type = 'ORTHO'
    cam_d.ortho_scale = float(L) * 1.1
    cam = bpy.data.objects.new("cam", cam_d)
    sc.collection.objects.link(cam)
    cam.location = (float(mn[0] + mx[0]) / 2, float(mn[1]) - 10.0, float(mn[2] + mx[2]) / 2)
    cam.rotation_euler = (1.5708, 0.0, 0.0)
    sc.camera = cam
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.color_type = 'TEXTURE'
    sc.display.shading.light = 'STUDIO'
    sc.render.resolution_x, sc.render.resolution_y = 640, 320
    sc.render.filepath = os.path.join(od, "view_side.png")
    bpy.ops.render.render(write_still=True)
    print("CARPREP", name, json.dumps(info))
json.dump(summary, open(os.path.join(OUT, "cars.json"), "w"), indent=1)
