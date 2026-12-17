"""The desert raid (Operation Ember Tide): our own textures, materials and the map shell.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Import/create_raid_assets.py" -unattended -nullrhi

1. Imports SourceArt/Generated/Raid/T_Raid_*.png (made by Tools/Art/gen_raid_textures.py) to /Game/ZS/Textures/Raid.
2. Builds /Game/ZS/Materials/M_ZS_RaidSand (world-aligned sand for the terrain) and M_ZS_RaidMud (world-aligned
   mud plaster for the compound's walls: projected along X, Y or Z by the surface normal; a "Tint" colour).
3. Builds /Game/ZS/Maps/L_Raid: an empty level with a PlayerStart, a NavMesh bounds volume over the play area and the
   raid game mode. The terrain, sky, sun, compound and everyone in it are built by code when the level starts
   (AZSRaidTerrain, AZSGameMode_Raid), so the map never needs re-saving when those change.
Set ZS_RAID_SKIP_MAP=1 to rebuild only the textures and materials. Everything here is ours (versioned).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.PROJECT_DIR, "SourceArt", "Generated", "Raid")
TEX_DIR = "/Game/ZS/Textures/Raid"
MAT_DIR = "/Game/ZS/Materials"
MAP = "/Game/ZS/Maps/L_Raid"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def import_textures():
    out = {}
    for f in sorted(os.listdir(SRC)):
        if not f.lower().endswith(".png"):
            continue
        kind = "normal" if f[:-4].endswith("_N") else "color"
        tex = zs.import_texture(os.path.join(SRC, f), TEX_DIR, kind)
        if tex:
            tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
            tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
            eal.save_loaded_asset(tex)
            out[f[:-4]] = tex
            zs.log("raid texture " + f)
    return out


def fresh(name):
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return zs.asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()), path


def node(mat, cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def world_uv(mat, comps, scale, x, y):
    """World position's two components / scale (cm per repeat)."""
    wp = node(mat, unreal.MaterialExpressionWorldPosition, x, y)
    mask = node(mat, unreal.MaterialExpressionComponentMask, x + 150, y, r="r" in comps, g="g" in comps, b="b" in comps, a=False)
    mel.connect_material_expressions(wp, "", mask, "")
    mul = node(mat, unreal.MaterialExpressionMultiply, x + 300, y, const_b=1.0 / scale)
    mel.connect_material_expressions(mask, "", mul, "A")
    return mul


def sample(mat, tex, uv, x, y, normal=False):
    s = node(mat, unreal.MaterialExpressionTextureSample, x, y, texture=tex)
    if normal:
        s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(uv, "", s, "UVs")
    return s


