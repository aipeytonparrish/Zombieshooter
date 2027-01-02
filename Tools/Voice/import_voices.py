# Run by Tools/Voice/import.sh: every wav of SourceArt/ThirdParty/Voice/game -> /Game/ZS_Voice (not in git: see .gitignore), on the engine's own Voice class.
import glob, os, unreal
root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()); lib = unreal.EditorAssetLibrary
files = sorted(glob.glob(os.path.join(root, "SourceArt/ThirdParty/Voice/game/*.wav"))) ; fx = sorted(glob.glob(os.path.join(root, "SourceArt/ThirdParty/Voice/fx/*.wav")))
voice = unreal.load_asset("/Engine/EngineSounds/Voice"); tasks = []
for f, to in [(f, "/Game/ZS_Voice") for f in files] + [(f, "/Game/ZS_Voice/FX") for f in fx]:
    name = os.path.splitext(os.path.basename(f))[0]; full = f"{to}/{name}"; disk = os.path.join(root, "Content", to[6:], name + ".uasset")
    if os.path.exists(disk) and os.path.getmtime(disk) > os.path.getmtime(f): continue
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = to; t.destination_name = name; t.automated = True; t.replace_existing = True; t.save = False; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks); n = 0
for t in tasks:
    a = unreal.load_asset(f"{t.destination_path}/{t.destination_name}")
    if not a: unreal.log_error(f"VOICE not imported: {t.destination_name}"); continue
    if t.destination_path == "/Game/ZS_Voice": a.set_editor_property("sound_class_object", voice)
    if "Music" in t.destination_name: a.set_editor_property("sound_class_object", unreal.load_asset("/Engine/EngineSounds/Music"))
    if t.destination_name.endswith("Loop") or t.destination_name in ("ZS_CityCarEngine", "ZS_Helicopter", "ZS_TruckEngine"): a.set_editor_property("looping", True)
    lib.save_loaded_asset(a, False); n += 1
open(os.path.join(root, "Saved/voice_import.txt"), "w").write(f"{n} of {len(tasks)} new recordings in, {len(files) + len(fx)} in all\n")
