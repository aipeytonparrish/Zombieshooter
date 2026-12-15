"""Import the synthesized reload handling sounds (SourceArt/Generated/Weapons, made by
Tools/Audio/gen_weapon_handling.py) as SoundWaves under /Game/ZS/Audio/Weapons/ (our own audio, versioned)."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Weapons")
paths = zs.import_files(sorted(glob.glob(os.path.join(SRC, "*.wav"))), "/Game/ZS/Audio/Weapons")
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("looping", False)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("weapon handling sounds: imported %d: %s" % (len(paths), paths))
