"""Every body in the game against the body standard (Docs/BodyStandard.md): the assets' half of the check.

  sh Tools/Body/check_bodies.sh            (every body and everything worn on one)

A body passes when its first bone is `root`, at the origin, unturned and at scale 1, `pelvis` hangs from it, and the bones the
code and the clips use are all there under their right parents. Writes Saved/BodyCheck/assets.json and says what is wrong, by name.
"""
import json
import os
import sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from body_standard import judge

OUT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + "BodyCheck/"
WHERE = ["/Game/ZS_Imported/Seal", "/Game/ZS_Imported/Meshy", "/Game/ZS_Imported/Characters"]
REG = unreal.AssetRegistryHelpers.get_asset_registry(); REG.search_all_assets(True)
rows = []; people = 0
for w in WHERE:
    for a in REG.get_assets_by_path(w, True):
        if str(a.asset_class_path.asset_name) != "SkeletalMesh": continue
        path = str(a.package_name); mesh = unreal.load_asset(path); bad, info = judge(mesh)
        if bad is None: continue
        people += 1; rows.append(dict(path=path, bad=bad, **info))
os.makedirs(OUT, exist_ok=True); json.dump(rows, open(OUT + "assets.json", "w"), indent=1)
wrong = [r for r in rows if r["bad"]]
with open(OUT + "assets.txt", "w", encoding="utf-8") as f:
    f.write("BODY ASSETS %d checked, %d wrong\n" % (people, len(wrong)))
    for r in wrong: f.write("WRONG %s: %s\n" % (r["path"], "; ".join(r["bad"])))
    f.write("BODY ASSETS %s\n" % ("FAIL" if wrong else "PASS"))
