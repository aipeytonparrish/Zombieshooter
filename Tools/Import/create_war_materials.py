"""1947's ground: European farmland at high resolution, from the owner's FC_CS_Nature pack and the KitBash3D World War 2 kit.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_war_materials.py" -unattended -nullrhi

Builds (ours, versioned) /Game/ZS/Materials/M_ZS_WarGround. AZSRaidTerrain uses it on the war theatre (AZSGameMode_War).
The terrain's vertex colour carries the masks:
  R = the dirt road (KB3D SoilGravel), G = the village's cobbles (KB3D CobblestoneDirt), B = brightness (0..1, x1.15).
Grass everywhere else (FC_CS_Nature T_Grass_03, 4 m tiles close up, ten times larger past 25 m, with clover ground in
wide patches so a field is not one carpet), the pack's rock on the steep hillsides. "Tint" multiplies the colour.
Pack textures are only read, never changed.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS/Materials"
NATURE = "/Game/FC_CS_Nature/Landscape/Textures"
KB = "/Game/worldwartwo/Textures"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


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


def world_uv(mat, scale, x, y):
    wp = node(mat, unreal.MaterialExpressionWorldPosition, x, y)
    mask = node(mat, unreal.MaterialExpressionComponentMask, x + 150, y, r=True, g=True, b=False, a=False)
    mel.connect_material_expressions(wp, "", mask, "")
    mul = node(mat, unreal.MaterialExpressionMultiply, x + 300, y, const_b=1.0 / scale)
    mel.connect_material_expressions(mask, "", mul, "A")
    return mul


def sampler_for(tex):
    cs = tex.get_editor_property("compression_settings")
    if cs == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, "normal"
    if cs == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, "packed"
    if not tex.get_editor_property("srgb"):
        return unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, "packed"
    return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "packed"


def sample(mat, tex, uv, x, y):
    s = node(mat, unreal.MaterialExpressionTextureSample, x, y, texture=tex)
    st, _ = sampler_for(tex)
    s.set_editor_property("sampler_type", st)
    mel.connect_material_expressions(uv, "", s, "UVs")
    return s


def normal_of(mat, s, kind, x, y, strength=1.0):
    """A tangent-space normal out of a sample: a normal map as it is, or a NAOR map's RG."""
    if kind == "normal":
        if strength == 1.0:
            return s, "RGB"
        flat = node(mat, unreal.MaterialExpressionConstant3Vector, x, y + 80, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
        l = node(mat, unreal.MaterialExpressionLinearInterpolate, x + 150, y, const_alpha=strength)
        mel.connect_material_expressions(flat, "", l, "A")
        mel.connect_material_expressions(s, "RGB", l, "B")
        return l, ""
    rg = node(mat, unreal.MaterialExpressionComponentMask, x, y, r=True, g=True, b=False, a=False)
    mel.connect_material_expressions(s, "", rg, "")
    m2 = node(mat, unreal.MaterialExpressionMultiply, x + 120, y, const_b=2.0)
    mel.connect_material_expressions(rg, "", m2, "A")
    s1 = node(mat, unreal.MaterialExpressionAdd, x + 240, y, const_b=-1.0)
    mel.connect_material_expressions(m2, "", s1, "A")
    if strength != 1.0:
        st = node(mat, unreal.MaterialExpressionMultiply, x + 300, y + 60, const_b=strength)
        mel.connect_material_expressions(s1, "", st, "A")
        s1 = st
    dz = node(mat, unreal.MaterialExpressionDeriveNormalZ, x + 360, y)
    mel.connect_material_expressions(s1, "", dz, "InXY")
    return dz, ""


def load(path):
    a = eal.load_asset(path)
    if not a:
        zs.log("MISSING " + path)
    return a


def lerp(mat, a, apin, b, bpin, alpha, alpha_pin, x, y):
    l = node(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, apin, l, "A")
    mel.connect_material_expressions(b, bpin, l, "B")
    mel.connect_material_expressions(alpha, alpha_pin, l, "Alpha")
    return l


def war_ground():
    grass_bc = load(NATURE + "/T_Grass_03_BC")
    grass_n = load(NATURE + "/T_Grass_03_NAOR")
    clover_bc = load(NATURE + "/T_CloverGround_02_BC")
    rock_bc = load(NATURE + "/T_Rock_04_BC")
    rock_n = load(NATURE + "/T_Rock_04_NAOR")
    soil_bc = load(KB + "/KB3D_WWT_SoilGravel_basecolor")
    soil_n = load(KB + "/KB3D_WWT_SoilGravel_normal")
    soil_arm = load(KB + "/KB3D_WWT_SoilGravel_arm")
    cob_bc = load(KB + "/KB3D_WWT_CobblestoneDirt_basecolor")
    cob_n = load(KB + "/KB3D_WWT_CobblestoneDirt_normal")
    if not (grass_bc and grass_n and soil_bc and cob_bc):
        zs.log("war ground: textures missing; not made")
        return
    mat, path = fresh("M_ZS_WarGround")

    # Distance: 0 inside 25 m, 1 past 85 m (the far tiles are ten times larger, the bumps flatten out).
    depth = node(mat, unreal.MaterialExpressionPixelDepth, -2600, -600)
    dsub = node(mat, unreal.MaterialExpressionAdd, -2450, -600, const_b=-2500.0)
    mel.connect_material_expressions(depth, "", dsub, "A")
    dmul = node(mat, unreal.MaterialExpressionMultiply, -2300, -600, const_b=1.0 / 6000.0)
    mel.connect_material_expressions(dsub, "", dmul, "A")
    fade = node(mat, unreal.MaterialExpressionSaturate, -2150, -600)
    mel.connect_material_expressions(dmul, "", fade, "")

    g_uv = world_uv(mat, 400.0, -2600, -300)
    g_uv_big = world_uv(mat, 4000.0, -2600, -150)
    g0 = sample(mat, grass_bc, g_uv, -2100, -300)
    g1 = sample(mat, grass_bc, g_uv_big, -2100, -150)
    grass = lerp(mat, g0, "RGB", g1, "RGB", fade, "", -1800, -250)
    if clover_bc:
        # Wide patches of clover ground through the grass (a noise at field scale).
        c_uv = world_uv(mat, 450.0, -2600, 0)
        c0 = sample(mat, clover_bc, c_uv, -2100, 0)
        noise = node(mat, unreal.MaterialExpressionNoise, -2100, 150, scale=0.00035, quality=1, levels=4,
                     output_min=-0.4, output_max=1.4, turbulence=True)
        wp = node(mat, unreal.MaterialExpressionWorldPosition, -2300, 150)
        mel.connect_material_expressions(wp, "", noise, "Position")
        nsat = node(mat, unreal.MaterialExpressionSaturate, -1950, 150)
        mel.connect_material_expressions(noise, "", nsat, "")
        nk = node(mat, unreal.MaterialExpressionMultiply, -1850, 150, const_b=0.55)
        mel.connect_material_expressions(nsat, "", nk, "A")
        grass = lerp(mat, grass, "", c0, "RGB", nk, "", -1650, -100)

    s_uv = world_uv(mat, 300.0, -2600, 400)
    soil = sample(mat, soil_bc, s_uv, -2100, 400)
    k_uv = world_uv(mat, 260.0, -2600, 700)
    cob = sample(mat, cob_bc, k_uv, -2100, 700)
    vc = node(mat, unreal.MaterialExpressionVertexColor, -1700, 600)
    col = lerp(mat, grass, "", soil, "RGB", vc, "R", -1450, 300)
    col = lerp(mat, col, "", cob, "RGB", vc, "G", -1300, 450)

    # Steep ground: the pack's rock.
    up = node(mat, unreal.MaterialExpressionVertexNormalWS, -1700, 1100)
    upz = node(mat, unreal.MaterialExpressionComponentMask, -1550, 1100, r=False, g=False, b=True, a=False)
    mel.connect_material_expressions(up, "", upz, "")
    steep = node(mat, unreal.MaterialExpressionOneMinus, -1400, 1100)
    mel.connect_material_expressions(upz, "", steep, "")
    sm = node(mat, unreal.MaterialExpressionMultiply, -1280, 1100, const_b=4.0)
    mel.connect_material_expressions(steep, "", sm, "A")
    slope = node(mat, unreal.MaterialExpressionSaturate, -1160, 1100)
    mel.connect_material_expressions(sm, "", slope, "")
    r_uv = world_uv(mat, 520.0, -2600, 1000)
    if rock_bc:
        rock = sample(mat, rock_bc, r_uv, -2100, 1000)
        col = lerp(mat, col, "", rock, "RGB", slope, "", -1100, 600)

    tint = node(mat, unreal.MaterialExpressionVectorParameter, -1000, -300, parameter_name="Tint",
                default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    tinted = node(mat, unreal.MaterialExpressionMultiply, -850, 200)
    mel.connect_material_expressions(col, "", tinted, "A")
    mel.connect_material_expressions(tint, "", tinted, "B")
    bright = node(mat, unreal.MaterialExpressionMultiply, -850, 400, const_b=1.15)
    mel.connect_material_expressions(vc, "B", bright, "A")
    out = node(mat, unreal.MaterialExpressionMultiply, -700, 250)
    mel.connect_material_expressions(tinted, "", out, "A")
    mel.connect_material_expressions(bright, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Normals: grass, road, cobbles, rock; flat far off.
    _, gk = sampler_for(grass_n)
    gn = sample(mat, grass_n, g_uv, -2100, 1400)
    nrm, npin = normal_of(mat, gn, gk, -1800, 1400, strength=0.7)
    rough_src = None
    if gk == "packed":
        rough_src = (gn, "A")
        ao = node(mat, unreal.MaterialExpressionLinearInterpolate, -800, 2300, const_b=1.0, const_alpha=0.35)
        mel.connect_material_expressions(gn, "B", ao, "A")
        mel.connect_material_property(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    if soil_n:
        _, sk = sampler_for(soil_n)
        sn = sample(mat, soil_n, s_uv, -2100, 1650)
        snrm, spin = normal_of(mat, sn, sk, -1800, 1650)
        nrm = lerp(mat, nrm, npin, snrm, spin, vc, "R", -1350, 1500)
        npin = ""
    if cob_n:
        _, ck = sampler_for(cob_n)
        cn = sample(mat, cob_n, k_uv, -2100, 1900)
        cnrm, cpin = normal_of(mat, cn, ck, -1800, 1900)
        nrm = lerp(mat, nrm, npin, cnrm, cpin, vc, "G", -1200, 1650)
        npin = ""
    if rock_n and rock_bc:
        _, rk = sampler_for(rock_n)
        rn = sample(mat, rock_n, r_uv, -2100, 2150)
        rnrm, rpin = normal_of(mat, rn, rk, -1800, 2150)
        nrm = lerp(mat, nrm, npin, rnrm, rpin, slope, "", -1050, 1800)
        npin = ""
    flat_n = node(mat, unreal.MaterialExpressionConstant3Vector, -1000, 2050, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    nfade = lerp(mat, nrm, npin, flat_n, "", fade, "", -800, 1900)
    mel.connect_material_property(nfade, "", unreal.MaterialProperty.MP_NORMAL)

    # Roughness: grass's own, the road's (KB3D arm: G), cobbles a little smoother.
    if rough_src:
        rg = node(mat, unreal.MaterialExpressionMultiply, -1500, 2450, const_b=1.05)
        mel.connect_material_expressions(rough_src[0], rough_src[1], rg, "A")
    else:
        rg = node(mat, unreal.MaterialExpressionConstant, -1500, 2450, r=0.92)
    if soil_arm:
        sa = sample(mat, soil_arm, s_uv, -2100, 2450)
        rg = lerp(mat, rg, "", sa, "G", vc, "R", -1300, 2450)
    cobr = node(mat, unreal.MaterialExpressionConstant, -1300, 2600, r=0.78)
    rg = lerp(mat, rg, "", cobr, "", vc, "G", -1150, 2500)
    rsat = node(mat, unreal.MaterialExpressionSaturate, -1000, 2500)
    mel.connect_material_expressions(rg, "", rsat, "")
    mel.connect_material_property(rsat, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = node(mat, unreal.MaterialExpressionConstant, -800, 2650, r=0.25)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("material %s (grass normal: %s)" % (path, gk))


war_ground()
