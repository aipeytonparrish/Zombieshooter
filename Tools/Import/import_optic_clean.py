"""Round 5 (gunplay): the Reich scopes' colour and normal maps again, now that their eyepieces face the eye.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_optic_clean.py"

Imports Saved/Blender/Meshy/SM_ZS_DE4x (and DE2x)/<mesh>_BaseColor_Clean.png and _Normal_Clean.png, made by
`Tools/Blender/optic_mount_prep.py -- clean`, over the textures the scopes' materials use (same names, their settings
kept): the relief of round 4's painted-out stamps flattened in the normal map (an eagle over a wreath still showed
embossed on the DE 4x's eyepiece ring), and the eyepiece's rear face plain steel. Logs "[ZSImport] optic clean: ...".
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
DEST = "/Game/ZS_Imported/Meshy/Props"
eal = unreal.EditorAssetLibrary
for mesh in ("SM_ZS_DE4x", "SM_ZS_DE2x"):
    for kind in ("BaseColor", "Normal"):
        src = "%s/Saved/Blender/Meshy/%s/%s_%s_Clean.png" % (ROOT, mesh, mesh, kind)
        name = mesh + "_" + kind
        if not os.path.exists(src):
            unreal.log_warning("[ZSImport] optic clean: no %s" % src)
            continue
        old = unreal.load_asset(DEST + "/" + name)
        keep = {}
        if old:
            for prop in ("srgb", "compression_settings", "lod_group", "mip_gen_settings", "flip_green_channel"):
                keep[prop] = old.get_editor_property(prop)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", src)
        task.set_editor_property("destination_path", DEST)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        tex = unreal.load_asset(DEST + "/" + name)
        if not tex:
            unreal.log_error("[ZSImport] optic clean: %s import FAILED" % name)
            continue
        for prop, value in keep.items():
            tex.set_editor_property(prop, value)
        eal.save_loaded_asset(tex)
        unreal.log("[ZSImport] optic clean: %s (%dx%d) kept %s" % (tex.get_path_name(), tex.blueprint_get_size_x(), tex.blueprint_get_size_y(),
                                                               ", ".join("%s=%s" % (k, v) for k, v in keep.items())))
unreal.log("[ZSImport] optic clean: done")
