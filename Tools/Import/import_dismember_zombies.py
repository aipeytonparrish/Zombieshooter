"""Import the owner's Modular Zombie Dismemberment Pack bodies (FBX, SourceArt/ThirdParty/ZombieDismember) as new zombie
characters on the UE5 mannequin skeleton the zombie animation packs use (/Game/Zombie_Anim), so they play those clips
directly.

Output (git-ignored, derived from a licensed pack): /Game/ZS_Imported/Zombies/Dismember/
  SK_Zomb_01_a_full, SK_Zomb_01_var_01..03_full, SK_Zomb_02_a_full (+ physics assets)
  MI_Zomb_<skin>_<variant> skin materials (normal / toxic "tox" / burned "brnd") on M_ZS_Zombie_UDIM2: the body textures
  are two UDIM tiles (1001 for U 0-1, 1002 for U 1-2), so the master samples both and picks by U.
  Clothing materials on M_ZS_PBR_ORM (the pack's AORM = AO / roughness / metallic, the same layout).
Run with "inspect" as the only argument to just import and log the meshes' material slots, or "physics" to only (re)build
the bodies' physics assets.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "ZombieDismember")
DEST = zs.IMPORT_ROOT + "/Zombies/Dismember"
SKELETON = "/Game/Zombie_Anim/demo/Characters/Mannequins/Meshes/SK_Mannequin"
UDIM_MASTER = zs.IMPORT_ROOT + "/Materials/M_ZS_Zombie_UDIM2"
BODIES = ["SK_Zomb_01_a_full", "SK_Zomb_01_var_01_full", "SK_Zomb_01_var_02_full", "SK_Zomb_01_var_03_full", "SK_Zomb_02_a_full"]


def skeletal_options(skeleton):
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.skeleton = skeleton
    ui.create_physics_asset = True
    ui.import_materials = False
    ui.import_textures = False
    ui.import_animations = False
    sk = ui.skeletal_mesh_import_data
    sk.set_editor_property("import_morph_targets", False)
    sk.convert_scene = True
    sk.convert_scene_unit = True
    sk.force_front_x_axis = False
    return ui


def import_bodies():
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        zs.log("Zombie_Anim skeleton missing - can't import the dismemberment zombies")
        return []
    out = []
    for name in BODIES:
        fbx = os.path.join(SRC, name + ".fbx")
        if not os.path.exists(fbx):
            continue
        objs = zs.import_files([fbx], DEST, skeletal_options(skeleton))
        mesh = None
        for o in objs:
            a = zs.eal.load_asset(o)
            if isinstance(a, unreal.SkeletalMesh):
                mesh = a
        if not mesh:
            zs.log("FAILED " + fbx)
            continue
        slots = ["%s(%s)" % (m.material_slot_name, m.material_interface.get_name() if m.material_interface else "-") for m in mesh.materials]
        b = mesh.get_bounds()
        zs.log("%s: %d slots %s, bounds extent %s" % (name, len(slots), ", ".join(slots), b.box_extent))
        out.append(mesh)
    return out


def ensure_udim_master():
    """BC / N / AORM for two UDIM tiles each; tile chosen by the UV's U (1002 = U >= 1). Optional RGB mask unused."""
    if zs.eal.does_asset_exist(UDIM_MASTER):
        mat = zs.eal.load_asset(UDIM_MASTER)
        if not mat.get_editor_property("used_with_skeletal_mesh"):
            mat.set_editor_property("used_with_skeletal_mesh", True)   # else -game draws the default material
            zs.mel.recompile_material(mat)
            zs.eal.save_loaded_asset(mat)
        return mat
    folder, name = UDIM_MASTER.rsplit("/", 1)
    mat = zs.asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mel = zs.mel
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
    flat = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
    ST = unreal.MaterialSamplerType
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    fr = mel.create_material_expression(mat, unreal.MaterialExpressionFrac, -1200, 0)
    mel.connect_material_expressions(uv, "", fr, "")
    mask_u = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1200, 200)
    mask_u.set_editor_property("r", True)
    mask_u.set_editor_property("g", False)
    mel.connect_material_expressions(uv, "", mask_u, "")
    step = mel.create_material_expression(mat, unreal.MaterialExpressionFloor, -1050, 200)
    mel.connect_material_expressions(mask_u, "", step, "")
    sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -950, 200)
    mel.connect_material_expressions(step, "", sat, "")

    def pair(pname, y, st, default, out_prop, out_pin="RGB"):
        a = zs._tex_param(mat, pname + "1", -800, y, st, default)
        b = zs._tex_param(mat, pname + "2", -800, y + 200, st, default)
        mel.connect_material_expressions(fr, "", a, "UVs")
        mel.connect_material_expressions(fr, "", b, "UVs")
        lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -450, y + 100)
        mel.connect_material_expressions(a, out_pin, lerp, "A")
        mel.connect_material_expressions(b, out_pin, lerp, "B")
        mel.connect_material_expressions(sat, "", lerp, "Alpha")
        return lerp

    bc = pair("BC", -900, ST.SAMPLERTYPE_COLOR, white, None)
    mel.connect_material_property(bc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    n = pair("N", -450, ST.SAMPLERTYPE_NORMAL, flat, None)
    mel.connect_material_property(n, "", unreal.MaterialProperty.MP_NORMAL)
    orm = pair("AORM", 0, ST.SAMPLERTYPE_LINEAR_COLOR, white, None)
    for pin, prop in (("R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION), ("G", unreal.MaterialProperty.MP_ROUGHNESS),
                      ("B", unreal.MaterialProperty.MP_METALLIC)):
        m = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -250, 300 + len(pin) * 10)
        m.set_editor_property("r", pin == "R")
        m.set_editor_property("g", pin == "G")
        m.set_editor_property("b", pin == "B")
        mel.connect_material_expressions(orm, "", m, "")
        mel.connect_material_property(m, "", prop)
    mel.recompile_material(mat)
    zs.eal.save_loaded_asset(mat)
    zs.log("Created " + UDIM_MASTER)
    return mat


# Body material slot -> texture set. Body sets have both UDIM tiles; caps only 1001; eyes sit on tile 1003, teeth 1004.
SLOT_SETS = {"Body_A_Material": "01_a", "Body_B_Material": "01_b", "Body_C_Material": "01_c", "Body_Cap_Material": "01_caps",
             "Body_A_Material_Zomb_02": "01_d", "body": "01_d", "zmb_eyes_a": "eyes_a", "zmb_teeth_a": "teeth_a"}
TILES = {"01_caps": ("1001", "1001"), "eyes_a": ("1003", "1003"), "teeth_a": ("1004", "1004")}
# Skins, named so the zombie code's random skin swap (_Skin1 -> _Skin2/_Skin3) picks them: normal, toxic, burned.
SKINS = (("_Skin1", ""), ("_Skin2", "_tox"), ("_Skin3", "_brnd"))
CLOTHES = ["SK_Zomb_01_Jeans_01", "SK_Zomb_01_Tshirt_01", "SK_Zomb_01_Vest_01", "SK_Zomb_02_Hoodie_01", "SK_Zomb_02_Jeans_01",
           "SK_Zomb_02_Pants_02", "SK_Zomb_02_Shorts_01", "SK_Zomb_02_Tshirt_01", "SK_Zomb_02_Vest_01"]
# Clothing item (from the mesh name) -> texture prefix in clothing/.
CLOTH_TEX = {"Jeans": "T_Zomb_Jeans_01_", "Tshirt": "T_Zomb_Tshirt_01_", "Vest": "T_Zomb_Vest_01_a_", "Hoodie": "T_Zomb_Hoodie_01_a_",
             "Pants": "T_Zomb_Pants_02_a_", "Shorts": "T_Zomb_Shorts_01_a_"}

_tex_cache = {}


def tex(path, kind):
    if path in _tex_cache:
        return _tex_cache[path]
    t = zs.import_texture(path, DEST + "/Textures", kind) if os.path.exists(path) else None
    if t is None:
        zs.log("missing texture " + path)
    _tex_cache[path] = t
    return t


def skin_mi(set_name, skin_suffix, tex_suffix, parent):
    """MI_ZombD_<set><_SkinN> (eyes / teeth: no skin variants, no suffix)."""
    td = os.path.join(SRC, "textures")
    t1, t2 = TILES.get(set_name, ("1001", "1002"))
    variant = set_name in ("eyes_a", "teeth_a")
    base = "T_Zomb_%s%s" % (set_name, "" if variant else tex_suffix)
    name = "MI_ZombD_%s%s" % (set_name, "" if variant else skin_suffix)
    path = DEST + "/" + name
    if zs.eal.does_asset_exist(path):
        zs.eal.delete_asset(path)
    mi = zs.asset_tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    zs.mel.set_material_instance_parent(mi, parent)
    for p, suffix, kind in (("BC", "_BC", "color"), ("N", "_N", "normal"), ("AORM", "_AORM", "mask")):
        for i, tile in ((1, t1), (2, t2)):
            t = tex(os.path.join(td, "%s%s_%s.png" % (base, suffix, tile)), kind)
            if t:
                zs.mel.set_material_instance_texture_parameter_value(mi, "%s%d" % (p, i), t)
    zs.eal.save_loaded_asset(mi)
    return mi


def build_materials(meshes):
    parent = ensure_udim_master()
    made = {}
    for set_name in sorted(set(SLOT_SETS.values())):
        for skin_suffix, tex_suffix in SKINS:
            if set_name in ("eyes_a", "teeth_a") and skin_suffix != "_Skin1":
                continue
            made[(set_name, skin_suffix)] = skin_mi(set_name, skin_suffix, tex_suffix, parent)
    for mesh in meshes:
        mats = mesh.materials
        for i, m in enumerate(mats):
            set_name = SLOT_SETS.get(str(m.material_slot_name))
            if set_name:
                m.material_interface = made.get((set_name, "_Skin1"))
                mats[i] = m
        mesh.set_editor_property("materials", mats)
        zs.eal.save_loaded_asset(mesh)
    zs.log("Skin materials: %d" % len(made))


def import_clothes():
    """Skinned clothing on the same skeleton (worn as leader-pose followers of the body); PBR on M_ZS_PBR_ORM."""
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        zs.log("Zombie_Anim skeleton missing - no clothing")
        return
    orm = unreal.load_asset(zs.IMPORT_ROOT + "/Materials/M_ZS_PBR_ORM")
    if orm and not orm.get_editor_property("used_with_skeletal_mesh"):
        orm.set_editor_property("used_with_skeletal_mesh", True)   # the clothes are skeletal meshes
        zs.mel.recompile_material(orm)
        zs.eal.save_loaded_asset(orm)
    if not orm:
        zs.log("M_ZS_PBR_ORM missing - run import_fortifications.py first")
    cd = os.path.join(SRC, "clothing")
    for name in CLOTHES:
        fbx = os.path.join(SRC, "clothing_fbx", name + ".fbx")
        if not os.path.exists(fbx):
            continue
        objs = zs.import_files([fbx], DEST + "/Clothing", skeletal_options(skeleton))
        mesh = next((zs.eal.load_asset(o) for o in objs if isinstance(zs.eal.load_asset(o), unreal.SkeletalMesh)), None)
        if not mesh:
            zs.log("FAILED " + fbx)
            continue
        item = next((k for k in CLOTH_TEX if k in name), None)
        prefix = CLOTH_TEX.get(item, "")
        mi = None
        if orm and prefix:
            mi_name = "MI_ZombD_" + name.replace("SK_Zomb_", "")
            mi_path = DEST + "/Clothing/" + mi_name
            if zs.eal.does_asset_exist(mi_path):
                zs.eal.delete_asset(mi_path)
            mi = zs.asset_tools.create_asset(mi_name, DEST + "/Clothing", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            zs.mel.set_material_instance_parent(mi, orm)
            for p, suffix, kind in (("BaseColor", "BC", "color"), ("Normal", "N", "normal"), ("ORM", "AORM", "mask")):
                t = tex(os.path.join(cd, prefix + suffix + ".png"), kind)
                if t:
                    zs.mel.set_material_instance_texture_parameter_value(mi, p, t)
            zs.eal.save_loaded_asset(mi)
        mats = mesh.materials
        slots = []
        for i, m in enumerate(mats):
            slots.append(str(m.material_slot_name))
            if mi:
                m.material_interface = mi
                mats[i] = m
        mesh.set_editor_property("materials", mats)
        zs.eal.save_loaded_asset(mesh)
        zs.log("%s: slots %s -> %s" % (name, slots, mi.get_name() if mi else "-"))


def ensure_physics_assets():
    """Each body gets a physics asset generated from its own skeleton (the FBX import's create_physics_asset left none, and
    borrowing the mannequin's made ragdolls explode: its joint frames don't match these bodies' bind pose)."""
    sub = unreal.SkeletalMeshEditorSubsystem
    for name in BODIES:
        mesh = unreal.load_asset(DEST + "/" + name)
        if not mesh:
            continue
        pa_path = DEST + "/" + name + "_PhysicsAsset"
        if zs.eal.does_asset_exist(pa_path):
            mesh.set_editor_property("physics_asset", unreal.load_asset(pa_path))
        else:
            pa = sub.create_physics_asset(mesh, True, 0)
            zs.log("%s: physics asset %s" % (name, pa.get_path_name() if pa else "FAILED"))
        zs.eal.save_loaded_asset(mesh)
        pa = mesh.get_editor_property("physics_asset")
        if pa:
            zs.eal.save_loaded_asset(pa)


args = sys.argv[1:] if len(sys.argv) > 1 else []
if "physics" in args:
    ensure_physics_assets()
else:
    bodies = import_bodies()
    if "inspect" not in args:
        build_materials(bodies)
        import_clothes()
        ensure_physics_assets()
