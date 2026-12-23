"""Scans the whole project once and leaves the engine's own list of its assets on disk (Intermediate/, never committed).

The game is played with the editor's -game mode, which reads that list but never writes it: without it every start reads
the headers of all 50,000 content files again (16 s on this PC). A full editor scan writes it, and a file that changed
since is read afresh, so an old list is slower, never wrong. Run it again after a big import:

  UnrealEditor-Cmd.exe Zombieshooter.uproject -ExecutePythonScript=<a copy of this file, no spaces in its path> -unattended -nullrhi -nosplash -ZSNoSave

(The full editor, not -run=pythonscript: that one scans too but never writes the list.)
"""
import glob
import os
import time

import unreal

began = time.time()
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
registry.wait_for_completion()
# (The list is written by the scan's own thread once it is done, in pieces: wait for them, or the program closes first.)
pattern = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_intermediate_dir()), "CachedAssetRegistry", "CachedAssetRegistry_*.ref")
while not any(os.path.getmtime(f) >= began for f in glob.glob(pattern)) and time.time() - began < 60.0:
    time.sleep(0.5)
time.sleep(3.0)
count = len(registry.get_assets_by_path("/Game", recursive=True))
folder = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_intermediate_dir())
files = [f for f in glob.glob(os.path.join(folder, "**", "CachedAssetRegistry*"), recursive=True) if os.path.isfile(f)]
unreal.log("[asset list] %d assets under /Game in %.1f s; %d list files, %.0f MB" % (
    count, time.time() - began, len(files), sum(os.path.getsize(f) for f in files) / 1048576.0))
