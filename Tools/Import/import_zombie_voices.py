"""Import the synthesized zombie vocals (SourceArt/Generated/ZombieVoices, made by Tools/Audio/gen_zombie_voices.py) as
SoundWaves under /Game/ZS/Audio/ZombieVoices/ (our own audio, versioned)."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "ZombieVoices")
STINGS = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "RoundStings")
DEST = "/Game/ZS/Audio/ZombieVoices"

files = sorted(glob.glob(os.path.join(SRC, "*.wav")))
paths = zs.import_files(files, DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("zombie voices: imported %d sounds" % len(paths))

# The round-change ritual (Tools/Audio/gen_round_stings.py) goes beside them.
sting_paths = zs.import_files(sorted(glob.glob(os.path.join(STINGS, "*.wav"))), "/Game/ZS/Audio/Rounds")
zs.log("round stings: imported %d sounds" % len(sting_paths))
