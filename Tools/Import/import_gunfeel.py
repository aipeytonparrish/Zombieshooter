"""Import the gun echo set (SourceArt/Generated/GunEcho, Tools/Audio/gen_gun_echo.py) to /Game/ZS/Audio/GunEcho/ and
the survivor's breathing loop (SourceArt/Generated/Breathing, Tools/Audio/gen_breathing.py) to /Game/ZS/Audio/Breathing/
(our own audio, versioned). The echoes are one-shots picked by ZSGunAcoustics from the space around the shooter; the
breath loops under AZSPlayerCharacter's exertion."""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

total = 0
for folder, dest, loop in (("GunEcho", "/Game/ZS/Audio/GunEcho", False), ("Breathing", "/Game/ZS/Audio/Breathing", True)):
    src = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", folder)
    paths = zs.import_files(sorted(glob.glob(os.path.join(src, "*.wav"))), dest)
    for p in paths:
        sw = unreal.load_asset(p)
        if isinstance(sw, unreal.SoundWave):
            sw.set_editor_property("looping", loop)
            sw.set_editor_property("volume", 1.0)
            unreal.EditorAssetLibrary.save_loaded_asset(sw)
    total += len(paths)
zs.log("gunfeel: imported %d sounds" % total)
