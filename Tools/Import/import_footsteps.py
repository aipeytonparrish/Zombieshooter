"""Import the footstep set (SourceArt/Generated/Footsteps, made by Tools/Audio/gen_footsteps.py) as one-shot SoundWaves
under /Game/ZS/Audio/Footsteps/ (our own audio, versioned). The survivor's boots (AZSPlayerCharacter::PlayFootstep)
and the infected's feet (AZSZombieBase::TickFootsteps) pick from them by surface and pace."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Footsteps")
DEST = "/Game/ZS/Audio/Footsteps"

paths = zs.import_files(sorted(glob.glob(os.path.join(SRC, "*.wav"))), DEST)
for p in paths:
    sw = unreal.load_asset(p)
    if isinstance(sw, unreal.SoundWave):
        sw.set_editor_property("looping", False)
        sw.set_editor_property("volume", 1.0)
        unreal.EditorAssetLibrary.save_loaded_asset(sw)
zs.log("footsteps: imported %d sounds" % len(paths))
