"""Round 5 (gunplay): the 1947 guns that take one of the owner's Meshy scopes as a part of its own, with their moulded-in
sight cut off (Tools/Blender/optic_mount_prep.py -- cut, which writes Saved/Blender/Meshy/SM_ZS_<Gun>_Bare/).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_optic_mounts.py" -unattended -nullrhi

  Each becomes /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_BodyBare, wearing the gun body's own material
  instance (MI_SM_ZS_<Gun>, the clean colour), Nanite on like the body. The scopes themselves are the existing
  /Game/ZS_Imported/Meshy/Props/SM_ZS_US4x, SM_ZS_DE4x, SM_ZS_US2x, SM_ZS_DE2x (Tools/Import/import_meshy.py); the game
  mounts them (ZSWeapon_Collection.cpp, zs.Optic.Mount). Derived from the owner's models: git-ignored with the rest of
  /Game/ZS_Imported.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Meshy"
eal = unreal.EditorAssetLibrary
GUNS = ["G41B", "G41", "Garand"]


def log(msg):
    unreal.log("[ZSImport] optic mounts: " + msg)


for gun in GUNS:
    fbx = "%s/SM_ZS_%s_Bare/SM_ZS_%s_Bare.fbx" % (SRC, gun, gun)
    if not os.path.exists(fbx):
        log("no " + fbx)
        continue
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun
    target = dest + "/SM_%s_BodyBare" % gun
    body = eal.load_asset(dest + "/SM_%s_Body" % gun)
    objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + gun)
        continue
    path = mesh.get_path_name().split(".")[0]
    if path != target:
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(path, target)
        mesh = eal.load_asset(target)
    if body:
        mesh.set_material(0, body.get_material(0))
    s = mesh.get_editor_property("nanite_settings")
    s.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", s)
    eal.save_loaded_asset(mesh)
    log("%s -> %s: %s, material %s" % (gun, target, zs.describe_mesh(mesh), body.get_material(0).get_name() if body else None))
log("done")