def sand_material(tex):
    mat, path = fresh("M_ZS_RaidSand")
    near = world_uv(mat, "rg", 420.0, -1300, 0)       # ripples every ~30 cm
    far = world_uv(mat, "rg", 6100.0, -1300, 300)     # the same picture 15x larger: dune-scale light and dark
    huge = world_uv(mat, "rg", 47000.0, -1300, 600)
    d_near = sample(mat, tex["T_Raid_Sand_D"], near, -900, 0)
    d_far = sample(mat, tex["T_Raid_Sand_D"], far, -900, 300)
    d_huge = sample(mat, tex["T_Raid_Sand_D"], huge, -900, 600)
    # Colour = near detail x (far and huge variation, re-centred round 1). The variation is brightness only (one
    # channel): multiplying colour by colour would square the sand's hue into orange.
    var = node(mat, unreal.MaterialExpressionMultiply, -600, 450)
    mel.connect_material_expressions(d_far, "R", var, "A")
    mel.connect_material_expressions(d_huge, "R", var, "B")
    var_gain = node(mat, unreal.MaterialExpressionMultiply, -450, 450, const_b=2.7)
    mel.connect_material_expressions(var, "", var_gain, "A")
    col = node(mat, unreal.MaterialExpressionMultiply, -300, 100)
    mel.connect_material_expressions(d_near, "RGB", col, "A")
    mel.connect_material_expressions(var_gain, "", col, "B")
    tint = node(mat, unreal.MaterialExpressionVectorParameter, -300, -200, parameter_name="Tint",
                default_value=unreal.LinearColor(1.0, 0.95, 0.88, 1.0))
    tinted = node(mat, unreal.MaterialExpressionMultiply, -100, 0)
    mel.connect_material_expressions(col, "", tinted, "A")
    mel.connect_material_expressions(tint, "", tinted, "B")
    # The terrain's vertex colour darkens the vehicle track and the trodden ground round the compound (white elsewhere).
    vc = node(mat, unreal.MaterialExpressionVertexColor, -100, -150)
    out = node(mat, unreal.MaterialExpressionMultiply, 60, 0)
    mel.connect_material_expressions(tinted, "", out, "A")
    mel.connect_material_expressions(vc, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    n = sample(mat, tex["T_Raid_Sand_N"], near, -900, 900, normal=True)
    mel.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = node(mat, unreal.MaterialExpressionConstant, -100, 300, r=0.93)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = node(mat, unreal.MaterialExpressionConstant, -100, 400, r=0.18)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("material " + path)


def mud_material(tex):
    """Tri-planar by the dominant axis of the surface normal, so walls, roofs and floors of scaled cubes all tile."""
    mat, path = fresh("M_ZS_RaidMud")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    scale = 330.0
    uv_z = world_uv(mat, "rg", scale, -1500, 0)      # floors / roofs
    uv_x = world_uv(mat, "gb", scale, -1500, 250)    # walls facing +-X
    uv_y = world_uv(mat, "rb", scale, -1500, 500)    # walls facing +-Y
    nrm = node(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 800)
    absn = node(mat, unreal.MaterialExpressionAbs, -1350, 800)
    mel.connect_material_expressions(nrm, "", absn, "")
    ax = node(mat, unreal.MaterialExpressionComponentMask, -1200, 750, r=True, g=False, b=False, a=False)
    az = node(mat, unreal.MaterialExpressionComponentMask, -1200, 900, r=False, g=False, b=True, a=False)
    mel.connect_material_expressions(absn, "", ax, "")
    mel.connect_material_expressions(absn, "", az, "")

    def sharpen(src, x, y):
        # (v - 0.5) * 8 + 0.5, clamped: a hard switch between projections with a thin blend.
        sub = node(mat, unreal.MaterialExpressionAdd, x, y, const_b=-0.5)
        mel.connect_material_expressions(src, "", sub, "A")
        mul = node(mat, unreal.MaterialExpressionMultiply, x + 120, y, const_b=8.0)
        mel.connect_material_expressions(sub, "", mul, "A")
        add = node(mat, unreal.MaterialExpressionAdd, x + 240, y, const_b=0.5)
        mel.connect_material_expressions(mul, "", add, "A")
        sat = node(mat, unreal.MaterialExpressionSaturate, x + 360, y)
        mel.connect_material_expressions(add, "", sat, "")
        return sat
    wx = sharpen(ax, -1050, 750)
    wz = sharpen(az, -1050, 900)

    def blend3(name, normal, y):
        sx = sample(mat, tex[name], uv_x, -900, y, normal)
        sy = sample(mat, tex[name], uv_y, -900, y + 220, normal)
        sz = sample(mat, tex[name], uv_z, -900, y + 440, normal)
        l1 = node(mat, unreal.MaterialExpressionLinearInterpolate, -550, y + 100)
        mel.connect_material_expressions(sy, "RGB", l1, "A")
        mel.connect_material_expressions(sx, "RGB", l1, "B")
        mel.connect_material_expressions(wx, "", l1, "Alpha")
        l2 = node(mat, unreal.MaterialExpressionLinearInterpolate, -400, y + 250)
        mel.connect_material_expressions(l1, "", l2, "A")
        mel.connect_material_expressions(sz, "RGB", l2, "B")
        mel.connect_material_expressions(wz, "", l2, "Alpha")
        return l2
    col = blend3("T_Raid_Mud_D", False, -700)
    tint = node(mat, unreal.MaterialExpressionVectorParameter, -400, -900, parameter_name="Tint",
                default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    out = node(mat, unreal.MaterialExpressionMultiply, -200, -700)
    mel.connect_material_expressions(col, "", out, "A")
    mel.connect_material_expressions(tint, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = node(mat, unreal.MaterialExpressionScalarParameter, -200, 300, parameter_name="Roughness", default_value=0.9)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = node(mat, unreal.MaterialExpressionConstant, -200, 400, r=0.15)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("material " + path)


def build_map():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    # In a commandlet delete_asset can leave the .umap on disk, and new_level then refuses (see create_bunker_map.py).
    if eal.does_asset_exist(MAP):
        eal.delete_asset(MAP)
    umap = os.path.join(zs.PROJECT_DIR, "Content", "ZS", "Maps", "L_Raid.umap")
    if os.path.exists(umap):
        os.remove(umap)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/ZS/Maps"], True)
    if not les.new_level(MAP):
        raise RuntimeError("new_level failed")
    # The drop-off, 240 m south of the compound, facing north (+X) toward it. The game mode moves the start as it needs.
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-24000, 0, 200), unreal.Rotator(0, 0, 0))
    ps.set_actor_label("RaidStart")
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(-10000, 8000, 300), unreal.Rotator(0, 0, 0))
    origin, extent = nav.get_actor_bounds(False)
    # Play area: the compound at the origin, the approach from the south, the extraction point to the east.
    target = unreal.Vector(17500, 16500, 2600)
    if extent.x <= 1:
        raise RuntimeError("the NavMesh bounds volume has no size")
    nav.set_actor_scale3d(unreal.Vector(target.x / extent.x, target.y / extent.y, target.z / extent.z))
    origin, extent = nav.get_actor_bounds(False)
    zs.log("Nav volume extent: %s at %s" % (extent, origin))
    world = unreal.EditorLevelLibrary.get_editor_world()
    ws = world.get_world_settings()
    ws.set_editor_property("default_game_mode", unreal.ZSGameMode_Raid)
    les.save_current_level()
    zs.log("Saved " + MAP)


def main():
    tex = import_textures()
    need = ["T_Raid_Sand_D", "T_Raid_Sand_N", "T_Raid_Mud_D", "T_Raid_Mud_N"]
    if all(k in tex for k in need):
        sand_material(tex)
        mud_material(tex)
    else:
        zs.log("MISSING raid textures: run Tools/Art/gen_raid_textures.py first")
    if not os.environ.get("ZS_RAID_SKIP_MAP"):
        build_map()


main()
