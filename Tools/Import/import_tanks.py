"""The Tiger and the Sherman cut into hull and turret (Tools/Blender/split_tanks.py) brought into the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_tanks.py"
      imports Saved/Blender/Meshy/Tanks/SM_ZS_<Tank>_Hull.fbx and _Turret.fbx into /Game/ZS_Imported/Meshy/Tanks
      (git-ignored: made from the owner's Meshy models), each with its tank's own material from the first import
      (/Game/ZS_Imported/Meshy/Props/MI_SM_ZS_<Tank>), Nanite on. Logs each mesh's bounds.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Meshy/Tanks/"
DEST = "/Game/ZS_Imported/Meshy/Tanks"
eal = unreal.EditorAssetLibrary
LOG = open(SRC + "import_log.txt", "w")


def log(msg):
    unreal.log("ZSImport: " + msg)
    LOG.write(msg + "\n")
    LOG.flush()


for tank in ("SM_ZS_Tiger", "SM_ZS_Sherman"):
    mi = unreal.load_asset("/Game/ZS_Imported/Meshy/Props/MI_" + tank)
    for part in ("Hull", "Turret"):
        name = tank + "_" + part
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
LOG.close()
