"""Switches the two camo overlay materials to forward (per-pixel) lighting.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Import/camo_forward_lighting.py" -unattended

The camo layer is a see-through overlay. Lit through the translucency volume it only took the level's sun and sky, so
in the icon studio (its own lights, on their own channel) every camo came out black and in the menu it took the
sunset's orange. Per-pixel lighting takes every light that reaches the gun, channels respected. The generator
scripts (import_camos.py, create_gore_fx.py) set the same, so a rebuild keeps it.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

for path in ("/Game/ZS/Materials/M_ZS_CamoTex", "/Game/ZS/Materials/M_ZS_Camo"):
    mat = unreal.EditorAssetLibrary.load_asset(path)
    if not mat:
        zs.log("missing " + path)
        continue
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
    zs.log("forward-lit: " + path)
