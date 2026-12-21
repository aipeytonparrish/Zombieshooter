"""Import the Bionic 47 UI kit (the owner's pack) as UI textures for the HUD and menus (run inside the editor).

  UnrealEditor-Cmd <uproject> -run=pythonscript -script=Tools/Import/import_bionic47.py -unattended -nullrhi

Source: SourceArt/ThirdParty/Bionic47/Bionic 47/ (unpacked from the owner's zips). Textures land in
/Game/ZS_Imported/Bionic47 (git-ignored, pack-derived) as UI textures: TEXTUREGROUP_UI, UserInterface2D (uncompressed
BGRA), with simple mips so a 1024-wide plate drawn 300 px wide does not shimmer. Drawn by AZSHUD (UI/ZSB47.h names them).

Skipped on purpose:
- 05_Faction_Badges_and_WW2_Flags: real Second World War flags (Wikimedia, each with its own licence, and the Axis ones
  carry real Nazi-era symbols). None of that folder is imported.
- Layout_Previews: mock-ups of the pack's own screens, for reference only.
- The Allies_Blue and Axis_Red crosshair copies: the white set is tinted in code.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

DEST = "/Game/ZS_Imported/Bionic47"
ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "ThirdParty", "Bionic47", "Bionic 47"))
FOLDERS = [
    "02_Menu_UI copy/Backgrounds", "02_Menu_UI copy/Buttons", "02_Menu_UI copy/Controls", "02_Menu_UI copy/Icons",
    "02_Menu_UI copy/Logo", "02_Menu_UI copy/Panels",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/Banners",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/Crosshairs/White",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/Factions",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/RPG",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/Stats",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/WarMap",
    "03_UI_Expansion_RPG_Factions_WarMap_Crosshairs copy/Numbers",
    "04_HUD_Minimap_Compass copy/Compass", "04_HUD_Minimap_Compass copy/Minimap",
]
# The compass tape wraps round (0..360 degrees side to side); everything else clamps.
WRAP = {"T_B47_Compass_Tape_360"}

done = 0
for folder in FOLDERS:
    src = os.path.join(ROOT, folder)
    if not os.path.isdir(src):
        unreal.log_warning("Bionic47: no folder " + src)
        continue
    for f in sorted(os.listdir(src)):
        if not f.lower().endswith(".png") or not f.startswith("T_B47_"):
            continue
        name = f[:-4]
        if folder.endswith("Numbers") and "_Num_" in name:
            continue   # (digits are drawn with the fonts)
        tex = zs.import_texture(os.path.join(src, f), DEST, "color")
        if not tex:
            continue
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        addr = unreal.TextureAddress.TA_WRAP if name in WRAP else unreal.TextureAddress.TA_CLAMP
        tex.set_editor_property("address_x", addr)
        tex.set_editor_property("address_y", addr)
        zs.eal.save_loaded_asset(tex)
        done += 1
        unreal.log("Bionic47: imported %s (%dx%d)" % (name, tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
unreal.log("Bionic47: %d textures in %s" % (done, DEST))
