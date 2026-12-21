"""The KitBash3D WWII kit's flag atlas with its German emblems taken off (Tools/Blender/clean_kb_flags.py), brought in
under /Game/ZS_Imported (git-ignored: made from the pack) - the pack itself is never changed. The war town
(AZSWarTown::CleanFlags) puts it on the kit's flags and banners in place of the pack's own atlas.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_kb_flags.py"
      imports Saved/Blender/KB3D/KB3D_WWT_AtlasFlags_basecolor_Clean.png (and the sniper tower's banners,
      KB3D_WWT_UniqueFlagsSniper_basecolor_Clean.png, as T_ZS_KB3D_UniqueFlagsSniper_Clean) as
      /Game/ZS_Imported/KB3D/T_ZS_KB3D_AtlasFlags_Clean, with the pack texture's own settings (sRGB, compression), and
      logs the texture parameters of the kit's flag materials.
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
DEST = "/Game/ZS_Imported/KB3D"
for kit, name in [("AtlasFlags", "T_ZS_KB3D_AtlasFlags_Clean"), ("UniqueFlagsSniper", "T_ZS_KB3D_UniqueFlagsSniper_Clean")]:
    task = unreal.AssetImportTask()
    task.filename = ROOT + "/Saved/Blender/KB3D/KB3D_WWT_%s_basecolor_Clean.png" % kit
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.load_asset(DEST + "/" + name)
    orig = unreal.load_asset("/Game/worldwartwo/Textures/KB3D_WWT_%s_basecolor" % kit)
    if tex and orig:
        tex.set_editor_property("srgb", orig.get_editor_property("srgb"))
        tex.set_editor_property("compression_settings", orig.get_editor_property("compression_settings"))
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
    unreal.log("ZSFlags: imported %s (%s)" % (DEST + "/" + name, "ok" if tex else "FAILED"))

mel = unreal.MaterialEditingLibrary
for path in ["/Game/worldwartwo/Materials/KB3D_WWT_AtlasFlags", "/Game/worldwartwo/Materials/KB3D_WWT_UniqueFlagsSniper"]:
    m = unreal.load_asset(path)
    if not m:
        unreal.log("ZSFlags: no " + path)
        continue
    names = mel.get_texture_parameter_names(m) if isinstance(m, unreal.Material) else []
    if isinstance(m, unreal.MaterialInstance):
        names = [str(p.parameter_info.name) for p in m.get_editor_property("texture_parameter_values")]
        parent = m.get_editor_property("parent")
        unreal.log("ZSFlags: %s is an instance of %s" % (path, parent.get_path_name() if parent else None))
    for n in names:
        v = mel.get_material_instance_texture_parameter_value(m, n) if isinstance(m, unreal.MaterialInstance) else None
        unreal.log("ZSFlags: %s param %s = %s" % (path, n, v.get_path_name() if v else None))
