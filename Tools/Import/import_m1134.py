"""Import the owner's M1134 armored vehicle (Desktop 'Zombie Assets' zip, CGTrader; extracted to
SourceArt/ThirdParty/M1134: 'm1134 Clean.fbx' and textures/) as /Game/ZS_Imported/Props/M1134/SM_M1134 - the SEAL
front end's staging-area vehicle. PBR maps (base colour, metallic, roughness, OpenGL normal: green flipped here).
Run with the editor closed:
  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<abs path to this file> -unattended -nullrhi
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "M1134")
TEX = os.path.join(SRC, "textures")
if os.path.isdir(os.path.join(TEX, "textures")):
    TEX = os.path.join(TEX, "textures")   # (the zip keeps its own textures/ folder)
DEST = zs.IMPORT_ROOT + "/Props/M1134"
SETS = ("Missile_Launcher", "Equipments", "Body")   # texture set names (longest match first)


def tex(set_name, suffix, kind, td):
    p = os.path.join(TEX, "M1134_%s_%s.jpg" % (set_name, suffix))
    if not os.path.exists(p):
        return None
    t = zs.import_texture(p, td, kind)
    if t and kind == "normal":
        t.set_editor_property("flip_green_channel", True)   # OpenGL normal map
        zs.eal.save_loaded_asset(t)
    return t


def run():
    fbx = os.path.join(SRC, "m1134 Clean.fbx")
    if not os.path.exists(fbx):
        zs.log("M1134 source missing - skipped")
        return
    opts = zs.static_mesh_fbx_options(True)
    paths = zs.import_files([fbx], DEST, opts)
    sm = next((zs.eal.load_asset(p) for p in paths if isinstance(zs.eal.load_asset(p), unreal.StaticMesh)), None)
    if not sm:
        zs.log("FAILED M1134 (imported: %s)" % paths)
        return
    target = DEST + "/SM_M1134"
    if sm.get_path_name().split(".")[0] != target:
        if zs.eal.does_asset_exist(target):
            zs.eal.delete_asset(target)
        zs.eal.rename_asset(sm.get_path_name().split(".")[0], target)
        sm = zs.eal.load_asset(target)
    td = DEST + "/Textures"
    made = {}
    for i, s in enumerate(sm.static_materials):
        slot = str(s.material_slot_name)
        low = slot.lower().replace(" ", "_")
        key = next((k for k in SETS if k.lower() in low), None)
        if key is None and ("launcher" in low or "missile" in low):
            key = "Missile_Launcher"
        if key is None and ("equip" in low or "wheel" in low or "tire" in low or "tyre" in low):
            key = "Equipments"
        if key is None and ("glass" in low or "light" in low or "lamp" in low):
            key = None
        elif key is None:
            key = "Body"
        zs.log("M1134 slot %d %s -> %s" % (i, slot, key))
        if key is None:
            continue
        if key not in made:
            made[key] = zs.make_pbr_instance("MI_M1134_" + key, DEST, {
                "BaseColor": tex(key, "Base_color", "color", td),
                "Normal": tex(key, "Normal_OpenGL", "normal", td),
                "Metallic": tex(key, "Metallic", "mask", td),
                "Roughness": tex(key, "Roughness", "mask", td)})
        sm.set_material(i, made[key])
    body = sm.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    zs.eal.save_loaded_asset(sm)
    zs.log("M1134 %s" % zs.describe_mesh(sm))


run()
