"""Imports the menu pictures shot by the icon studio (ZSCaptureIcons, AZSIconStudio).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_icons.py" -unattended

Saved/Icons/<Kind>/<Id>.png -> /Game/ZS/UI/Icons/<Kind>/T_Icon_<Id> (UI textures with alpha, BC7, mipmapped so small
tiles stay smooth; never streamed - the menus draw them whole).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "Saved", "Icons")
DEST = "/Game/ZS/UI/Icons"


def main():
    eal = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not os.path.isdir(SRC):
        zs.log("no pictures in " + SRC)
        return
    count = 0
    for kind in sorted(os.listdir(SRC)):
        folder = os.path.join(SRC, kind)
        if not os.path.isdir(folder):
            continue
        tasks = []
        for f in sorted(os.listdir(folder)):
            if not f.lower().endswith(".png"):
                continue
            t = unreal.AssetImportTask()
            t.filename = os.path.join(folder, f)
            t.destination_path = DEST + "/" + kind
            t.destination_name = "T_Icon_" + os.path.splitext(f)[0]
            t.automated = True
            t.replace_existing = True
            t.save = False
            tasks.append(t)
        if not tasks:
            continue
        tools.import_asset_tasks(tasks)
        for t in tasks:
            for path in t.imported_object_paths:
                tex = eal.load_asset(path)
                if not tex:
                    continue
                tex.set_editor_property("srgb", True)
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
                tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
                tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
                tex.set_editor_property("never_stream", True)
                tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
                tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
                eal.save_loaded_asset(tex)
                count += 1
        zs.log("%s: %d pictures" % (kind, len(tasks)))
    zs.log("imported %d pictures" % count)


main()
