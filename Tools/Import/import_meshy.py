"""The owner's Meshy AI soldiers, guns, optics, drones and tanks, as prepared in Blender (Tools/Blender/rig_meshy.py and
prep_meshy_gun.py, which write Saved/Blender/Meshy/<name>/), brought into the game.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_meshy.py" -unattended -nullrhi

  - Builds (ours, versioned) /Game/ZS/Materials/M_ZS_MeshyPBR: Meshy's 4K colour with the baked ambient occlusion laid
    into it for contact shadow in the folds, a little more contrast and saturation (parameters), the baked normal map,
    Meshy's roughness and metal, and a glow taken out of the colour itself: the blue (or red) lit parts of a texture
    shine (GlowKey picks the hue, GlowThreshold how strongly it must lean that way).
  - Soldiers (SK_ZS_*): skeletal meshes on the UE4 mannequin skeleton every clip of the game plays on, each with its own
    bone lengths, the mannequin's physics bodies for the ragdoll, and lower levels of detail.
  - Guns: /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_Body, the place the collection guns' parts are read from
    (ZSWeapon_Collection.cpp), modelled along +Y as they are. Optics, drones and tanks: /Game/ZS_Imported/Meshy/Props.
    Nanite on all of these.
Pack-derived assets live under /Game/ZS_Imported, which stays out of git.
"""
import os
import sys
import json

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SRC = ROOT + "/Saved/Blender/Meshy"
MAT = "/Game/ZS/Materials/M_ZS_MeshyPBR"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
ONLY = [a for a in sys.argv[1:] if not a.startswith("-")]
LOG = open(ROOT + "/Saved/Blender/Meshy/import_log.txt", "a")


def log(msg):
    unreal.log("[meshy] " + msg)
    LOG.write(msg + "\n")
    LOG.flush()


