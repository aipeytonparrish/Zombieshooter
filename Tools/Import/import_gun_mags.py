"""Round 7 (first person): the 1947 guns' magazines as parts of their own (Tools/Blender/gun_mag_prep.py -- build).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_gun_mags.py" -unattended -nullrhi

  /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_NM   the body with its magazine cut off (not the Garand: its clip goes in whole)
  /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_Mag  the magazine (the Garand: a clip of eight)
  Both wear the gun's own material. Only the hero's own first-person gun uses them (AZSWeaponBase::BuildVisuals).
  Derived from the owner's models: git-ignored with the rest of /Game/ZS_Imported.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
MAGS = ROOT + "/Saved/Blender/Mags"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[ZSImport] magazines: " + msg)


def import_as(fbx, dest, target_name):
    target = dest + "/" + target_name
    objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + fbx)
        return None
    path = mesh.get_path_name().split(".")[0]
    if path != target:
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(path, target)
        mesh = eal.load_asset(target)
    return mesh


for gun in ("Garand", "G41", "G41B", "Thompson", "BAR", "MP40", "MG42"):
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun
    whole = eal.load_asset(dest + "/SM_%s_Body" % gun)
    for part in ("NM", "Mag"):
        fbx = "%s/SM_ZS_%s_%s.fbx" % (MAGS, gun, part)
        if not os.path.exists(fbx):
            continue
        mesh = import_as(fbx, dest, "SM_%s_%s" % (gun, part))
        if not mesh:
            continue
        if whole:
            for slot in range(len(mesh.static_materials)):
                mesh.set_material(slot, whole.get_material(0))
        s = mesh.get_editor_property("nanite_settings")
        s.set_editor_property("enabled", part == "NM" or gun != "Garand")
        mesh.set_editor_property("nanite_settings", s)
        eal.save_loaded_asset(mesh)
        b = mesh.get_bounding_box()
        log("%s %s: %s, box %s .. %s" % (gun, part, zs.describe_mesh(mesh), b.min, b.max))
log("done")
