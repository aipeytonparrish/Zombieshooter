"""Import the front-end menu art made by gen_menu_textures.py (run inside the editor).

  python -I Tools/Import/gen_menu_textures.py Saved/GeneratedFX
  (editor) Tools/Import/import_menu_textures.py
Textures land in /Game/ZS/Textures/UI as uncompressed UI textures (no mips), drawn by AZSHUD::DrawPauseMenu.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

TEX = "/Game/ZS/Textures/UI"
SRC = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", "Saved", "GeneratedFX"))

for name in ("T_ZS_MenuStroke", "T_ZS_MenuGrunge", "T_ZS_MenuSplatter"):
    png = os.path.join(SRC, name + ".png")
    if not os.path.exists(png):
        raise RuntimeError("missing %s - run gen_menu_textures.py first" % png)
    tex = zs.import_texture(png, TEX, "color")
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    # The stroke is drawn much smaller than its 1024x160 source (rows are ~55 px): mips keep it from shimmering.
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE if name == "T_ZS_MenuStroke"
                            else unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    # Only the grunge tiles; the others clamp so bilinear sampling can't pull a line in from the opposite edge.
    addr = unreal.TextureAddress.TA_WRAP if name == "T_ZS_MenuGrunge" else unreal.TextureAddress.TA_CLAMP
    tex.set_editor_property("address_x", addr)
    tex.set_editor_property("address_y", addr)
    zs.eal.save_loaded_asset(tex)
    unreal.log("imported " + name)
