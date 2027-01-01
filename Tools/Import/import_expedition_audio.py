"""Import the expedition sounds (SourceArt/Generated/Expedition, made by Tools/Audio/gen_expedition_audio.py) under
/Game/ZS/Audio/Expedition/ (our own audio, versioned). The helicopter and the truck's engine loop.
  ZS_ONLY=TruckEngine imports just the ones with that in the name."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Expedition")
DEST = "/Game/ZS/Audio/Expedition"

paths = zs.import_files([w for w in sorted(glob.glob(os.path.join(SRC, "*.wav"))) if os.environ.get("ZS_ONLY", "") in w], DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("looping", "Helicopter" in p or "Engine" in p or "Loop" in p)
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("expedition audio: imported %d sounds: %s" % (len(paths), paths))
