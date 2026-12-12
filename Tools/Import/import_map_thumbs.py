"""Import the map-table thumbnails: PNGs named T_Map_<LevelId>.png (16:9, e.g. 1024x576) from the folder in the
ZS_THUMBS_DIR environment variable into /Game/ZS/UI/Thumbs (ours, versioned). They are in-game screenshots of each
map taken with the ZSThumb console command (no HUD, no arms or gun). Re-run after re-shooting.
"""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

DEST = "/Game/ZS/UI/Thumbs"
src = os.environ.get("ZS_THUMBS_DIR", "")
files = sorted(glob.glob(os.path.join(src, "T_Map_*.png"))) if src else []
if not files:
    zs.log("no T_Map_*.png in ZS_THUMBS_DIR=%r" % src)
for f in files:
    zs.import_files([f], DEST)
    name = os.path.splitext(os.path.basename(f))[0]
    tex = unreal.load_asset("%s/%s" % (DEST, name))
    if not tex:
        zs.log("import failed: " + f)
        continue
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("srgb", True)
    zs.eal.save_asset(tex.get_path_name())
    zs.log("thumbnail " + name)
