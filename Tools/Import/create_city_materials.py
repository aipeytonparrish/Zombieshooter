"""1947's city: the ground, the smoke, the standing water. Built from textures in the owner's packs (only read, never changed).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_city_materials.py" -unattended -nullrhi

Makes (ours, versioned) in /Game/ZS/Materials:
  M_ZS_CityGround  the war terrain (AZSRaidTerrain in 1947). Vertex colour: R = cobbles (KB3D CobblestoneDirt),
                   G = brick dust and broken stone (FC_CS_Nature Stone_01), B = where water may stand. Mud (FC_CS_Nature
                   SoilGround_02) everywhere else. Inside B, Easy Rain's puddle mask cuts the puddles' shapes: near-black,
                   mirror-smooth water with a slow wind ripple, a dark wet fringe round each. "Tint" multiplies the colour.
  M_ZS_SmokePuff   one puff of a smoke plume (AZSWarSmoke's instanced cards). Unlit translucent. Easy Atmos's 8 x 8 smoke
                   flipbook. Per-instance custom data: 0 = opacity, 1 = how lit (0 shadowed .. 1 sunlit), 2 = fire glow
                   from below, 3 = flipbook frame (0..63). Parameters: Shadow, Lit, Glow colours.
  M_ZS_Water       still water in the shell holes: near-black, mirror-smooth, a faint ripple.
  M_ZS_Cable       sagging tram and telephone wire: dark, a little oily.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS/Materials"
NATURE = "/Game/FC_CS_Nature/Landscape/Textures"
KB = "/Game/worldwartwo/Textures"
RAIN = "/Game/EasyRain/System/SystemTextures/Puddles"
ATMOS = "/Game/EasyAtmos/Textures/systemTextures"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty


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


FAILED = []


def link(a, apin, b, bpin):
    if not mel.connect_material_expressions(a, apin, b, bpin):
        FAILED.append("%s.%s -> %s.%s" % (a.get_class().get_name(), apin, b.get_class().get_name(), bpin))


def load(path):
    a = eal.load_asset(path)
    if not a:
        zs.log("MISSING " + path)
    return a


def world_uv(mat, scale, x, y, pan=None):
    wp = node(mat, unreal.MaterialExpressionWorldPosition, x, y)
    mask = node(mat, unreal.MaterialExpressionComponentMask, x + 150, y, r=True, g=True, b=False, a=False)
    link(wp, "", mask, "")
    mul = node(mat, unreal.MaterialExpressionMultiply, x + 300, y, const_b=1.0 / scale)
    link(mask, "", mul, "A")
    if pan:
        p = node(mat, unreal.MaterialExpressionPanner, x + 450, y, speed_x=pan[0], speed_y=pan[1])
        link(mul, "", p, "Coordinate")
        return p
    return mul


def sample(mat, tex, uv, x, y):
    s = node(mat, unreal.MaterialExpressionTextureSample, x, y, texture=tex)
    cs = tex.get_editor_property("compression_settings")
    if cs == unreal.TextureCompressionSettings.TC_NORMALMAP:
        st = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    elif cs == unreal.TextureCompressionSettings.TC_MASKS:
        st = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    elif cs == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        st = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE if not tex.get_editor_property("srgb") else unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE
    elif not tex.get_editor_property("srgb"):
        st = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    else:
        st = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    s.set_editor_property("sampler_type", st)
    if uv is not None:
        link(uv, "", s, "UVs")
    return s


def naor_normal(mat, s, x, y, strength=1.0):
    """A tangent-space normal out of an FC_CS_Nature NAOR map (RG = the normal's XY, B = AO, A = roughness)."""
    rg = node(mat, unreal.MaterialExpressionComponentMask, x, y, r=True, g=True, b=False, a=False)
    link(s, "", rg, "")
    m2 = node(mat, unreal.MaterialExpressionMultiply, x + 120, y, const_b=2.0 * strength)
    link(rg, "", m2, "A")
    s1 = node(mat, unreal.MaterialExpressionAdd, x + 240, y, const_b=-1.0 * strength)
    link(m2, "", s1, "A")
    dz = node(mat, unreal.MaterialExpressionDeriveNormalZ, x + 360, y)
    link(s1, "", dz, "InXY")
    return dz


def lerp(mat, a, apin, b, bpin, alpha, alpha_pin, x, y):
    l = node(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    link(a, apin, l, "A")
    link(b, bpin, l, "B")
    link(alpha, alpha_pin, l, "Alpha")
    return l


def scalar(mat, name, val, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)


def mul(mat, a, apin, b, bpin, x, y):
    m = node(mat, unreal.MaterialExpressionMultiply, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    return m


def city_ground():
    mud_bc = load(NATURE + "/T_SoilGround_02_BC")
    mud_n = load(NATURE + "/T_SoilGround_02_NAOR")
    st_bc = load(NATURE + "/T_Stone_01_BCD")
    st_n = load(NATURE + "/T_Stone_01_NAOR")
    cob_bc = load(KB + "/KB3D_WWT_CobblestoneDirt_basecolor")
    cob_n = load(KB + "/KB3D_WWT_CobblestoneDirt_normal")
    cob_arm = load(KB + "/KB3D_WWT_CobblestoneDirt_arm")
    noise_t = load(ATMOS + "/T_smoothCloudsNoise_02_D")
    puddle_t = load(RAIN + "/T_GlobalPuddleMask_01")
    ripple_t = load(RAIN + "/T_PuddleWind_01_N")
    if not (mud_bc and mud_n and st_bc and st_n and cob_bc and cob_n and cob_arm and puddle_t):
        zs.log("city ground: textures missing; not made")
        return
    mat, path = fresh("M_ZS_CityGround")
    X = -3400

    # Distance fade: 0 inside 20 m, 1 past 80 m (bigger mud tiles far off, the bumps flattened).
    depth = node(mat, unreal.MaterialExpressionPixelDepth, X, -900)
    dsub = node(mat, unreal.MaterialExpressionAdd, X + 150, -900, const_b=-2000.0)
    link(depth, "", dsub, "A")
    dmul = node(mat, unreal.MaterialExpressionMultiply, X + 300, -900, const_b=1.0 / 6000.0)
    link(dsub, "", dmul, "A")
    fade = node(mat, unreal.MaterialExpressionSaturate, X + 450, -900)
    link(dmul, "", fade, "")

    # ---- The three grounds.
    m_uv = world_uv(mat, 380.0, X, -700)
    m_uv_big = world_uv(mat, 2900.0, X, -560)
    m0 = sample(mat, mud_bc, m_uv, X + 600, -700)
    m1 = sample(mat, mud_bc, m_uv_big, X + 600, -560)
    mud_col = lerp(mat, m0, "RGB", m1, "RGB", fade, "", X + 900, -640)
    mn = sample(mat, mud_n, m_uv, X + 600, -420)
    mud_nrm = naor_normal(mat, mn, X + 900, -420)

    s_uv = world_uv(mat, 260.0, X, -200)
    s0 = sample(mat, st_bc, s_uv, X + 600, -200)
    sn = sample(mat, st_n, s_uv, X + 600, -60)
    st_nrm = naor_normal(mat, sn, X + 900, -60)
    # (The stone a little warmer and darker: brick dust over it.)
    st_tint = node(mat, unreal.MaterialExpressionConstant3Vector, X + 900, -260, constant=unreal.LinearColor(0.78, 0.66, 0.56, 1.0))
    st_col = mul(mat, s0, "RGB", st_tint, "", X + 1100, -220)

    c_uv = world_uv(mat, 330.0, X, 200)
    c0 = sample(mat, cob_bc, c_uv, X + 600, 200)
    cn = sample(mat, cob_n, c_uv, X + 600, 340)
    ca = sample(mat, cob_arm, c_uv, X + 600, 480)

    # ---- The masks: the vertex colours broken up by a cloud noise, so edges wander and mud lies over the paving.
    vc = node(mat, unreal.MaterialExpressionVertexColor, X, 800)
    if noise_t:
        n_uv = world_uv(mat, 1700.0, X, 950)
        nz = sample(mat, noise_t, n_uv, X + 600, 950)
        noise_pin = (nz, "R")
    else:
        nz = node(mat, unreal.MaterialExpressionConstant, X + 600, 950, r=0.5)
        noise_pin = (nz, "")

    def breakup(vpin, bias, gain, y):
        # saturate((V * 1.4 - (1 - noise) * bias) * gain)
        v14 = node(mat, unreal.MaterialExpressionMultiply, X + 900, y, const_b=1.4)
        link(vc, vpin, v14, "A")
        inv = node(mat, unreal.MaterialExpressionOneMinus, X + 900, y + 60)
        link(noise_pin[0], noise_pin[1], inv, "")
        invb = node(mat, unreal.MaterialExpressionMultiply, X + 1050, y + 60, const_b=bias)
        link(inv, "", invb, "A")
        sub = node(mat, unreal.MaterialExpressionSubtract, X + 1200, y)
        link(v14, "", sub, "A")
        link(invb, "", sub, "B")
        g = node(mat, unreal.MaterialExpressionMultiply, X + 1350, y, const_b=gain)
        link(sub, "", g, "A")
        sat = node(mat, unreal.MaterialExpressionSaturate, X + 1500, y)
        link(g, "", sat, "")
        return sat

    cob_w = breakup("R", 0.75, 3.0, 700)
    rub_w = breakup("G", 0.55, 2.2, 1100)

    # ---- Colour, normal and roughness of the ground before the water.
    col1 = lerp(mat, mud_col, "", c0, "RGB", cob_w, "", X + 1800, -500)
    col2 = lerp(mat, col1, "", st_col, "", rub_w, "", X + 2000, -500)
    nrm1 = lerp(mat, mud_nrm, "", cn, "RGB", cob_w, "", X + 1800, -100)
    nrm2 = lerp(mat, nrm1, "", st_nrm, "", rub_w, "", X + 2000, -100)
    r1 = lerp(mat, mn, "A", ca, "G", cob_w, "", X + 1800, 250)
    r2 = lerp(mat, r1, "", sn, "A", rub_w, "", X + 2000, 250)
    ao1 = lerp(mat, mn, "B", ca, "R", cob_w, "", X + 1800, 400)
    ao2 = lerp(mat, ao1, "", sn, "B", rub_w, "", X + 2000, 400)

    # ---- Standing water: Easy Rain's puddle mask inside the vertex colour's B.
    p_uv = world_uv(mat, 1500.0, X, 1400)
    pm = sample(mat, puddle_t, p_uv, X + 600, 1400)
    pr = node(mat, unreal.MaterialExpressionAdd, X + 900, 1400)
    link(pm, "R", pr, "A")
    link(vc, "B", pr, "B")
    wl = scalar(mat, "WaterLevel", 1.12, X + 900, 1500)
    sub = node(mat, unreal.MaterialExpressionSubtract, X + 1050, 1400)
    link(pr, "", sub, "A")
    link(wl, "", sub, "B")
    pg = node(mat, unreal.MaterialExpressionMultiply, X + 1200, 1400, const_b=9.0)
    link(sub, "", pg, "A")
    puddle = node(mat, unreal.MaterialExpressionSaturate, X + 1350, 1400)
    link(pg, "", puddle, "")
    # (The wet fringe: the same, lower and softer.)
    sub2 = node(mat, unreal.MaterialExpressionSubtract, X + 1050, 1550, const_b=0.0)
    link(pr, "", sub2, "A")
    wl2 = node(mat, unreal.MaterialExpressionAdd, X + 900, 1600, const_b=-0.3)
    link(wl, "", wl2, "A")
    link(wl2, "", sub2, "B")
    pg2 = node(mat, unreal.MaterialExpressionMultiply, X + 1200, 1550, const_b=2.5)
    link(sub2, "", pg2, "A")
    wet = node(mat, unreal.MaterialExpressionSaturate, X + 1350, 1550)
    link(pg2, "", wet, "")

    # Colour: wet ground darker, water near black (it is all reflection).
    wet_dark = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2200, 1450, const_a=1.0, const_b=0.5)
    link(wet, "", wet_dark, "Alpha")
    col3 = mul(mat, col2, "", wet_dark, "", X + 2400, -500)
    water_col = node(mat, unreal.MaterialExpressionMultiply, X + 2400, -360, const_b=0.12)
    link(col3, "", water_col, "A")
    col4 = lerp(mat, col3, "", water_col, "", puddle, "", X + 2600, -450)
    tint = node(mat, unreal.MaterialExpressionVectorParameter, X + 2600, -300, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    col5 = mul(mat, col4, "", tint, "", X + 2800, -450)
    mel.connect_material_property(col5, "", MP.MP_BASE_COLOR)

    # Normal: flattened far off, flat water with a slow wind ripple.
    flat = node(mat, unreal.MaterialExpressionConstant3Vector, X + 2200, -40, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    fade_n = node(mat, unreal.MaterialExpressionMultiply, X + 2200, 40, const_b=0.7)
    link(fade, "", fade_n, "A")
    nrm3 = lerp(mat, nrm2, "", flat, "", fade_n, "", X + 2400, -100)
    if ripple_t:
        r_uv = world_uv(mat, 420.0, X + 1600, 1750, pan=(0.012, 0.007))
        rip = sample(mat, ripple_t, r_uv, X + 2100, 1750)
        rip_soft = lerp(mat, flat, "", rip, "RGB", scalar(mat, "Ripple", 0.18, X + 2100, 1900), "", X + 2400, 1750)
        nrm4 = lerp(mat, nrm3, "", rip_soft, "", puddle, "", X + 2600, -100)
    else:
        nrm4 = lerp(mat, nrm3, "", flat, "", puddle, "", X + 2600, -100)
    mel.connect_material_property(nrm4, "", MP.MP_NORMAL)

    # Roughness: damp all over, wet in the fringe, water near zero.
    damp = node(mat, unreal.MaterialExpressionMultiply, X + 2200, 250, const_b=0.82)
    link(r2, "", damp, "A")
    wet_r = node(mat, unreal.MaterialExpressionMultiply, X + 2200, 330, const_b=0.42)
    link(r2, "", wet_r, "A")
    r3 = lerp(mat, damp, "", wet_r, "", wet, "", X + 2400, 250)
    r4 = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2600, 250, const_b=0.035)
    link(r3, "", r4, "A")
    link(puddle, "", r4, "Alpha")
    mel.connect_material_property(r4, "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ao2, "", MP.MP_AMBIENT_OCCLUSION)
    spec = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2600, 520, const_a=0.42, const_b=0.6)
    link(puddle, "", spec, "Alpha")
    mel.connect_material_property(spec, "", MP.MP_SPECULAR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


def smoke_puff():
    tex = load(ATMOS + "/T_flipbookSmoke_01")
    if not tex:
        return
    mat, path = fresh("M_ZS_SmokePuff")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    X = -2000
    cd = [node(mat, unreal.MaterialExpressionPerInstanceCustomData, X, 200 * i, data_index=i) for i in range(4)]
    # The flipbook frame: UV = (uv + (frame mod 8, floor(frame / 8))) / 8.
    tc = node(mat, unreal.MaterialExpressionTextureCoordinate, X, -400)
    fr = node(mat, unreal.MaterialExpressionFloor, X + 200, 600)
    link(cd[3], "", fr, "")
    col_i = node(mat, unreal.MaterialExpressionFmod, X + 350, 600)
    link(fr, "", col_i, "A")
    eight = node(mat, unreal.MaterialExpressionConstant, X + 200, 700, r=8.0)
    link(eight, "", col_i, "B")
    row_d = node(mat, unreal.MaterialExpressionDivide, X + 350, 700, const_b=8.0)
    link(fr, "", row_d, "A")
    row_i = node(mat, unreal.MaterialExpressionFloor, X + 500, 700)
    link(row_d, "", row_i, "")
    off = node(mat, unreal.MaterialExpressionAppendVector, X + 650, 650)
    link(col_i, "", off, "A")
    link(row_i, "", off, "B")
    uvo = node(mat, unreal.MaterialExpressionAdd, X + 800, -300)
    link(tc, "", uvo, "A")
    link(off, "", uvo, "B")
    uv = node(mat, unreal.MaterialExpressionDivide, X + 950, -300, const_b=8.0)
    link(uvo, "", uv, "A")
    s = sample(mat, tex, uv, X + 1150, -300)
    # Density: the puff's brightness (white smoke on black), a little boosted.
    dens = node(mat, unreal.MaterialExpressionMultiply, X + 1450, -200, const_b=1.35)
    link(s, "R", dens, "A")
    dens_s = node(mat, unreal.MaterialExpressionSaturate, X + 1600, -200)
    link(dens, "", dens_s, "")
    op = mul(mat, dens_s, "", cd[0], "", X + 1750, -150)
    # Soft where it meets walls and the ground (the depth behind it less its own, over 3.5 m), gone right at the camera.
    pdepth = node(mat, unreal.MaterialExpressionPixelDepth, X + 1750, 0)
    sdepth = node(mat, unreal.MaterialExpressionSceneDepth, X + 1750, -300)
    gap = node(mat, unreal.MaterialExpressionSubtract, X + 1900, -300)
    link(sdepth, "", gap, "A")
    link(pdepth, "", gap, "B")
    gapm = node(mat, unreal.MaterialExpressionMultiply, X + 2050, -300, const_b=1.0 / 350.0)
    link(gap, "", gapm, "A")
    gaps = node(mat, unreal.MaterialExpressionSaturate, X + 2200, -300)
    link(gapm, "", gaps, "")
    df = mul(mat, op, "", gaps, "", X + 2350, -250)
    near = node(mat, unreal.MaterialExpressionAdd, X + 1900, 0, const_b=-150.0)
    link(pdepth, "", near, "A")
    nearm = node(mat, unreal.MaterialExpressionMultiply, X + 2050, 0, const_b=1.0 / 700.0)
    link(near, "", nearm, "A")
    nears = node(mat, unreal.MaterialExpressionSaturate, X + 2200, 0)
    link(nearm, "", nears, "")
    op2 = mul(mat, df, "", nears, "", X + 2350, -100)
    mel.connect_material_property(op2, "", MP.MP_OPACITY)
    # Colour: shadowed to sunlit by the puff's own light (custom data 1) and the texture's shading, fire glow below.
    sh = node(mat, unreal.MaterialExpressionVectorParameter, X + 1300, 250, parameter_name="Shadow", default_value=unreal.LinearColor(0.05, 0.046, 0.043, 1))
    lt = node(mat, unreal.MaterialExpressionVectorParameter, X + 1300, 400, parameter_name="Lit", default_value=unreal.LinearColor(0.55, 0.48, 0.41, 1))
    shade = mul(mat, s, "G", cd[1], "", X + 1450, 550)
    c = lerp(mat, sh, "", lt, "", shade, "", X + 1650, 350)
    gl = node(mat, unreal.MaterialExpressionVectorParameter, X + 1300, 750, parameter_name="Glow", default_value=unreal.LinearColor(3.0, 1.1, 0.3, 1))
    gk = mul(mat, gl, "", cd[2], "", X + 1650, 750)
    gkd = mul(mat, gk, "", dens_s, "", X + 1800, 750)
    e = node(mat, unreal.MaterialExpressionAdd, X + 2000, 500)
    link(c, "", e, "A")
    link(gkd, "", e, "B")
    mel.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


def water():
    ripple_t = load(RAIN + "/T_PuddleWind_01_N")
    mat, path = fresh("M_ZS_Water")
    X = -1200
    bc = node(mat, unreal.MaterialExpressionConstant3Vector, X, -200, constant=unreal.LinearColor(0.012, 0.011, 0.009, 1))
    mel.connect_material_property(bc, "", MP.MP_BASE_COLOR)
    r = node(mat, unreal.MaterialExpressionConstant, X, -50, r=0.03)
    mel.connect_material_property(r, "", MP.MP_ROUGHNESS)
    sp = node(mat, unreal.MaterialExpressionConstant, X, 30, r=0.6)
    mel.connect_material_property(sp, "", MP.MP_SPECULAR)
    if ripple_t:
        uv = world_uv(mat, 380.0, X - 600, 200, pan=(0.01, 0.006))
        rip = sample(mat, ripple_t, uv, X, 200)
        flat = node(mat, unreal.MaterialExpressionConstant3Vector, X, 380, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
        l = lerp(mat, flat, "", rip, "RGB", node(mat, unreal.MaterialExpressionConstant, X, 460, r=0.15), "", X + 250, 250)
        mel.connect_material_property(l, "", MP.MP_NORMAL)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


def cable():
    mat, path = fresh("M_ZS_Cable")
    bc = node(mat, unreal.MaterialExpressionConstant3Vector, -600, -100, constant=unreal.LinearColor(0.02, 0.019, 0.018, 1))
    mel.connect_material_property(bc, "", MP.MP_BASE_COLOR)
    r = node(mat, unreal.MaterialExpressionConstant, -600, 50, r=0.45)
    mel.connect_material_property(r, "", MP.MP_ROUGHNESS)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


city_ground()
smoke_puff()
water()
cable()
for f in FAILED:
    zs.log("LINK FAILED " + f)
zs.log("done (%d links failed)" % len(FAILED))
