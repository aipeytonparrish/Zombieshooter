"""Import the generated announcer lines (SourceArt/Generated/Announcer, made by Tools/Audio) as SoundWaves under
/Game/ZS/Audio/Announcer/ (our own audio, versioned)."""
import glob
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Announcer")
DEST = "/Game/ZS/Audio/Announcer"

files = sorted(glob.glob(os.path.join(SRC, "*.wav")))
paths = zs.import_files(files, DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("announcer: imported %d lines" % len(paths))
