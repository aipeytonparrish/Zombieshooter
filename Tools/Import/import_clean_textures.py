"""Colour textures with WWII German markings painted out (Tools/Blender/paint_out_marks.py) put in place of the ones
their materials use - no Nazi-era symbol anywhere in the game.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_clean_textures.py"
      imports each Saved/Blender/Meshy/<mesh>/<mesh>_BaseColor_Clean.png (and _Normal_Clean.png) below over its texture (git-ignored: made from
      the owner's Meshy models), keeping the name so the material keeps pointing at it:
        the Tiger - the crosses on its hull and turret;
        the Gewehr 41, the captured Gewehr 41, the MG 42 and the MP 40 - the eagle stamps on their receivers;
        the heavy soldier, the 2x and 4x scopes, the drone and the rocket launcher - crosses, eagles, swastika wreaths;
        and the hero - gloves (Tools/Blender/paint_gloves.py).
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
CLEAN = [
    ("SM_ZS_Tiger", "/Game/ZS_Imported/Meshy/Props"),
    ("SM_ZS_G41", "/Game/ZS_Imported/Weapons/Collection/G41"),
    ("SM_ZS_G41B", "/Game/ZS_Imported/Weapons/Collection/G41B"),
    ("SM_ZS_MG42", "/Game/ZS_Imported/Weapons/Collection/MG42"),
    # (the MP 40: an eagle proof stamp on each side of its receiver, missed until a review on 20 Dec)
    ("SM_ZS_MP40", "/Game/ZS_Imported/Weapons/Collection/MP40"),
    # (20 Dec, a scan of every German model's texture: the heavy soldier's Balkenkreuze and eagle; the two German
    # scopes' (2x and 4x) Reich eagles over the swastika wreath; the drone's Balkenkreuze and Iron Crosses; the rocket launcher's
    # cross, its eagle over the swastika wreath and the eagle stamps on its plates)
    ("SK_ZS_DE_Heavy", "/Game/ZS_Imported/Meshy/SK_ZS_DE_Heavy"),
    ("SM_ZS_DE2x", "/Game/ZS_Imported/Meshy/Props"),
    ("SM_ZS_DE4x", "/Game/ZS_Imported/Meshy/Props"),
    ("SM_ZS_DEDrone", "/Game/ZS_Imported/Meshy/Props"),
    ("SM_ZS_DERocket", "/Game/ZS_Imported/Weapons/Collection/DERocket"),
    # (not a marking: gloves painted over the hero's bare hands, Tools/Blender/paint_gloves.py - they read near-white
    # in every close-up of a gun)
    ("SK_ZS_Hero", "/Game/ZS_Imported/Meshy/SK_ZS_Hero"),
]
eal = unreal.EditorAssetLibrary
# (The normal maps too: the stamps are engraved, and with the colour painted out the eagles still showed in relief.)
JOBS = [(mesh, dest, kind) for mesh, dest in CLEAN for kind in ("BaseColor", "Normal")]
for mesh, dest, kind in JOBS:
    src = "%s/Saved/Blender/Meshy/%s/%s_%s_Clean.png" % (ROOT, mesh, mesh, kind)
    name = mesh + "_" + kind
    if not os.path.exists(src):
        if kind == "BaseColor":
            unreal.log_warning("ZSImport: no clean colour for " + mesh)
        continue
    old = unreal.load_asset(dest + "/" + name)
    keep = {}
    if old:
        for prop in ("srgb", "compression_settings", "lod_group", "mip_gen_settings", "flip_green_channel"):
            keep[prop] = old.get_editor_property(prop)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", src)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.load_asset(dest + "/" + name)
    if not tex:
        unreal.log_error("ZSImport: clean %s import FAILED for %s" % (kind, mesh))
        continue
    for prop, value in keep.items():
        tex.set_editor_property(prop, value)
    eal.save_loaded_asset(tex)
    unreal.log("ZSImport: clean %s %s (%dx%d)" % (kind, tex.get_path_name(), tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
