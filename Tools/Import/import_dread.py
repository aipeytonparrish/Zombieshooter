"""Import the dread set (SourceArt/Generated/Dread, made by Tools/Audio/gen_dread.py) as SoundWaves under
/Game/ZS/Audio/Dread/ (our own audio, versioned): the drone loops, the breaths and runner stings are one-shots.
AZSPlayerCharacter plays them from UZSPackSubsystem's read of what is hunting you."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Dread")
DEST = "/Game/ZS/Audio/Dread"

paths = zs.import_files(sorted(glob.glob(os.path.join(SRC, "*.wav"))), DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("looping", "drone" in p)
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("dread: imported %d sounds" % len(paths))
