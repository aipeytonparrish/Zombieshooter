"""Import the owner's Abandoned Cars pack (Desktop New Pack: abandoned-cars-post-apocalyptic-vehicles-pack.zip, extracted
to SourceArt/ThirdParty/AbandonedCars/{Cars,textures}) for the New York street: sedans, hatchbacks, crossovers, minivans,
pickups and vans, plain / rusted / police / taxi variants.

Output (git-ignored): /Game/ZS_Imported/Props/Cars/SM_*, MI_Cars_<Set>. Each FBX has two slots: the body (M_AbandonedCars,
_Rust, _Police or _Special = taxi / livery atlas) and M_AbandonedCars_PROP (interior / details atlas).
Exact collision (they're cover and get shot); no Nanite (small props; Nanite VSM hung this GPU before).
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "AbandonedCars")
DEST = zs.IMPORT_ROOT + "/Props/Cars"
TEX = DEST + "/Textures"

SETS = {   # slot name -> texture prefix
    "M_AbandonedCars": "T_AbandonedCars_",
    "M_AbandonedCars_Rust": "T_AbandonedCars_RUST_",
    "M_AbandonedCars_Police": "T_AbandonedCars_Police_",
    "M_AbandonedCars_Special": "T_AbandonedCars_Special_",
    "M_AbandonedCars_PROP": "T_AbandonedCars_Details_",
}
CARS = [
    "SM_CAR_CompactSedan", "SM_CAR_CompactSedan_Rust", "SM_CAR_CompactSedan_Police",
    "SM_CAR_Crossover", "SM_CAR_Crossover_Rust", "SM_CAR_Crossover_Police",
    "SM_Car_Hatchback", "SM_Car_Hatchback_Rust",
    "SM_Car_Minivan", "SM_Car_Minivan_Rust", "SM_Car_Minivan_Taxi",
    "SM_Car_Pickup", "SM_Car_Pickup_Rust", "SM_Car_Pickup_Util",
    "SM_Car_Sedan", "SM_Car_Sedan_Rust", "SM_Car_Sedan_Police", "SM_Car_Sedan_Taxi",
    "SM_CAR_Van", "SM_CAR_Van_Rust", "SM_CAR_Van_Cargo", "SM_CAR_Van_Cargo_Police",
]


def material(slot):
    prefix = SETS.get(slot)
    if not prefix:
        return None
    td = os.path.join(SRC, "textures")
    def t(suffix, kind):
        p = os.path.join(td, prefix + suffix + ".png")
        return zs.import_texture(p, TEX, kind) if os.path.exists(p) else None
    return zs.make_pbr_instance("MI_Cars_" + slot.replace("M_AbandonedCars", "Body").replace("Body_PROP", "Details"), DEST, {
        "BaseColor": t("BaseColor", "color"), "Normal": t("Normal", "normal"),
        "Metallic": t("Metallic", "mask"), "Roughness": t("Roughness", "mask")})


def run():
    if not os.path.isdir(SRC):
        zs.log("AbandonedCars source missing - skipped")
        return
    mats = {slot: material(slot) for slot in SETS}
    n = 0
    for name in CARS:
        fbx = os.path.join(SRC, "Cars", name + ".fbx")
        if not os.path.exists(fbx):
            zs.log("missing " + fbx)
            continue
        paths = zs.import_files([fbx], DEST, zs.static_mesh_fbx_options(True))
        sm = next((zs.eal.load_asset(p) for p in paths if isinstance(zs.eal.load_asset(p), unreal.StaticMesh)), None)
        if not sm:
            zs.log("FAILED " + name)
            continue
        for i, s in enumerate(sm.static_materials):
            mi = mats.get(str(s.material_slot_name))
            if mi:
                sm.set_material(i, mi)
        body = sm.get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        zs.eal.save_loaded_asset(sm)
        n += 1
        zs.log("car %s %s" % (sm.get_name(), zs.describe_mesh(sm)))
    zs.log("cars: imported %d" % n)


run()
