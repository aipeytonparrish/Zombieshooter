"""The Bionic 47 pack's ten 1940s cars (the owner's pack) brought in as static props for the 1947 town.

  1. blender -b --factory-startup --python Tools/Blender/prep_bionic_cars.py   (FBX + maps in Saved/Blender/Bionic47Cars)
  2. UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_bionic_cars.py"

Each car lands in /Game/ZS_Imported/Bionic47/Cars/<Name>/ (git-ignored, pack-derived) as SM_B47_Car_<Name> wearing
MI_SM_B47_Car_<Name> of our M_ZS_MeshyPBR (its Tint burns a wreck dark), Nanite on (70k-200k triangles each), a box
for collision. Real size (the pack's metres become centimetres), the wheels on 0, the length along X (the front is
at -X for most: Saved/Blender/Bionic47Cars/cars.json says which). No national markings on any of them.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Bionic47Cars"
DEST = "/Game/ZS_Imported/Bionic47/Cars"
MAT = "/Game/ZS/Materials/M_ZS_MeshyPBR"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
sml = unreal.EditorStaticMeshLibrary   # (the subsystem is not there in a commandlet)
LOG = open(SRC + "/import_log.txt", "w")


def log(msg):
    unreal.log("[cars] " + msg)
    LOG.write(msg + "\n")
    LOG.flush()


def tex(path, dest, kind):
    if not os.path.exists(path):
        return None
    t = zs.import_texture(path, dest, kind)
    if t and kind == "normal":
        t.set_editor_property("flip_green_channel", False)   # (glTF's normal maps are OpenGL's, like Meshy's)
        eal.save_loaded_asset(t)
    return t


master = unreal.load_asset(MAT)
for name in sorted(os.listdir(SRC)):
    src = SRC + "/" + name + "/"
    if not name.startswith("SM_B47_Car_") or not os.path.exists(src + name + ".fbx"):
        continue
    dest = DEST + "/" + name[len("SM_B47_Car_"):]
    texs = {"BaseColor": tex(src + name + "_BaseColor.png", dest, "color"),
            "Normal": tex(src + name + "_Normal.png", dest, "normal"),
            "Roughness": tex(src + name + "_Roughness.png", dest, "mask"),
            "Metallic": tex(src + name + "_Metallic.png", dest, "mask")}
    mpath = dest + "/MI_" + name
    if eal.does_asset_exist(mpath):
        eal.delete_asset(mpath)
    mi = zs.asset_tools.create_asset("MI_" + name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    for k, t in texs.items():
        if t:
            mel.set_material_instance_texture_parameter_value(mi, k, t)
    eal.save_loaded_asset(mi)
    objs = zs.import_files([src + name + ".fbx"], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + name)
        continue
    mesh.set_material(0, mi)
    s = mesh.get_editor_property("nanite_settings")
    s.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", s)
    sml.remove_collisions_with_notification(mesh, False)
    sml.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
    eal.save_loaded_asset(mesh)
    log("%s: %s" % (name, zs.describe_mesh(mesh)))
log("done")
LOG.close()
