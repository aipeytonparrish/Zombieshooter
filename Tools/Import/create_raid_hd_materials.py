"""The desert raid's ground and walls at high resolution, from the owner's FC_CS_Nature pack (4K sand, rock and soil).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_raid_hd_materials.py" -unattended -nullrhi

Builds (ours, versioned) /Game/ZS/Materials/M_ZS_RaidSandHD and M_ZS_RaidMudHD. The game uses them when they exist
(zs.Raid.HDMaterials 1) and falls back to M_ZS_RaidSand / M_ZS_RaidMud (create_raid_assets.py), whose parameters these
keep: "Tint" on both, "Roughness" on the walls; the terrain's vertex colour still darkens the track.
  - Sand: the pack's 4K sand close up (every 3.8 m), the old dune-scale light and dark over it, the pack's rock on the
    steep hillsides, the pack's packed normal / AO / roughness. Past 25 m the sand and rock blend to the same textures
    twelve and ten times larger, and the bumps flatten out by 85 m: tiled every few metres across a dune a hundred
    metres off, under the low sun, they read as fish scales.
  - Walls: lime-and-mud plaster. The old plaster's stains (3.3 m), the colour pulled toward a pale clay, with the
    pack's fine stucco grain (T_Stone_01, 2.2 m) laid over them so the walls read sharp at arm's length, and long
    rain streaks down them; tri-planar like the old one. (The first version used the pack's pebbled sand as the grain,
    and its pebbles read as holes: the walls looked like sponge.)
The packed "NAOR" maps are sampled as whatever they were imported as (a normal map, or linear R G = normal X Y, B = AO,
A = roughness). Pack textures are only read, never changed.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS/Materials"
RAID_TEX = "/Game/ZS/Textures/Raid"
NATURE = "/Game/FC_CS_Nature/Landscape/Textures"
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


def world_uv(mat, comps, scale, x, y):
    wp = node(mat, unreal.MaterialExpressionWorldPosition, x, y)
    mask = node(mat, unreal.MaterialExpressionComponentMask, x + 150, y, r="r" in comps, g="g" in comps, b="b" in comps, a=False)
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


def packed_normal(mat, s, kind, x, y, strength=1.0):
    """A tangent-space normal out of a NAOR sample (or the sample itself if it is a normal map)."""
    if kind == "normal":
        return s, "RGB"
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


def sand_hd():
    sand_bc = load(NATURE + "/T_Sand_1_BC")
    sand_n = load(NATURE + "/T_Sand_1_NAOR")
    rock_bc = load(NATURE + "/T_Rock_04_BC")
    rock_n = load(NATURE + "/T_Rock_04_NAOR")
    var_tex = load(RAID_TEX + "/T_Raid_Sand_D")
    if not (sand_bc and sand_n and var_tex):
        return
    mat, path = fresh("M_ZS_RaidSandHD")
    near = world_uv(mat, "rg", 380.0, -1700, 0)
    far = world_uv(mat, "rg", 6100.0, -1700, 300)
    huge = world_uv(mat, "rg", 47000.0, -1700, 600)
    rock_uv = world_uv(mat, "rg", 520.0, -1700, 900)
    d_near0 = sample(mat, sand_bc, near, -1300, 0)
    # Distance: 0 inside 25 m, 1 past 85 m.
    depth = node(mat, unreal.MaterialExpressionPixelDepth, -2300, -300)
    dsub = node(mat, unreal.MaterialExpressionAdd, -2150, -300, const_b=-2500.0)
    mel.connect_material_expressions(depth, "", dsub, "A")
    dmul = node(mat, unreal.MaterialExpressionMultiply, -2000, -300, const_b=1.0 / 6000.0)
    mel.connect_material_expressions(dsub, "", dmul, "A")
    fade = node(mat, unreal.MaterialExpressionSaturate, -1850, -300)
    mel.connect_material_expressions(dmul, "", fade, "")
    near_big = world_uv(mat, "rg", 380.0 * 12.0, -1700, -450)
    d_near_big = sample(mat, sand_bc, near_big, -1300, -450)
    d_near = node(mat, unreal.MaterialExpressionLinearInterpolate, -1100, -150)
    mel.connect_material_expressions(d_near0, "RGB", d_near, "A")
    mel.connect_material_expressions(d_near_big, "RGB", d_near, "B")
    mel.connect_material_expressions(fade, "", d_near, "Alpha")
    d_far = sample(mat, var_tex, far, -1300, 300)
    d_huge = sample(mat, var_tex, huge, -1300, 600)
    # Dune-scale light and dark (brightness only), re-centred round 1, over the 4K sand.
    var = node(mat, unreal.MaterialExpressionMultiply, -1000, 450)
    mel.connect_material_expressions(d_far, "R", var, "A")
    mel.connect_material_expressions(d_huge, "R", var, "B")
    var_gain = node(mat, unreal.MaterialExpressionMultiply, -850, 450, const_b=2.7)
    mel.connect_material_expressions(var, "", var_gain, "A")
    col = node(mat, unreal.MaterialExpressionMultiply, -700, 100)
    mel.connect_material_expressions(d_near, "", col, "A")
    mel.connect_material_expressions(var_gain, "", col, "B")
    # Steep ground (the hills round the edge, the ridge's face): the pack's rock.
    up = node(mat, unreal.MaterialExpressionVertexNormalWS, -1300, 1200)
    upz = node(mat, unreal.MaterialExpressionComponentMask, -1150, 1200, r=False, g=False, b=True, a=False)
    mel.connect_material_expressions(up, "", upz, "")
    steep = node(mat, unreal.MaterialExpressionOneMinus, -1000, 1200)
    mel.connect_material_expressions(upz, "", steep, "")
    sm = node(mat, unreal.MaterialExpressionMultiply, -880, 1200, const_b=5.0)
    mel.connect_material_expressions(steep, "", sm, "A")
    slope = node(mat, unreal.MaterialExpressionSaturate, -760, 1200)
    mel.connect_material_expressions(sm, "", slope, "")
    base = col
    rock_s = None
    if rock_bc:
        rock_s0 = sample(mat, rock_bc, rock_uv, -1300, 900)
        rock_uv_big = world_uv(mat, "rg", 520.0 * 10.0, -1700, 1050)
        rock_s_big = sample(mat, rock_bc, rock_uv_big, -1300, 1050)
        rock_s = node(mat, unreal.MaterialExpressionLinearInterpolate, -1100, 950)
        mel.connect_material_expressions(rock_s0, "RGB", rock_s, "A")
        mel.connect_material_expressions(rock_s_big, "RGB", rock_s, "B")
        mel.connect_material_expressions(fade, "", rock_s, "Alpha")
        lr = node(mat, unreal.MaterialExpressionLinearInterpolate, -550, 300)
        mel.connect_material_expressions(col, "", lr, "A")
        mel.connect_material_expressions(rock_s, "", lr, "B")
        mel.connect_material_expressions(slope, "", lr, "Alpha")
        base = lr
    tint = node(mat, unreal.MaterialExpressionVectorParameter, -500, -250, parameter_name="Tint",
                default_value=unreal.LinearColor(1.0, 0.95, 0.88, 1.0))
    tinted = node(mat, unreal.MaterialExpressionMultiply, -300, 0)
    mel.connect_material_expressions(base, "", tinted, "A")
    mel.connect_material_expressions(tint, "", tinted, "B")
    vc = node(mat, unreal.MaterialExpressionVertexColor, -300, -150)
    out = node(mat, unreal.MaterialExpressionMultiply, -120, 0)
    mel.connect_material_expressions(tinted, "", out, "A")
    mel.connect_material_expressions(vc, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # Normal, AO, roughness from the packed map (sand; rock on the slopes).
    _, kind = sampler_for(sand_n)
    sn = sample(mat, sand_n, near, -1300, 1500)
    # (At full strength, with the low sun, the sand's pebbles stood up like coins laid on the ground: 60%, and their
    # contact shadow eased.)
    nrm, pin = packed_normal(mat, sn, kind, -1000, 1500, strength=0.6)
    if kind == "packed":
        # (The sample's own B and A pins: its first pin is RGB only, which has no alpha to mask.)
        ao_soft = node(mat, unreal.MaterialExpressionLinearInterpolate, -700, 1700, const_b=1.0, const_alpha=0.4)
        mel.connect_material_expressions(sn, "B", ao_soft, "A")
        mel.connect_material_property(ao_soft, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
        rough_mul = node(mat, unreal.MaterialExpressionMultiply, -850, 1850, const_b=1.05)
        mel.connect_material_expressions(sn, "A", rough_mul, "A")
        rsat = node(mat, unreal.MaterialExpressionSaturate, -700, 1850)
        mel.connect_material_expressions(rough_mul, "", rsat, "")
        mel.connect_material_property(rsat, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        rough = node(mat, unreal.MaterialExpressionConstant, -300, 1850, r=0.93)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if rock_n and rock_bc:
        _, rkind = sampler_for(rock_n)
        rn = sample(mat, rock_n, rock_uv, -1300, 2100)
        rnrm, rpin = packed_normal(mat, rn, rkind, -1000, 2100)
        ln = node(mat, unreal.MaterialExpressionLinearInterpolate, -500, 1600)
        mel.connect_material_expressions(nrm, pin, ln, "A")
        mel.connect_material_expressions(rnrm, rpin, ln, "B")
        mel.connect_material_expressions(slope, "", ln, "Alpha")
        nsrc, npin = ln, ""
    else:
        nsrc, npin = nrm, pin
    flat_n = node(mat, unreal.MaterialExpressionConstant3Vector, -500, 2300, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    nfade = node(mat, unreal.MaterialExpressionLinearInterpolate, -300, 1700)
    mel.connect_material_expressions(nsrc, npin, nfade, "A")
    mel.connect_material_expressions(flat_n, "", nfade, "B")
    mel.connect_material_expressions(fade, "", nfade, "Alpha")
    mel.connect_material_property(nfade, "", unreal.MaterialProperty.MP_NORMAL)
    spec = node(mat, unreal.MaterialExpressionConstant, -300, 2000, r=0.2)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("material %s (sand normal map: %s)" % (path, kind))


def mud_hd():
    mud_d = load(RAID_TEX + "/T_Raid_Mud_D")
    grain_bc = load(NATURE + "/T_Stone_01_BCD")
    grain_n = load(NATURE + "/T_Stone_01_NAOR")
    if not (mud_d and grain_bc and grain_n):
        return
    mat, path = fresh("M_ZS_RaidMudHD")
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    nrm_ws = node(mat, unreal.MaterialExpressionVertexNormalWS, -2000, 1400)
    absn = node(mat, unreal.MaterialExpressionAbs, -1850, 1400)
    mel.connect_material_expressions(nrm_ws, "", absn, "")
    ax = node(mat, unreal.MaterialExpressionComponentMask, -1700, 1350, r=True, g=False, b=False, a=False)
    az = node(mat, unreal.MaterialExpressionComponentMask, -1700, 1500, r=False, g=False, b=True, a=False)
    mel.connect_material_expressions(absn, "", ax, "")
    mel.connect_material_expressions(absn, "", az, "")

    def sharpen(src, x, y):
        sub = node(mat, unreal.MaterialExpressionAdd, x, y, const_b=-0.5)
        mel.connect_material_expressions(src, "", sub, "A")
        mul = node(mat, unreal.MaterialExpressionMultiply, x + 120, y, const_b=8.0)
        mel.connect_material_expressions(sub, "", mul, "A")
        add = node(mat, unreal.MaterialExpressionAdd, x + 240, y, const_b=0.5)
        mel.connect_material_expressions(mul, "", add, "A")
        sat = node(mat, unreal.MaterialExpressionSaturate, x + 360, y)
        mel.connect_material_expressions(add, "", sat, "")
        return sat
    wx = sharpen(ax, -1550, 1350)
    wz = sharpen(az, -1550, 1500)

    def blend3(tex, scale, y, pin="RGB"):
        uv_z = world_uv(mat, "rg", scale, -2000, y)
        uv_x = world_uv(mat, "gb", scale, -2000, y + 200)
        uv_y = world_uv(mat, "rb", scale, -2000, y + 400)
        sx = sample(mat, tex, uv_x, -1500, y)
        sy = sample(mat, tex, uv_y, -1500, y + 200)
        sz = sample(mat, tex, uv_z, -1500, y + 400)
        l1 = node(mat, unreal.MaterialExpressionLinearInterpolate, -1150, y + 100)
        mel.connect_material_expressions(sy, pin, l1, "A")
        mel.connect_material_expressions(sx, pin, l1, "B")
        mel.connect_material_expressions(wx, "", l1, "Alpha")
        l2 = node(mat, unreal.MaterialExpressionLinearInterpolate, -1000, y + 250)
        mel.connect_material_expressions(l1, "", l2, "A")
        mel.connect_material_expressions(sz, pin, l2, "B")
        mel.connect_material_expressions(wz, "", l2, "Alpha")
        return l2
    plaster_raw = blend3(mud_d, 330.0, -900)
    # Pale clay, not orange: most of the colour taken out of the old plaster, then a cool lime-wash beige multiplied in.
    pdesat = node(mat, unreal.MaterialExpressionDesaturation, -800, -900)
    mel.connect_material_expressions(plaster_raw, "", pdesat, "")
    frac = node(mat, unreal.MaterialExpressionConstant, -950, -800, r=0.6)
    mel.connect_material_expressions(frac, "", pdesat, "Fraction")
    clay = node(mat, unreal.MaterialExpressionConstant3Vector, -800, -760, constant=unreal.LinearColor(1.0, 0.9, 0.76, 1.0))
    plaster = node(mat, unreal.MaterialExpressionMultiply, -650, -860)
    mel.connect_material_expressions(pdesat, "", plaster, "A")
    mel.connect_material_expressions(clay, "", plaster, "B")
    grain = blend3(grain_bc, 220.0, -300)
    # The grain's brightness only, re-centred round 1 and softened (a stucco's grit, not holes).
    gdesat = node(mat, unreal.MaterialExpressionDesaturation, -800, -200)
    mel.connect_material_expressions(grain, "", gdesat, "")
    gmask = node(mat, unreal.MaterialExpressionComponentMask, -650, -200, r=True, g=False, b=False, a=False)
    mel.connect_material_expressions(gdesat, "", gmask, "")
    ggain = node(mat, unreal.MaterialExpressionMultiply, -500, -200, const_b=1.75)
    mel.connect_material_expressions(gmask, "", ggain, "A")
    gsoft = node(mat, unreal.MaterialExpressionLinearInterpolate, -380, -200, const_a=1.0, const_alpha=0.7)
    mel.connect_material_expressions(ggain, "", gsoft, "B")
    # Rain streaks: the stains again, stretched eight times down the height of the wall (darker runs under the roofs).
    wp = node(mat, unreal.MaterialExpressionWorldPosition, -2000, -1300)
    sx = node(mat, unreal.MaterialExpressionComponentMask, -1850, -1350, r=True, g=False, b=False, a=False)
    sy = node(mat, unreal.MaterialExpressionComponentMask, -1850, -1250, r=False, g=True, b=False, a=False)
    sz = node(mat, unreal.MaterialExpressionComponentMask, -1850, -1150, r=False, g=False, b=True, a=False)
    for m in (sx, sy, sz):
        mel.connect_material_expressions(wp, "", m, "")
    sxy = node(mat, unreal.MaterialExpressionAdd, -1700, -1300)
    mel.connect_material_expressions(sx, "", sxy, "A")
    mel.connect_material_expressions(sy, "", sxy, "B")
    su = node(mat, unreal.MaterialExpressionMultiply, -1560, -1300, const_b=1.0 / 260.0)
    mel.connect_material_expressions(sxy, "", su, "A")
    sv = node(mat, unreal.MaterialExpressionMultiply, -1560, -1150, const_b=1.0 / 2600.0)
    mel.connect_material_expressions(sz, "", sv, "A")
    suv = node(mat, unreal.MaterialExpressionAppendVector, -1420, -1250)
    mel.connect_material_expressions(su, "", suv, "A")
    mel.connect_material_expressions(sv, "", suv, "B")
    streak_s = sample(mat, mud_d, suv, -1250, -1250)
    smask = node(mat, unreal.MaterialExpressionComponentMask, -1000, -1250, r=True, g=False, b=False, a=False)
    mel.connect_material_expressions(streak_s, "RGB", smask, "")
    sgain = node(mat, unreal.MaterialExpressionMultiply, -860, -1250, const_b=1.45)
    mel.connect_material_expressions(smask, "", sgain, "A")
    streak = node(mat, unreal.MaterialExpressionLinearInterpolate, -720, -1250, const_a=1.0, const_alpha=0.55)
    mel.connect_material_expressions(sgain, "", streak, "B")
    col0 = node(mat, unreal.MaterialExpressionMultiply, -350, -700)
    mel.connect_material_expressions(plaster, "", col0, "A")
    mel.connect_material_expressions(gsoft, "", col0, "B")
    col = node(mat, unreal.MaterialExpressionMultiply, -250, -600)
    mel.connect_material_expressions(col0, "", col, "A")
    mel.connect_material_expressions(streak, "", col, "B")
    tint = node(mat, unreal.MaterialExpressionVectorParameter, -350, -900, parameter_name="Tint",
                default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    out = node(mat, unreal.MaterialExpressionMultiply, -150, -700)
    mel.connect_material_expressions(col, "", out, "A")
    mel.connect_material_expressions(tint, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # A gentle bump from the grain's normal, tri-planar like the colour. (One projection smeared into horizontal stripes
    # on the walls it ran edge-on to.)
    _, kind = sampler_for(grain_n)
    gn = blend3(grain_n, 220.0, 2000, pin="RGB")
    nrm, pin = packed_normal(mat, gn, kind, -800, 2000)
    flat = node(mat, unreal.MaterialExpressionConstant3Vector, -900, 2200, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    soft = node(mat, unreal.MaterialExpressionLinearInterpolate, -700, 2050, const_alpha=0.6)
    mel.connect_material_expressions(flat, "", soft, "A")
    mel.connect_material_expressions(nrm, pin, soft, "B")
    mel.connect_material_property(soft, "", unreal.MaterialProperty.MP_NORMAL)
    rough = node(mat, unreal.MaterialExpressionScalarParameter, -200, 300, parameter_name="Roughness", default_value=0.9)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = node(mat, unreal.MaterialExpressionConstant, -200, 400, r=0.15)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("material %s (grain normal map: %s)" % (path, kind))


sand_hd()
mud_hd()
