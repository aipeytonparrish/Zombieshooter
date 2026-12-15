"""Imports the original camo patterns made by Tools/Art/gen_camos.py.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_gen_camos.py" -unattended

SourceArt/Generated/Camo/T_ZS_Camo_<Name>.png -> /Game/ZS/Textures/Camo/T_ZS_Camo_<Name> (our own art: committed).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Camo")
DEST = "/Game/ZS/Textures/Camo"


def main():
    eal = unreal.EditorAssetLibrary
    for f in sorted(os.listdir(SRC)):
        if not f.lower().endswith(".png"):
            continue
        tex = zs.import_texture(os.path.join(SRC, f), DEST, "color")
        if tex:
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
            eal.save_loaded_asset(tex)
            zs.log("camo " + f)


main()
