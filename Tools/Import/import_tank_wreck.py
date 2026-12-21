"""Round 6: the knocked-out Tiger's pieces (Tools/Blender/tank_wreck.py) brought into the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_tank_wreck.py"
      imports Saved/Blender/TankWreck/SM_ZS_Tiger_HullWreck, _TrackThrown, _TurretOpen and _HatchLid .fbx into
      /Game/ZS_Imported/Meshy/Tanks (git-ignored: made from the owner's Meshy model), each with the Tiger's own material
      (/Game/ZS_Imported/Meshy/Props/MI_SM_ZS_Tiger), Nanite on. AZSWarTown::KnockedOutTank uses them when they are
      there (and the plain cut hull and turret when not). Logs "[r6map]" lines.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/TankWreck/"
DEST = "/Game/ZS_Imported/Meshy/Tanks"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[r6map] " + msg)


mi = unreal.load_asset("/Game/ZS_Imported/Meshy/Props/MI_SM_ZS_Tiger")
for name in ("SM_ZS_Tiger_HullWreck", "SM_ZS_Tiger_TrackThrown", "SM_ZS_Tiger_TurretOpen", "SM_ZS_Tiger_HatchLid"):
    fbx = SRC + name + ".fbx"
    if not os.path.exists(fbx):
        log("MISSING " + fbx)
        continue
    if eal.does_asset_exist(DEST + "/" + name):
        eal.delete_asset(DEST + "/" + name)
    objs = zs.import_files([fbx], DEST, zs.static_mesh_fbx_options())
    mesh = None
    for o in objs:
        a = eal.load_asset(o)
        if isinstance(a, unreal.StaticMesh):
            mesh = a
    if not mesh:
        log("FAILED " + name + " " + str(objs))
        continue
    if mesh.get_name() != name:
        eal.rename_asset(mesh.get_path_name().split(".")[0], DEST + "/" + name)
        mesh = eal.load_asset(DEST + "/" + name)
    for i in range(max(1, len(mesh.static_materials))):
        if mi:
            mesh.set_material(i, mi)
    s = mesh.get_editor_property("nanite_settings")
    s.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", s)
    eal.save_loaded_asset(mesh)
    log("%s: %s" % (name, zs.describe_mesh(mesh)))
log("done")
