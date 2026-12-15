"""Import the open world's far-off happenings (SourceArt/Generated/Distant, made by Tools/Audio/gen_distant_events.py)
as one-shot SoundWaves under /Game/ZS/Audio/Distant/ (our own audio, versioned), played by AZSCityLife. Also lets
M_ZS_Paint draw on instanced meshes (the city life's crows and litter)."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Distant")
DEST = "/Game/ZS/Audio/Distant"

paths = zs.import_files(sorted(glob.glob(os.path.join(SRC, "*.wav"))), DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("looping", False)
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("distant events: imported %d sounds" % len(paths))

paint = unreal.load_asset("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint")
if paint:
    paint.set_editor_property("used_with_instanced_static_meshes", True)
    paint.set_editor_property("used_with_nanite", True)
    unreal.MaterialEditingLibrary.recompile_material(paint)
    zs.eal.save_loaded_asset(paint, False)
    zs.log("M_ZS_Paint: instanced + Nanite usage")