def node(mat, cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(mat, name, val, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)


def build_master():
    if eal.does_asset_exist(MAT):
        eal.delete_asset(MAT)
    folder, name = MAT.rsplit("/", 1)
    m = zs.asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_nanite", True)
    ST = unreal.MaterialSamplerType
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
    flat = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
    T = unreal.MaterialExpressionTextureSampleParameter2D
    base = node(m, T, -1600, -400, parameter_name="BaseColor", sampler_type=ST.SAMPLERTYPE_COLOR, texture=white)
    ao = node(m, T, -1600, 0, parameter_name="AO", sampler_type=ST.SAMPLERTYPE_LINEAR_GRAYSCALE, texture=white)
    nrm = node(m, T, -1600, 300, parameter_name="Normal", sampler_type=ST.SAMPLERTYPE_NORMAL, texture=flat)
    rgh = node(m, T, -1600, 600, parameter_name="Roughness", sampler_type=ST.SAMPLERTYPE_LINEAR_GRAYSCALE, texture=white)
    met = node(m, T, -1600, 900, parameter_name="Metallic", sampler_type=ST.SAMPLERTYPE_LINEAR_GRAYSCALE, texture=white)
    # colour: saturation (lerp from its grey), contrast (a power on the colour), AO laid in, tint
    lum = node(m, unreal.MaterialExpressionDotProduct, -1300, -300)
    lumk = node(m, unreal.MaterialExpressionConstant3Vector, -1450, -250, constant=unreal.LinearColor(0.3, 0.59, 0.11, 1))
    mel.connect_material_expressions(base, "RGB", lum, "A"); mel.connect_material_expressions(lumk, "", lum, "B")
    sat = node(m, unreal.MaterialExpressionLinearInterpolate, -1150, -400)
    mel.connect_material_expressions(lum, "", sat, "A"); mel.connect_material_expressions(base, "RGB", sat, "B")
    mel.connect_material_expressions(scalar(m, "Saturation", 1.08, -1300, -150), "", sat, "Alpha")
    sat0 = node(m, unreal.MaterialExpressionMax, -1000, -400, const_b=0.0)
    mel.connect_material_expressions(sat, "", sat0, "A")
    con = node(m, unreal.MaterialExpressionPower, -850, -400)
    mel.connect_material_expressions(sat0, "", con, "Base")
    mel.connect_material_expressions(scalar(m, "Contrast", 1.1, -1000, -250), "", con, "Exp")
    aol = node(m, unreal.MaterialExpressionLinearInterpolate, -1150, 50, const_a=1.0)
    mel.connect_material_expressions(ao, "R", aol, "B")
    mel.connect_material_expressions(scalar(m, "AOInColour", 0.6, -1300, 120), "", aol, "Alpha")
    cao = node(m, unreal.MaterialExpressionMultiply, -700, -350)
    mel.connect_material_expressions(con, "", cao, "A"); mel.connect_material_expressions(aol, "", cao, "B")
    tint = node(m, unreal.MaterialExpressionVectorParameter, -850, -150, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    ctint = node(m, unreal.MaterialExpressionMultiply, -550, -350)
    mel.connect_material_expressions(cao, "", ctint, "A"); mel.connect_material_expressions(tint, "", ctint, "B")
    mel.connect_material_property(ctint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(ao, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    rs = node(m, unreal.MaterialExpressionMultiply, -1300, 650)
    mel.connect_material_expressions(rgh, "R", rs, "A"); mel.connect_material_expressions(scalar(m, "RoughnessScale", 1.0, -1450, 700), "", rs, "B")
    rsat = node(m, unreal.MaterialExpressionSaturate, -1150, 650)
    mel.connect_material_expressions(rs, "", rsat, "")
    mel.connect_material_property(rsat, "", unreal.MaterialProperty.MP_ROUGHNESS)
    ms = node(m, unreal.MaterialExpressionMultiply, -1300, 950)
    mel.connect_material_expressions(met, "R", ms, "A"); mel.connect_material_expressions(scalar(m, "MetalScale", 1.0, -1450, 1000), "", ms, "B")
    mel.connect_material_property(ms, "", unreal.MaterialProperty.MP_METALLIC)
    # glow out of the colour: how far it leans toward GlowKey, past GlowThreshold, sharpened
    gk = node(m, unreal.MaterialExpressionVectorParameter, -1450, 1250, parameter_name="GlowKey", default_value=unreal.LinearColor(-0.6, -0.2, 1.0, 1))
    gd = node(m, unreal.MaterialExpressionDotProduct, -1300, 1200)
    mel.connect_material_expressions(base, "RGB", gd, "A"); mel.connect_material_expressions(gk, "", gd, "B")
    gsub = node(m, unreal.MaterialExpressionSubtract, -1150, 1200)
    mel.connect_material_expressions(gd, "", gsub, "A"); mel.connect_material_expressions(scalar(m, "GlowThreshold", 0.35, -1300, 1350), "", gsub, "B")
    gmul = node(m, unreal.MaterialExpressionMultiply, -1000, 1200, const_b=6.0)
    mel.connect_material_expressions(gsub, "", gmul, "A")
    gsat = node(m, unreal.MaterialExpressionSaturate, -850, 1200)
    mel.connect_material_expressions(gmul, "", gsat, "")
    gcol = node(m, unreal.MaterialExpressionMultiply, -700, 1150)
    mel.connect_material_expressions(base, "RGB", gcol, "A"); mel.connect_material_expressions(gsat, "", gcol, "B")
    gs = node(m, unreal.MaterialExpressionMultiply, -550, 1150)
    mel.connect_material_expressions(gcol, "", gs, "A"); mel.connect_material_expressions(scalar(m, "GlowStrength", 0.0, -700, 1300), "", gs, "B")
    mel.connect_material_property(gs, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    log("master material built")
    return m


def tex(path, dest, kind):
    if not os.path.exists(path):
        return None
    t = zs.import_texture(path, dest, kind)
    if t and kind == "normal":
        t.set_editor_property("flip_green_channel", False)
        eal.save_loaded_asset(t)
    return t


def make_mi(name, srcdir, dest, master, glow=None):
    texs = {
        "BaseColor": tex(srcdir + name + "_BaseColor.png", dest, "color"),
        "Normal": tex(srcdir + name + "_Normal.png", dest, "normal"),
        "Roughness": tex(srcdir + name + "_Roughness.png", dest, "mask"),
        "Metallic": tex(srcdir + name + "_Metallic.png", dest, "mask"),
        "AO": tex(srcdir + name + "_AO.png", dest, "mask"),
    }
    path = dest + "/MI_" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = zs.asset_tools.create_asset("MI_" + name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    for k, t in texs.items():
        if t:
            mel.set_material_instance_texture_parameter_value(mi, k, t)
    if glow:
        key, thr, strength = glow
        mel.set_material_instance_vector_parameter_value(mi, "GlowKey", unreal.LinearColor(*key, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "GlowThreshold", thr)
        mel.set_material_instance_scalar_parameter_value(mi, "GlowStrength", strength)
    eal.save_loaded_asset(mi)
    return mi


BLUE = ((-0.6, -0.2, 1.0), 0.32, 6.0)
CYAN = ((-0.9, 0.45, 0.6), 0.22, 5.0)
RED = ((1.0, -0.65, -0.65), 0.42, 7.0)

SOLDIERS = {"SK_ZS_US_T1": None, "SK_ZS_US_T2": CYAN, "SK_ZS_US_T3": CYAN, "SK_ZS_US_T4": CYAN, "SK_ZS_DE_Heavy": RED,
            # the campaign (20 Dec): the one hero, the Reich's Dread Commander, and the hero's gear (Tools/Blender/fit_gear.py:
            # skinned to the hero's skeleton, worn as leader-pose meshes; no ragdoll of their own)
            "SK_ZS_Hero": CYAN, "SK_ZS_DE_Leader": RED, "SK_ZS_Gear_HelmetPot": None, "SK_ZS_Gear_HelmetPara": CYAN,
            "SK_ZS_Gear_HelmetResp": CYAN, "SK_ZS_Gear_ChestRig": CYAN,
            # the Reich's men, tiers 1-3 (round 4: Tools/Blender/reich_men.py, from the US soldiers above, repainted)
            "SK_ZS_DE_T1": RED, "SK_ZS_DE_T2": RED, "SK_ZS_DE_T3": RED}
GEAR = {"SK_ZS_Gear_HelmetPot", "SK_ZS_Gear_HelmetPara", "SK_ZS_Gear_HelmetResp", "SK_ZS_Gear_ChestRig"}
GUNS = {  # Blender name: (collection gun name, glow)
    "SM_ZS_Thompson": ("Thompson", BLUE), "SM_ZS_Garand": ("Garand", BLUE), "SM_ZS_BAR": ("BAR", BLUE),
    "SM_ZS_USRocket": ("USRocket", BLUE), "SM_ZS_G41": ("G41", RED), "SM_ZS_G41B": ("G41B", RED),
    "SM_ZS_MP40": ("MP40", RED), "SM_ZS_MG42": ("MG42", RED), "SM_ZS_DERocket": ("DERocket", RED),
}
PROPS = {"SM_ZS_US2x": BLUE, "SM_ZS_US4x": BLUE, "SM_ZS_DE2x": RED, "SM_ZS_DE4x": RED,
         "SM_ZS_USDrone": BLUE, "SM_ZS_DEDrone": RED, "SM_ZS_Sherman": BLUE, "SM_ZS_Tiger": RED,
         # the US fighter that flies over the 1947 town (ZSWarTown flyovers; its nose along +Y like the guns)
         "SM_ZS_PlaneUS": BLUE}


def nanite(mesh):
    s = mesh.get_editor_property("nanite_settings")
    s.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", s)
    eal.save_loaded_asset(mesh)


def wanted(n):
    return not ONLY or any(o in n for o in ONLY)


master = build_master() if (not ONLY or "material" in ONLY or not eal.does_asset_exist(MAT)) else unreal.load_asset(MAT)
skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")

for name, glow in SOLDIERS.items():
    src = SRC + "/" + name + "/"
    if not wanted(name) or not os.path.exists(src + name + ".fbx"):
        continue
    dest = "/Game/ZS_Imported/Meshy/" + name
    mi = make_mi(name, src, dest, master, glow)
    ui = unreal.FbxImportUI()
    ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_materials = False; ui.import_textures = False
    ui.import_animations = False; ui.create_physics_asset = name not in GEAR; ui.skeleton = skel
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    sk = ui.skeletal_mesh_import_data
    sk.set_editor_property("convert_scene", True)
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("use_t0_as_ref_pose", False)
    objs = zs.import_files([src + name + ".fbx"], dest, ui)
    mesh = None
    for o in objs:
        a = eal.load_asset(o)
        if isinstance(a, unreal.SkeletalMesh):
            mesh = a
    if not mesh:
        log("FAILED " + name + " " + str(objs))
        continue
    # The ragdoll: the mannequin's bodies (they follow the bones, so they sit on this body's own joints).
    if name not in GEAR and not mesh.get_editor_property("physics_asset"):
        mesh.set_editor_property("physics_asset", unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/SK_Mannequin_PhysicsAsset"))
    try:
        unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, 4, False, False)
    except Exception as e:
        log("lod skipped " + str(e))
    # (New slot structs, after the LODs: setting the field on the array's copies left the engine's grid material.)
    new_mats = []
    for m in mesh.get_editor_property("materials"):
        sm = unreal.SkeletalMaterial()
        sm.set_editor_property("material_interface", mi)
        sm.set_editor_property("material_slot_name", m.get_editor_property("material_slot_name"))
        new_mats.append(sm)
    mesh.set_editor_property("materials", new_mats)
    eal.save_loaded_asset(mesh)
    b = mesh.get_bounds()
    log("%s: skeletal mesh, bounds origin %s extent %s, physics %s" % (name, str(b.origin), str(b.box_extent),
        str(mesh.get_editor_property("physics_asset").get_name() if mesh.get_editor_property("physics_asset") else None)))

for bname, (gun, glow) in GUNS.items():
    src = SRC + "/" + bname + "/"
    if not wanted(bname) or not os.path.exists(src + bname + ".fbx"):
        continue
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun
    mi = make_mi(bname, src, dest, master, glow)
    objs = zs.import_files([src + bname + ".fbx"], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + bname)
        continue
    target = dest + "/SM_%s_Body" % gun
    if mesh.get_path_name().split(".")[0] != target:
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(mesh.get_path_name().split(".")[0], target)
        mesh = eal.load_asset(target)
    mesh.set_material(0, mi)
    nanite(mesh)
    log("%s -> %s: %s" % (bname, target, zs.describe_mesh(mesh)))

for bname, glow in PROPS.items():
    src = SRC + "/" + bname + "/"
    if not wanted(bname) or not os.path.exists(src + bname + ".fbx"):
        continue
    dest = "/Game/ZS_Imported/Meshy/Props"
    mi = make_mi(bname, src, dest, master, glow)
    objs = zs.import_files([src + bname + ".fbx"], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + bname)
        continue
    mesh.set_material(0, mi)
    nanite(mesh)
    log("%s: %s" % (bname, zs.describe_mesh(mesh)))
log("done")
LOG.close()
