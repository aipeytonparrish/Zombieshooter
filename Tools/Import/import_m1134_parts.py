"""Import the owner's M1134 armoured vehicle again, this time as separate parts (hull, turret, fittings, and its eight
wheels each on its own), to /Game/ZS_Imported/Props/M1134/Parts: the mission's vehicle ("Mule") is built from them
in code and turns its wheels as it drives (AZSRaidTruck). Every part keeps the scene's own placement (vertices in
the model's space), so all of them placed at one origin make the whole vehicle; each wheel is spun about the middle
of its own bounds. Materials are the ones import_m1134.py made (MI_M1134_Body / _Equipments / _Missile_Launcher):
run that first. Run with the editor closed:
  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<abs path to this file> -unattended -nullrhi
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "M1134")
BASE = zs.IMPORT_ROOT + "/Props/M1134"
DEST = BASE + "/Parts"


def material_for(slot):
    low = slot.lower()
    if "launcher" in low or "missile" in low:
        key = "Missile_Launcher"
    elif "equip" in low or "wheel" in low or "tire" in low or "tyre" in low:
        key = "Equipments"
    else:
        # "Black_steel" (the tyres, the hull's fittings) is laid out on the body's texture set, as import_m1134.py
        # has it; so are the lights (left alone they would keep the engine's grid material).
        key = "Body"
    return zs.eal.load_asset("%s/MI_M1134_%s" % (BASE, key))


def run():
    fbx = os.path.join(SRC, "m1134 Clean.fbx")
    if not os.path.exists(fbx):
        zs.log("M1134 source missing - skipped")
        return
    if not zs.eal.does_asset_exist(BASE + "/MI_M1134_Body"):
        zs.log("M1134 materials missing: run import_m1134.py first")
        return
    opts = zs.static_mesh_fbx_options(False)
    sm_data = opts.static_mesh_import_data
    # (Every part in the model's own space: placed at one origin they make the whole vehicle.)
    sm_data.set_editor_property("transform_vertex_to_absolute", True)
    sm_data.set_editor_property("bake_pivot_in_vertex", False)
    paths = zs.import_files([fbx], DEST, opts)
    count = 0
    for p in paths:
        asset = zs.eal.load_asset(p)
        if not isinstance(asset, unreal.StaticMesh):
            continue
        for i, s in enumerate(asset.static_materials):
            mat = material_for(str(s.material_slot_name))
            if mat:
                asset.set_material(i, mat)
        # (The hull blocks men and rounds by its own shape; the wheels are drawn only.)
        body = asset.get_editor_property("body_setup")
        if body and "front" not in asset.get_name().lower():
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        zs.eal.save_loaded_asset(asset)
        count += 1
        zs.log("M1134 part %s %s" % (asset.get_name(), zs.describe_mesh(asset)))
    zs.log("M1134 parts: %d meshes in %s" % (count, DEST))


run()
