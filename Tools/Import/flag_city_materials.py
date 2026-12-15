"""Usage flags for the kits the maps draw instanced or as Nanite (in game a material without the right flag falls back
to the engine's grey grid): PostApocalypticPack, RoadPack01 and the New York kitbash props for instanced meshes, the
industrial kit (stash houses, the exfil roof, the compound) for instanced meshes and Nanite, and the imported props
(the checkpoints' sandbags and ammo boxes) for instanced meshes. The same flags the editor
sets on its own when a piece is placed by hand; only /Game/ base materials are touched.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=Tools/Import/flag_city_materials.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402


def meshes(folder):
    out = []
    for p in zs.eal.list_assets(folder, recursive=True, include_folder=False):
        if p.split(".")[-1].startswith("SM_") or "/SM_" in p:
            a = zs.eal.load_asset(p)
            if isinstance(a, unreal.StaticMesh):
                out.append(a)
    return out


total = 0
for folder, nanite in (("/Game/PostApocalypticPack/Models", False), ("/Game/RoadPack01/Meshes", False),
                       ("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Assets", False), ("/Game/IndustrialKit", True),
                       ("/Game/ZS_Imported/Props", False)):   # the checkpoints' sandbags and ammo boxes
    if not zs.eal.does_directory_exist(folder):
        continue
    ms = meshes(folder)
    n = zs.flag_for_instancing(ms, also_nanite=nanite, force_save=nanite)
    total += n
    zs.log("flags: %s - %d meshes, %d materials changed" % (folder, len(ms), n))
zs.log("flags: %d materials changed" % total)
