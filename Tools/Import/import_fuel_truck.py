"""Import the owner's Post-Apocalyptic Armored Fuel Transport Pickup (Desktop New Pack zip -> the _fbx_base and _textures
rars, extracted to SourceArt/ThirdParty/FuelTruck) as /Game/ZS_Imported/Props/FuelTruck/SM_FuelTruck - the New York
checkpoint's centrepiece (nyc_newpack.py). Authored in millimetres (imported at 0.01). V-Ray style maps:
Diffuse, Normal, Glossiness (fed to roughness as-is: the worn paint reads fine either way) and Reflection (as metallic).
Wheel-frame slots use the Base set, plate slots the body set.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "FuelTruck")
DEST = zs.IMPORT_ROOT + "/Props/FuelTruck"


def run():
    fbx = os.path.join(SRC, "Post-Apocalyptic_Armored_Fuel_Transport_Pickup_fbx_base.fbx")
    if not os.path.exists(fbx):
        zs.log("FuelTruck source missing - skipped")
        return
    opts = zs.static_mesh_fbx_options(True)
    opts.static_mesh_import_data.set_editor_property("import_uniform_scale", 0.01)   # authored in millimetres
    paths = zs.import_files([fbx], DEST, opts)
    sm = next((zs.eal.load_asset(p) for p in paths if isinstance(zs.eal.load_asset(p), unreal.StaticMesh)), None)
    if not sm:
        zs.log("FAILED fuel truck")
        return
    target = DEST + "/SM_FuelTruck"
    if sm.get_path_name().split(".")[0] != target:
        if zs.eal.does_asset_exist(target):
            zs.eal.delete_asset(target)
        zs.eal.rename_asset(sm.get_path_name().split(".")[0], target)
        sm = zs.eal.load_asset(target)
    td = DEST + "/Textures"
    for i, s in enumerate(sm.static_materials):
        slot = str(s.material_slot_name)
        key = next((k for k in ("Equipment", "details", "body", "Base", "glass", "Glass") if k.lower() in slot.lower()), None)
        key = key or ("Base" if "wheel" in slot.lower() else ("body" if "plate" in slot.lower() else None))
        zs.log("slot %d %s -> %s" % (i, slot, key))
        if not key or key.lower() == "glass":
            continue
        def t(suffix, kind):
            p = os.path.join(SRC, "%s_%s.png" % (key, suffix))
            return zs.import_texture(p, td, kind) if os.path.exists(p) else None
        mi = zs.make_pbr_instance("MI_FuelTruck_" + key, DEST, {
            "BaseColor": t("Diffuse", "color"), "Normal": t("Normal", "normal"),
            "Roughness": t("Glossiness", "mask"), "Metallic": t("Reflection", "mask")})
        sm.set_material(i, mi)
    body = sm.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    zs.eal.save_loaded_asset(sm)
    zs.log("fuel truck %s" % zs.describe_mesh(sm))


run()
