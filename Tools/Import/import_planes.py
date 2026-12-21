"""The air war's fighters (ZSWarAir.cpp): the owner's Meshy German fighter, its markings painted out, brought into the editor.

  1. Tools/Blender/clean_plane_marks.py paints every cross, swastika, eagle and emblem out of the German fighter's
     colour, normal, roughness and metal maps (Saved/Blender/MeshyIn/PlaneDEClean/, with spots.json and plan.json).
  2. Tools/Blender/prep_meshy_gun.py -- --in Saved/Blender/MeshyIn/PlaneDEClean/PlaneDE.fbx --name SM_ZS_PlaneDE
     --length 1100 --tris 150000 --bake 1 --axis x   (nose along +Y, like the US fighter)
  3. UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_planes.py" -unattended -nullrhi
     imports Saved/Blender/Meshy/SM_ZS_PlaneDE/ into /Game/ZS_Imported/Meshy/Planes (git-ignored: made from the owner's
     Meshy model): the mesh (Nanite on) and MI_SM_ZS_PlaneDE, an instance of /Game/ZS/Materials/M_ZS_MeshyPBR with its
     red parts glowing. The US fighter is the one already in /Game/ZS_Imported/Meshy/Props (import_meshy.py SM_ZS_PlaneUS).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Meshy/"
DEST = "/Game/ZS_Imported/Meshy/Planes"
MAT = "/Game/ZS/Materials/M_ZS_MeshyPBR"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
LOG = open(SRC + "import_planes_log.txt", "w")
RED = ((1.0, -0.65, -0.65), 0.42, 7.0)
PLANES = {"SM_ZS_PlaneDE": RED}


def log(msg):
    unreal.log("ZSImport: " + msg)
    LOG.write(msg + "\n")
    LOG.flush()


def tex(path, kind):
    if not os.path.exists(path):
        log("missing " + path)
        return None
    t = zs.import_texture(path, DEST, kind)
    if t and kind == "normal":
        t.set_editor_property("flip_green_channel", False)
        eal.save_loaded_asset(t)
    return t


master = unreal.load_asset(MAT)
if not master:
    log("FAILED: " + MAT + " is missing (run import_meshy.py material first)")
for name, glow in PLANES.items():
    src = SRC + name + "/"
    fbx = src + name + ".fbx"
    if not os.path.exists(fbx):
        log("MISSING " + fbx)
        continue
    texs = {"BaseColor": tex(src + name + "_BaseColor.png", "color"), "Normal": tex(src + name + "_Normal.png", "normal"),
            "Roughness": tex(src + name + "_Roughness.png", "mask"), "Metallic": tex(src + name + "_Metallic.png", "mask"),
            "AO": tex(src + name + "_AO.png", "mask")}
    mi_path = DEST + "/MI_" + name
    if eal.does_asset_exist(mi_path):
        eal.delete_asset(mi_path)
    mi = zs.asset_tools.create_asset("MI_" + name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if master:
        mel.set_material_instance_parent(mi, master)
    for k, t in texs.items():
        if t:
            mel.set_material_instance_texture_parameter_value(mi, k, t)
    key, thr, strength = glow
    mel.set_material_instance_vector_parameter_value(mi, "GlowKey", unreal.LinearColor(*key, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "GlowThreshold", thr)
    mel.set_material_instance_scalar_parameter_value(mi, "GlowStrength", strength)
    eal.save_loaded_asset(mi)
    if eal.does_asset_exist(DEST + "/" + name):
        eal.delete_asset(DEST + "/" + name)
    objs = zs.import_files([fbx], DEST, zs.static_mesh_fbx_options())
    mesh = None
    for o in objs:
        a = eal.load_asset(o)
        if isinstance(a, unreal.StaticMesh):
            mesh = a
    if not mesh:
        log("FAILED " + name + " " + str(objs))
        continue
    if mesh.get_name() != name:
        eal.rename_asset(mesh.get_path_name().split(".")[0], DEST + "/" + name)
        mesh = eal.load_asset(DEST + "/" + name)
    for i in range(max(1, len(mesh.static_materials))):
        mesh.set_material(i, mi)
    s = mesh.get_editor_property("nanite_settings")
    s.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", s)
    eal.save_loaded_asset(mesh)
    log("%s: %s" % (name, zs.describe_mesh(mesh)))
log("done")
LOG.close()
