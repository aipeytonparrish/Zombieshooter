"""Import the owner's sandbag fortifications and the post-apocalyptic Camaro wreck (FBX, SourceArt/ThirdParty/Sandbags and
SourceArt/ThirdParty/Camaro) for the map dressing.

Output (git-ignored, derived from licensed packs):
  /Game/ZS_Imported/Props/Sandbags/SM_Sandbags_01..11 (stacks), SM_Sandbag_01..12 (single bags), MI_Sandbags_Green/Grey/Red
  /Game/ZS_Imported/Props/Camaro/SM_Camaro + MI_Camaro_Part1..7
Source layout: the sandbag pack ships one texture set (bags_*_BaseColor in green / grey / red, Normal, AO, Metallic and a
"Grossiness" map, which is roughness); the Camaro ships Unreal-packed maps per part (BaseColor, Normal,
OcclusionRoughnessMetallic, part5 also Emissive).
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SB_SRC = os.path.join(zs.SOURCE_ART, "Sandbags")
CAR_SRC = os.path.join(zs.SOURCE_ART, "Camaro")
SB_DEST = zs.IMPORT_ROOT + "/Props/Sandbags"
CAR_DEST = zs.IMPORT_ROOT + "/Props/Camaro"
ORM_MASTER = zs.IMPORT_ROOT + "/Materials/M_ZS_PBR_ORM"


def expr(mat, cls, x, y, **props):
    node = zs.mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        node.set_editor_property(k, v)
    return node


def ensure_orm_master(masked=False):
    """PBR with an Unreal-packed ORM map (R occlusion, G roughness, B metallic) and an emissive map; masked = alpha-cut
    by an Opacity map."""
    path = ORM_MASTER + ("_Masked" if masked else "")
    if zs.eal.does_asset_exist(path):
        return zs.eal.load_asset(path)
    folder, name = path.rsplit("/", 1)
    mat = zs.asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_skeletal_mesh", True)   # also the dismemberment zombies' clothing master
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
    black = unreal.load_asset("/Engine/EngineResources/Black.Black")
    flat = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
    ST = unreal.MaterialSamplerType
    base = zs._tex_param(mat, "BaseColor", -800, -300, ST.SAMPLERTYPE_COLOR, white)
    zs.mel.connect_material_property(base, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    nrm = zs._tex_param(mat, "Normal", -800, 0, ST.SAMPLERTYPE_NORMAL, flat)
    zs.mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    orm = zs._tex_param(mat, "ORM", -800, 300, ST.SAMPLERTYPE_LINEAR_COLOR, white)
    zs.mel.connect_material_property(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    zs.mel.connect_material_property(orm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    zs.mel.connect_material_property(orm, "B", unreal.MaterialProperty.MP_METALLIC)
    em = zs._tex_param(mat, "EmissiveMap", -800, 600, ST.SAMPLERTYPE_COLOR, black)
    zs.mel.connect_material_property(em, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if masked:
        op = zs._tex_param(mat, "Opacity", -800, 900, ST.SAMPLERTYPE_LINEAR_GRAYSCALE, white)
        zs.mel.connect_material_property(op, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    zs.mel.recompile_material(mat)
    zs.eal.save_loaded_asset(mat)
    zs.log("Created " + path)
    return mat


def tex(path, dest, kind):
    if not os.path.exists(path):
        zs.log("missing " + path)
        return None
    return zs.import_texture(path, dest, kind)


def mi(name, dest, parent, textures):
    path = dest + "/" + name
    if zs.eal.does_asset_exist(path):
        zs.eal.delete_asset(path)
    m = zs.asset_tools.create_asset(name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    zs.mel.set_material_instance_parent(m, parent)
    for p, t in textures.items():
        if t:
            zs.mel.set_material_instance_texture_parameter_value(m, p, t)
    zs.eal.save_loaded_asset(m)
    return m


def import_mesh(fbx, dest, name):
    objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options(combine=True))
    meshes = [o for o in objs if isinstance(zs.eal.load_asset(o), unreal.StaticMesh)]
    if not meshes:
        zs.log("FAILED " + fbx)
        return None
    sm = zs.eal.load_asset(meshes[0])
    target = dest + "/" + name
    if meshes[0].split(".")[0] != target:
        if zs.eal.does_asset_exist(target):
            zs.eal.delete_asset(target)
        zs.eal.rename_asset(meshes[0].split(".")[0], target)
        sm = zs.eal.load_asset(target)
    # Exact collision (props are walked around and shot), Nanite off: small props, and Nanite VSM hangs this GPU.
    body = sm.get_editor_property("body_setup")
    if body:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    return sm


def run_sandbags():
    if not os.path.isdir(SB_SRC):
        zs.log("Sandbags source missing - skipped")
        return
    td = os.path.join(SB_SRC, "textures")
    tdest = SB_DEST + "/Textures"
    n = tex(os.path.join(td, "bags_Normal.tga"), tdest, "normal")
    ao = tex(os.path.join(td, "bags_AO.tga"), tdest, "mask")
    rough = tex(os.path.join(td, "bags_Grossiness.tga"), tdest, "mask")
    met = tex(os.path.join(td, "bags_Metallic.tga"), tdest, "mask")
    mats = {}
    for colour in ("green", "grey", "red"):
        base = tex(os.path.join(td, "bags_%s_BaseColor.tga" % colour), tdest, "color")
        mats[colour] = zs.make_pbr_instance("MI_Sandbags_" + colour.capitalize(), SB_DEST,
                                            {"BaseColor": base, "Normal": n, "AO": ao, "Roughness": rough, "Metallic": met})
    fd = os.path.join(SB_SRC, "fbx")
    for f in sorted(os.listdir(fd)):
        if not f.lower().endswith(".fbx"):
            continue
        stem = f[:-4]
        num = stem.split("_")[-1]
        name = ("SM_Sandbags_" if stem.startswith("props_bags_") else "SM_Sandbag_") + num
        sm = import_mesh(os.path.join(fd, f), SB_DEST, name)
        if not sm:
            continue
        colour = ("grey", "green", "grey", "red")[int(num) % 4]
        for i in range(len(sm.static_materials)):
            sm.set_material(i, mats[colour])
        zs.eal.save_loaded_asset(sm)
    zs.log("Sandbags imported")


def run_camaro():
    fbx = os.path.join(CAR_SRC, "camaro.fbx")
    if not os.path.exists(fbx):
        zs.log("Camaro source missing - skipped")
        return
    parent = ensure_orm_master()
    td = os.path.join(CAR_SRC, "textures")
    tdest = CAR_DEST + "/Textures"
    sm = import_mesh(fbx, CAR_DEST, "SM_Camaro")
    if not sm:
        return
    for i, slot in enumerate(sm.static_materials):
        part = str(slot.material_slot_name).lower()
        key = {"part1": "Part1", "part3": "Part3", "part4": "Part4"}.get(part, part)
        textures = {
            "BaseColor": tex(os.path.join(td, "car_%s_BaseColor.png" % key), tdest, "color"),
            "Normal": tex(os.path.join(td, "car_%s_Normal.png" % key), tdest, "normal"),
            "ORM": tex(os.path.join(td, "car_%s_OcclusionRoughnessMetallic.png" % key), tdest, "mask"),
        }
        em = os.path.join(td, "car_%s_Emissive.png" % key)
        if os.path.exists(em):
            textures["EmissiveMap"] = tex(em, tdest, "color")
        if key == "land":
            # The dirt patch the wreck sits in: alpha-cut at the edges.
            textures["Opacity"] = tex(os.path.join(td, "car_land_opacity.jpg"), tdest, "mask")
            sm.set_material(i, mi("MI_Camaro_Ground", CAR_DEST, ensure_orm_master(True), textures))
            continue
        sm.set_material(i, mi("MI_Camaro_" + key, CAR_DEST, parent, textures))
    zs.eal.save_loaded_asset(sm)
    zs.log("Camaro imported: %d material slots %s" % (len(sm.static_materials), zs.describe_mesh(sm)))


run_sandbags()
run_camaro()
