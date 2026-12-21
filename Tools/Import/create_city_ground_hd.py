"""1947's city ground, sharper: M_ZS_CityGround's masks and textures, without its blur in the middle distance.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_city_ground_hd.py" -unattended -nullrhi

Makes (ours, versioned) /Game/ZS_Imported/Materials/M_ZS_CityGroundHD, which AZSRaidTerrain puts on the war terrain
(zs.War.GroundHD 1; 0 = the first one, M_ZS_CityGround, which this script leaves alone). The same vertex-colour masks
(R cobbles, G brick dust and broken stone, B standing water), the same packs' textures, only read:

- No magnified copy far off. M_ZS_CityGround faded the mud from its 3.8 m tile into a 29 m one between 20 and 80 m, and
  flattened 70 % of every bump past 80 m: from a few metres out the street read as one smooth brown smear. Here the mud
  keeps its own fine tile at every distance (the mips and the 16x anisotropic filter keep it clean).
- Two mud layers against the repetition: the soil at 3.8 m and again turned a quarter and at 2.63 m (an odd ratio, so
  the two never line up), mixed by a cloud noise - no tile repeats where you can see it.
- Macro variation: broad patches a little darker and lighter (a 53 m noise, "MacroAmount"), so the square does not read
  as one flat colour.
- A detail layer at your feet: the soil's own normal and occlusion at 1.15 m, strongest within a few metres and gone by
  18 m ("DetailAmount"), less of it on the cobbles.
- Normals flattened only half and only far off (40 -> 140 m, where they would shimmer).
Parameters: Tint, WaterLevel, Ripple (as M_ZS_CityGround), MacroAmount (0.3), DetailAmount (0.6).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS_Imported/Materials"
NATURE = "/Game/FC_CS_Nature/Landscape/Textures"
KB = "/Game/worldwartwo/Textures"
RAIN = "/Game/EasyRain/System/SystemTextures/Puddles"
ATMOS = "/Game/EasyAtmos/Textures/systemTextures"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
FAILED = []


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


def link(a, apin, b, bpin):
    if not mel.connect_material_expressions(a, apin, b, bpin):
        FAILED.append("%s.%s -> %s.%s" % (a.get_class().get_name(), apin, b.get_class().get_name(), bpin))


def load(path):
    a = eal.load_asset(path)
    if not a:
        zs.log("MISSING " + path)
    return a


def mask(mat, src, pin, x, y, r=False, g=False, b=False, a=False):
    m = node(mat, unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=a)
    link(src, pin, m, "")
    return m


def mul(mat, a, apin, b, bpin, x, y):
    m = node(mat, unreal.MaterialExpressionMultiply, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    return m


def add(mat, a, apin, b, bpin, x, y):
    m = node(mat, unreal.MaterialExpressionAdd, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    return m


def lerp(mat, a, apin, b, bpin, alpha, alpha_pin, x, y):
    l = node(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    link(a, apin, l, "A")
    link(b, bpin, l, "B")
    link(alpha, alpha_pin, l, "Alpha")
    return l


def scalar(mat, name, val, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)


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
    # (Shared wrap samplers: more samples than M_ZS_CityGround, never near the 16-sampler limit.)
    s.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    if uv is not None:
        link(uv, "", s, "UVs")
    return s


def city_ground_hd():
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
    if not (mud_bc and mud_n and st_bc and st_n and cob_bc and cob_n and cob_arm and puddle_t and noise_t):
        zs.log("city ground HD: textures missing; not made")
        return
    mat, path = fresh("M_ZS_CityGroundHD")
    X = -4200

    # ---- Distances: "near" 1 at the feet .. 0 past 18 m (the detail layer); "far" 0 inside 40 m .. 1 past 140 m.
    depth = node(mat, unreal.MaterialExpressionPixelDepth, X, -1300)
    nm = node(mat, unreal.MaterialExpressionMultiply, X + 150, -1300, const_b=-1.0 / 1500.0)
    link(depth, "", nm, "A")
    na = node(mat, unreal.MaterialExpressionAdd, X + 300, -1300, const_b=1.2)
    link(nm, "", na, "A")
    near = node(mat, unreal.MaterialExpressionSaturate, X + 450, -1300)
    link(na, "", near, "")
    fa = node(mat, unreal.MaterialExpressionAdd, X + 150, -1200, const_b=-4000.0)
    link(depth, "", fa, "A")
    fm = node(mat, unreal.MaterialExpressionMultiply, X + 300, -1200, const_b=1.0 / 10000.0)
    link(fa, "", fm, "A")
    far = node(mat, unreal.MaterialExpressionSaturate, X + 450, -1200)
    link(fm, "", far, "")

    # ---- World coordinates.
    wp = node(mat, unreal.MaterialExpressionWorldPosition, X, -1000)
    xy = mask(mat, wp, "", X + 150, -1000, r=True, g=True)

    def wuv(scale, y, rot=False, off=None):
        m = node(mat, unreal.MaterialExpressionMultiply, X + 300, y, const_b=1.0 / scale)
        link(xy, "", m, "A")
        out = m
        if rot:
            # A quarter turn: (u, v) = (y, -x).
            u = mask(mat, m, "", X + 450, y, g=True)
            vx = mask(mat, m, "", X + 450, y + 50, r=True)
            v = node(mat, unreal.MaterialExpressionMultiply, X + 600, y + 50, const_b=-1.0)
            link(vx, "", v, "A")
            ap = node(mat, unreal.MaterialExpressionAppendVector, X + 750, y)
            link(u, "", ap, "A")
            link(v, "", ap, "B")
            out = ap
        if off:
            c = node(mat, unreal.MaterialExpressionConstant2Vector, X + 750, y + 80, r=off[0], g=off[1])
            out = add(mat, out, "", c, "", X + 900, y)
        return out

    def naor(s, x, y, rot=False):
        """A tangent-space normal out of an FC_CS_Nature NAOR map (RG = XY); turned back a quarter if sampled turned."""
        rg = mask(mat, s, "", x, y, r=True, g=True)
        m2 = node(mat, unreal.MaterialExpressionMultiply, x + 120, y, const_b=2.0)
        link(rg, "", m2, "A")
        s1 = node(mat, unreal.MaterialExpressionAdd, x + 240, y, const_b=-1.0)
        link(m2, "", s1, "A")
        xy2 = s1
        if rot:
            # (u, v) = (y, -x): the texture's X lies along the world's Y, its Y along -X -> world XY = (-ny, nx).
            ny = mask(mat, s1, "", x + 360, y, g=True)
            nx = mask(mat, s1, "", x + 360, y + 50, r=True)
            neg = node(mat, unreal.MaterialExpressionMultiply, x + 480, y, const_b=-1.0)
            link(ny, "", neg, "A")
            ap = node(mat, unreal.MaterialExpressionAppendVector, x + 600, y)
            link(neg, "", ap, "A")
            link(nx, "", ap, "B")
            xy2 = ap
        dz = node(mat, unreal.MaterialExpressionDeriveNormalZ, x + 720, y)
        link(xy2, "", dz, "InXY")
        return dz

    def noise(scale, off, y):
        s = sample(mat, noise_t, wuv(scale, y, off=off), X + 1100, y)
        return s

    # ---- The noises: the masks' wandering edges (17 m, as before), the two muds' mix (11 m), the broad patches (53 m).
    n_mask = noise(1700.0, None, 1500)
    n_ab = noise(1100.0, (0.31, 0.57), 1700)
    n_macro = noise(5300.0, (0.13, 0.77), 1900)
    # (A narrow seam between the two muds: blended half and half over a wide band they averaged into a smooth smear,
    # blurrier than either.)
    ab_s = node(mat, unreal.MaterialExpressionMultiply, X + 1350, 1700, const_b=10.0)
    link(n_ab, "R", ab_s, "A")
    ab_o = node(mat, unreal.MaterialExpressionAdd, X + 1500, 1700, const_b=-4.5)
    link(ab_s, "", ab_o, "A")
    ab = node(mat, unreal.MaterialExpressionSaturate, X + 1650, 1700)
    link(ab_o, "", ab, "")
    macro_amt = scalar(mat, "MacroAmount", 0.3, X + 1350, 2000)
    lo_m = node(mat, unreal.MaterialExpressionMultiply, X + 1500, 2000, const_b=-1.0)
    link(macro_amt, "", lo_m, "A")
    lo = node(mat, unreal.MaterialExpressionAdd, X + 1650, 2000, const_b=1.0)
    link(lo_m, "", lo, "A")
    hi_m = node(mat, unreal.MaterialExpressionMultiply, X + 1500, 2080, const_b=0.4)
    link(macro_amt, "", hi_m, "A")
    hi = node(mat, unreal.MaterialExpressionAdd, X + 1650, 2080, const_b=1.0)
    link(hi_m, "", hi, "A")
    macro = lerp(mat, lo, "", hi, "", n_macro, "R", X + 1800, 1950)

    # ---- Mud: the soil twice, at 3.8 m and turned at 2.63 m, mixed by the noise.
    uv_a = wuv(380.0, -800)
    uv_b = wuv(263.0, -650, rot=True, off=(0.37, 0.11))
    ma = sample(mat, mud_bc, uv_a, X + 1100, -800)
    mb0 = sample(mat, mud_bc, uv_b, X + 1100, -650)
    # The second layer: the same soil turned a quarter and at another scale, a shade darker ("LayerBTone"),
    # so the patches read as damper ground some metres across.
    tone = scalar(mat, "LayerBTone", 0.9, X + 1300, -520)
    mb_mix = mask(mat, mb0, "RGB", X + 1350, -650, r=True, g=True, b=True)
    mb = mul(mat, mb_mix, "", tone, "", X + 1450, -650)
    mud_mix = lerp(mat, ma, "RGB", mb, "", ab, "", X + 1500, -720)
    # The soil's own average (its smallest mip), and its detail pushed away from it ("MudContrast"): the soil is a soft,
    # low-contrast photo, and at a few metres its pebbles and leaves were lost in the haze and the grade.
    avg0 = sample(mat, mud_bc, uv_a, X + 1100, -950)
    avg0.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    avg0.set_editor_property("const_mip_value", 16)
    # (The pivot follows the layers: the second one toned, where it lies.)
    avg_b = mul(mat, avg0, "RGB", tone, "", X + 1350, -980)
    avg_rgb = lerp(mat, avg0, "RGB", avg_b, "", ab, "", X + 1450, -950)
    avg = avg0
    dev = node(mat, unreal.MaterialExpressionSubtract, X + 1650, -800)
    link(mud_mix, "", dev, "A")
    link(avg_rgb, "", dev, "B")
    contrast = scalar(mat, "MudContrast", 1.35, X + 1650, -900)
    dev_k = mul(mat, dev, "", contrast, "", X + 1800, -800)
    mud_c = add(mat, avg_rgb, "", dev_k, "", X + 1950, -800)
    # The detail layer's colour at your feet: the soil at 1.15 m, as a brightness ratio to its average (no hue shift).
    detail_amt = scalar(mat, "DetailAmount", 0.6, X + 1650, -1100)
    d_uv = wuv(115.0, 650, off=(0.5, 0.21))
    d_bc = sample(mat, mud_bc, d_uv, X + 1100, -1100)
    lw = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1300, -1050, constant=unreal.LinearColor(0.3, 0.59, 0.11, 1.0))
    d_l = node(mat, unreal.MaterialExpressionDotProduct, X + 1450, -1100)
    link(d_bc, "RGB", d_l, "A")
    link(lw, "", d_l, "B")
    a_l = node(mat, unreal.MaterialExpressionDotProduct, X + 1450, -1000)
    link(avg0, "RGB", a_l, "A")
    link(lw, "", a_l, "B")
    a_lm = node(mat, unreal.MaterialExpressionMax, X + 1600, -1000, const_b=0.02)
    link(a_l, "", a_lm, "A")
    ratio = node(mat, unreal.MaterialExpressionDivide, X + 1750, -1100)
    link(d_l, "", ratio, "A")
    link(a_lm, "", ratio, "B")
    ratio_lo = node(mat, unreal.MaterialExpressionMax, X + 1850, -1100, const_b=0.4)
    link(ratio, "", ratio_lo, "A")
    ratio_c = node(mat, unreal.MaterialExpressionMin, X + 1950, -1100, const_b=1.8)
    link(ratio_lo, "", ratio_c, "A")
    d_cw0 = mul(mat, detail_amt, "", near, "", X + 1900, -1000)
    d_cw = node(mat, unreal.MaterialExpressionMultiply, X + 2050, -1000, const_b=0.5)
    link(d_cw0, "", d_cw, "A")
    one_c = node(mat, unreal.MaterialExpressionConstant, X + 2050, -1150, r=1.0)
    d_f = lerp(mat, one_c, "", ratio_c, "", d_cw, "", X + 2200, -1100)
    mud_col = mul(mat, mud_c, "", d_f, "", X + 2350, -800)
    na_s = sample(mat, mud_n, uv_a, X + 1100, -500)
    nb_s = sample(mat, mud_n, uv_b, X + 1100, -350)
    mud_nrm = lerp(mat, naor(na_s, X + 1300, -500), "", naor(nb_s, X + 1300, -380, rot=True), "", ab, "", X + 2100, -450)
    mud_r = lerp(mat, na_s, "A", nb_s, "A", ab, "", X + 2100, -300)
    mud_ao = lerp(mat, na_s, "B", nb_s, "B", ab, "", X + 2100, -220)

    # ---- Brick dust and broken stone (as before), and the cobbles (as before).
    s_uv = wuv(260.0, -100)
    s0 = sample(mat, st_bc, s_uv, X + 1100, -100)
    sn = sample(mat, st_n, s_uv, X + 1100, 40)
    st_nrm = naor(sn, X + 1300, 40)
    st_tint = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1300, -160, constant=unreal.LinearColor(0.78, 0.66, 0.56, 1.0))
    st_col = mul(mat, s0, "RGB", st_tint, "", X + 1500, -120)
    c_uv = wuv(330.0, 250)
    c0 = sample(mat, cob_bc, c_uv, X + 1100, 250)
    cn = sample(mat, cob_n, c_uv, X + 1100, 390)
    ca = sample(mat, cob_arm, c_uv, X + 1100, 530)

    # ---- The masks: the vertex colours broken up by the noise, so edges wander and mud lies over the paving.
    vc = node(mat, unreal.MaterialExpressionVertexColor, X + 1100, 1000)

    def breakup(vpin, bias, gain, y):
        v14 = node(mat, unreal.MaterialExpressionMultiply, X + 1400, y, const_b=1.4)
        link(vc, vpin, v14, "A")
        inv = node(mat, unreal.MaterialExpressionOneMinus, X + 1400, y + 60)
        link(n_mask, "R", inv, "")
        invb = node(mat, unreal.MaterialExpressionMultiply, X + 1550, y + 60, const_b=bias)
        link(inv, "", invb, "A")
        sub = node(mat, unreal.MaterialExpressionSubtract, X + 1700, y)
        link(v14, "", sub, "A")
        link(invb, "", sub, "B")
        g = node(mat, unreal.MaterialExpressionMultiply, X + 1850, y, const_b=gain)
        link(sub, "", g, "A")
        sat = node(mat, unreal.MaterialExpressionSaturate, X + 2000, y)
        link(g, "", sat, "")
        return sat

    cob_w = breakup("R", 0.75, 3.0, 900)
    rub_w = breakup("G", 0.55, 2.2, 1200)

    # ---- Colour, normal, roughness and occlusion before the water.
    col1 = lerp(mat, mud_col, "", c0, "RGB", cob_w, "", X + 2400, -700)
    col2 = lerp(mat, col1, "", st_col, "", rub_w, "", X + 2600, -700)
    col2m = mul(mat, col2, "", macro, "", X + 2800, -700)
    nrm1 = lerp(mat, mud_nrm, "", cn, "RGB", cob_w, "", X + 2400, -400)
    nrm2 = lerp(mat, nrm1, "", st_nrm, "", rub_w, "", X + 2600, -400)
    r1 = lerp(mat, mud_r, "", ca, "G", cob_w, "", X + 2400, 100)
    r2 = lerp(mat, r1, "", sn, "A", rub_w, "", X + 2600, 100)
    ao1 = lerp(mat, mud_ao, "", ca, "R", cob_w, "", X + 2400, 250)
    ao2 = lerp(mat, ao1, "", sn, "B", rub_w, "", X + 2600, 250)

    # ---- The detail layer at your feet: the soil's normal and occlusion at 1.15 m.
    ds = sample(mat, mud_n, d_uv, X + 1100, 650)
    d_rg = mask(mat, ds, "", X + 1300, 650, r=True, g=True)
    d_m2 = node(mat, unreal.MaterialExpressionMultiply, X + 1450, 650, const_b=2.0)
    link(d_rg, "", d_m2, "A")
    d_s1 = node(mat, unreal.MaterialExpressionAdd, X + 1600, 650, const_b=-1.0)
    link(d_m2, "", d_s1, "A")
    zero = node(mat, unreal.MaterialExpressionConstant, X + 1600, 720, r=0.0)
    d_xy0 = node(mat, unreal.MaterialExpressionAppendVector, X + 1750, 650)
    link(d_s1, "", d_xy0, "A")
    link(zero, "", d_xy0, "B")
    # (Less on the cobbles: 1 - 0.6 x cobbles.)
    cob_less = node(mat, unreal.MaterialExpressionMultiply, X + 2400, 800, const_b=-0.6)
    link(cob_w, "", cob_less, "A")
    cob_keep = node(mat, unreal.MaterialExpressionAdd, X + 2550, 800, const_b=1.0)
    link(cob_less, "", cob_keep, "A")
    d_w0 = mul(mat, detail_amt, "", near, "", X + 2550, 700)
    d_w = mul(mat, d_w0, "", cob_keep, "", X + 2700, 720)
    d_add = mul(mat, d_xy0, "", d_w, "", X + 2850, 650)
    nrm_d = add(mat, nrm2, "", d_add, "", X + 3000, -400)
    # Occlusion: the detail's crevices darken a little (half the amount).
    d_ao_w = node(mat, unreal.MaterialExpressionMultiply, X + 2850, 760, const_b=0.5)
    link(d_w, "", d_ao_w, "A")
    one = node(mat, unreal.MaterialExpressionConstant, X + 2850, 840, r=1.0)
    d_ao = lerp(mat, one, "", ds, "B", d_ao_w, "", X + 3000, 800)
    ao3 = mul(mat, ao2, "", d_ao, "", X + 3150, 250)

    # ---- Standing water: Easy Rain's puddle mask inside the vertex colour's B (as before).
    p_uv = wuv(1500.0, 2300)
    pm = sample(mat, puddle_t, p_uv, X + 1100, 2300)
    pr = node(mat, unreal.MaterialExpressionAdd, X + 1400, 2300)
    link(pm, "R", pr, "A")
    link(vc, "B", pr, "B")
    wl = scalar(mat, "WaterLevel", 1.12, X + 1400, 2400)
    sub = node(mat, unreal.MaterialExpressionSubtract, X + 1550, 2300)
    link(pr, "", sub, "A")
    link(wl, "", sub, "B")
    pg = node(mat, unreal.MaterialExpressionMultiply, X + 1700, 2300, const_b=9.0)
    link(sub, "", pg, "A")
    puddle = node(mat, unreal.MaterialExpressionSaturate, X + 1850, 2300)
    link(pg, "", puddle, "")
    sub2 = node(mat, unreal.MaterialExpressionSubtract, X + 1550, 2450, const_b=0.0)
    link(pr, "", sub2, "A")
    wl2 = node(mat, unreal.MaterialExpressionAdd, X + 1400, 2500, const_b=-0.3)
    link(wl, "", wl2, "A")
    link(wl2, "", sub2, "B")
    pg2 = node(mat, unreal.MaterialExpressionMultiply, X + 1700, 2450, const_b=2.5)
    link(sub2, "", pg2, "A")
    wet = node(mat, unreal.MaterialExpressionSaturate, X + 1850, 2450)
    link(pg2, "", wet, "")

    wet_dark = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 3000, 2350, const_a=1.0, const_b=0.5)
    link(wet, "", wet_dark, "Alpha")
    col3 = mul(mat, col2m, "", wet_dark, "", X + 3200, -700)
    water_col = node(mat, unreal.MaterialExpressionMultiply, X + 3200, -560, const_b=0.12)
    link(col3, "", water_col, "A")
    col4 = lerp(mat, col3, "", water_col, "", puddle, "", X + 3400, -650)
    tint = node(mat, unreal.MaterialExpressionVectorParameter, X + 3400, -500, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    col5 = mul(mat, col4, "", tint, "", X + 3600, -650)
    mel.connect_material_property(col5, "", MP.MP_BASE_COLOR)

    # Normal: half flattened far off, flat water with a slow wind ripple.
    flat = node(mat, unreal.MaterialExpressionConstant3Vector, X + 3000, -250, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    far_h = node(mat, unreal.MaterialExpressionMultiply, X + 3000, -180, const_b=0.5)
    link(far, "", far_h, "A")
    nrm3 = lerp(mat, nrm_d, "", flat, "", far_h, "", X + 3200, -400)
    if ripple_t:
        r_uv = wuv(420.0, 2650)
        pan = node(mat, unreal.MaterialExpressionPanner, X + 1000, 2650, speed_x=0.012, speed_y=0.007)
        link(r_uv, "", pan, "Coordinate")
        rip = sample(mat, ripple_t, pan, X + 1100, 2700)
        rip_soft = lerp(mat, flat, "", rip, "RGB", scalar(mat, "Ripple", 0.18, X + 1300, 2800), "", X + 3200, 2650)
        nrm4 = lerp(mat, nrm3, "", rip_soft, "", puddle, "", X + 3400, -400)
    else:
        nrm4 = lerp(mat, nrm3, "", flat, "", puddle, "", X + 3400, -400)
    mel.connect_material_property(nrm4, "", MP.MP_NORMAL)

    # Roughness: damp all over, wet in the fringe, water near zero (as before).
    damp = node(mat, unreal.MaterialExpressionMultiply, X + 3000, 100, const_b=0.82)
    link(r2, "", damp, "A")
    wet_r = node(mat, unreal.MaterialExpressionMultiply, X + 3000, 180, const_b=0.42)
    link(r2, "", wet_r, "A")
    r3 = lerp(mat, damp, "", wet_r, "", wet, "", X + 3200, 100)
    r4 = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 3400, 100, const_b=0.035)
    link(r3, "", r4, "A")
    link(puddle, "", r4, "Alpha")
    mel.connect_material_property(r4, "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ao3, "", MP.MP_AMBIENT_OCCLUSION)
    spec = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 3400, 400, const_a=0.42, const_b=0.6)
    link(puddle, "", spec, "Alpha")
    mel.connect_material_property(spec, "", MP.MP_SPECULAR)

    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


city_ground_hd()
for f in FAILED:
    zs.log("LINK FAILED " + f)
zs.log("done (%d links failed)" % len(FAILED))
