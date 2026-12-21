"""Round 6: the gutted shells, sharper up close.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_shell_hd.py" -unattended -nullrhi

The Post-Apocalyptic City pack's ruined buildings (the gutted shells along the 1947 street, the skyline) carry one 4K
atlas over a 30-47 m building: about 42 texels a metre, soft as you stand at them (textures.md, round 3). For each of the
pack's building materials (M_building1..10, only read) this makes, in /Game/ZS_Imported/Materials/Shell,
M_ZS_ShellHD_<material>: the same four textures on the same UVs, plus a fine concrete layer laid on in world space
(KitBash3D WW2's KB3D_WWT_ConcreteRoughLight, only read; 1.6 m tiles, projected on the wall's own plane - walls facing
east-west, walls facing north-south, floors), strongest within a few metres and gone by 30 m: the plaster's grain and
small bumps where the atlas has a smear. Its colour only moves the atlas's light and dark about their own level (the
detail's own average, from its smallest mip), so the buildings keep their colours. AZSWarTown puts them on the shells
(zs.War.ShellHD 1). Parameters: DetailAmount 0.55, DetailNormal 0.6, DetailTile 160 (cm).
Logs "[r6map]" lines.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS_Imported/Materials/Shell"
PA = "/Game/PostApocalypticPack"
KB = "/Game/worldwartwo/Textures"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
FAILED = []


def log(msg):
    unreal.log("[r6map] " + str(msg))


def node(mat, cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def link(a, apin, b, bpin):
    if not mel.connect_material_expressions(a, apin, b, bpin):
        FAILED.append("%s.%s -> %s.%s" % (a.get_class().get_name(), apin, b.get_class().get_name(), bpin))


def mask(mat, src, pin, x, y, r=False, g=False, b=False, a=False):
    m = node(mat, unreal.MaterialExpressionComponentMask, x, y, r=r, g=g, b=b, a=a)
    link(src, pin, m, "")
    return m


def binop(mat, cls, a, apin, b, bpin, x, y):
    m = node(mat, cls, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    return m


def lerp(mat, a, apin, b, bpin, alpha, alpha_pin, x, y):
    n = node(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    link(a, apin, n, "A")
    link(b, bpin, n, "B")
    link(alpha, alpha_pin, n, "Alpha")
    return n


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
    s.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    if uv is not None:
        link(uv, "", s, "UVs")
    return s


def shell_material(src_name, det_c, det_n):
    src = eal.load_asset(PA + "/Materials/" + src_name)
    if not src:
        return None
    n = src_name.replace("M_", "T_")
    tc = eal.load_asset(PA + "/Textures/%s_color" % n)
    tn = eal.load_asset(PA + "/Textures/%s_normal" % n)
    tr = eal.load_asset(PA + "/Textures/%s_roughness" % n)
    tm = eal.load_asset(PA + "/Textures/%s_metallic" % n)
    if not (tc and tn and tr):
        log("%s: textures missing (%s %s %s); skipped" % (src_name, tc, tn, tr))
        return None
    name = "M_ZS_ShellHD_" + src_name
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = zs.asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    for prop in ("two_sided", "blend_mode", "opacity_mask_clip_value"):
        try:
            mat.set_editor_property(prop, src.get_editor_property(prop))
        except Exception:
            pass
    X = -2600
    # ---- The building's own atlas (UV 0).
    bc = sample(mat, tc, None, X + 1400, -600)
    bn = sample(mat, tn, None, X + 1400, 200)
    br = sample(mat, tr, None, X + 1400, 500)
    bm = sample(mat, tm, None, X + 1400, 700) if tm else None
    # ---- Where the detail shows: 1 within ~7 m, gone by ~32 m.
    depth = node(mat, unreal.MaterialExpressionPixelDepth, X, -1200)
    nm = node(mat, unreal.MaterialExpressionMultiply, X + 150, -1200, const_b=-1.0 / 2500.0)
    link(depth, "", nm, "A")
    na = node(mat, unreal.MaterialExpressionAdd, X + 300, -1200, const_b=1.3)
    link(nm, "", na, "A")
    near = node(mat, unreal.MaterialExpressionSaturate, X + 450, -1200)
    link(na, "", near, "")
    # ---- World-space planar coordinates, the plane picked by the surface's own facing.
    tile = scalar(mat, "DetailTile", 160.0, X, -1050)
    wp = node(mat, unreal.MaterialExpressionWorldPosition, X, -950)
    wpt = binop(mat, unreal.MaterialExpressionDivide, wp, "", tile, "", X + 150, -950)
    wx = mask(mat, wpt, "", X + 300, -1000, r=True)
    wy = mask(mat, wpt, "", X + 300, -950, g=True)
    wz = mask(mat, wpt, "", X + 300, -900, b=True)
    uv_yz = binop(mat, unreal.MaterialExpressionAppendVector, wy, "", wz, "", X + 450, -1000)
    uv_xz = binop(mat, unreal.MaterialExpressionAppendVector, wx, "", wz, "", X + 450, -950)
    uv_xy = binop(mat, unreal.MaterialExpressionAppendVector, wx, "", wy, "", X + 450, -900)
    vn = node(mat, unreal.MaterialExpressionVertexNormalWS, X, -800)
    an = node(mat, unreal.MaterialExpressionAbs, X + 150, -800)
    link(vn, "", an, "")
    anx = mask(mat, an, "", X + 300, -850, r=True)
    any_ = mask(mat, an, "", X + 300, -800, g=True)
    anz = mask(mat, an, "", X + 300, -750, b=True)
    dxy = binop(mat, unreal.MaterialExpressionSubtract, anx, "", any_, "", X + 450, -850)
    dxy3 = node(mat, unreal.MaterialExpressionMultiply, X + 600, -850, const_b=3.0)
    link(dxy, "", dxy3, "A")
    dxyh = node(mat, unreal.MaterialExpressionAdd, X + 750, -850, const_b=0.5)
    link(dxy3, "", dxyh, "A")
    w_x = node(mat, unreal.MaterialExpressionSaturate, X + 900, -850)   # 1: the wall faces east-west -> (Y, Z)
    link(dxyh, "", w_x, "")
    z1 = node(mat, unreal.MaterialExpressionAdd, X + 450, -750, const_b=-0.55)
    link(anz, "", z1, "A")
    z2 = node(mat, unreal.MaterialExpressionMultiply, X + 600, -750, const_b=4.0)
    link(z1, "", z2, "A")
    w_z = node(mat, unreal.MaterialExpressionSaturate, X + 750, -750)   # 1: a floor or a ledge -> (X, Y)
    link(z2, "", w_z, "")
    # ---- The detail's colour and normal, three ways, blended.
    c_xz = sample(mat, det_c, uv_xz, X + 1050, -1100)
    c_yz = sample(mat, det_c, uv_yz, X + 1050, -950)
    c_xy = sample(mat, det_c, uv_xy, X + 1050, -800)
    c_w = lerp(mat, c_xz, "RGB", c_yz, "RGB", w_x, "", X + 1250, -1000)
    c_d = lerp(mat, c_w, "", c_xy, "RGB", w_z, "", X + 1400, -950)
    avg = sample(mat, det_c, uv_xz, X + 1050, -1250)
    avg.set_editor_property("mip_value_mode", unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
    avg.set_editor_property("const_mip_value", 16)
    lumw = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1250, -1250, constant=unreal.LinearColor(0.3, 0.59, 0.11, 1.0))
    lum_d = binop(mat, unreal.MaterialExpressionDotProduct, c_d, "", lumw, "", X + 1550, -950)
    lum_a = binop(mat, unreal.MaterialExpressionDotProduct, avg, "RGB", lumw, "", X + 1400, -1250)
    lum_a1 = node(mat, unreal.MaterialExpressionMax, X + 1550, -1250, const_b=0.02)
    link(lum_a, "", lum_a1, "A")
    ratio = binop(mat, unreal.MaterialExpressionDivide, lum_d, "", lum_a1, "", X + 1700, -1000)   # 1 = the detail's own level
    r1 = node(mat, unreal.MaterialExpressionAdd, X + 1850, -1000, const_b=-1.0)
    link(ratio, "", r1, "A")
    amt = scalar(mat, "DetailAmount", 0.55, X + 1700, -1150)
    k0 = binop(mat, unreal.MaterialExpressionMultiply, amt, "", near, "", X + 1850, -1150)
    k1 = binop(mat, unreal.MaterialExpressionMultiply, r1, "", k0, "", X + 2000, -1050)
    k2 = node(mat, unreal.MaterialExpressionAdd, X + 2150, -1050, const_b=1.0)
    link(k1, "", k2, "A")
    k3 = node(mat, unreal.MaterialExpressionClamp, X + 2300, -1050, min_default=0.45, max_default=1.7)
    link(k2, "", k3, "")
    col = binop(mat, unreal.MaterialExpressionMultiply, bc, "RGB", k3, "", X + 2450, -700)
    mel.connect_material_property(col, "", MP.MP_BASE_COLOR)
    # ---- Normal: the atlas's, with the detail's bumps added (scaled by DetailNormal and the distance) and renormalised.
    n_xz = sample(mat, det_n, uv_xz, X + 1050, -50)
    n_yz = sample(mat, det_n, uv_yz, X + 1050, 100)
    n_xy = sample(mat, det_n, uv_xy, X + 1050, 250)
    n_w = lerp(mat, n_xz, "RGB", n_yz, "RGB", w_x, "", X + 1250, 50)
    n_d = lerp(mat, n_w, "", n_xy, "RGB", w_z, "", X + 1400, 100)
    nd_xy = mask(mat, n_d, "", X + 1550, 100, r=True, g=True)
    namt = scalar(mat, "DetailNormal", 0.6, X + 1550, 0)
    nk = binop(mat, unreal.MaterialExpressionMultiply, namt, "", near, "", X + 1700, 0)
    nd_s = binop(mat, unreal.MaterialExpressionMultiply, nd_xy, "", nk, "", X + 1850, 100)
    b_xy = mask(mat, bn, "RGB", X + 1550, 250, r=True, g=True)
    b_z = mask(mat, bn, "RGB", X + 1550, 350, b=True)
    s_xy = binop(mat, unreal.MaterialExpressionAdd, b_xy, "", nd_s, "", X + 2000, 200)
    n3 = binop(mat, unreal.MaterialExpressionAppendVector, s_xy, "", b_z, "", X + 2150, 250)
    nn = node(mat, unreal.MaterialExpressionNormalize, X + 2300, 250)
    link(n3, "", nn, "")
    mel.connect_material_property(nn, "", MP.MP_NORMAL)
    mel.connect_material_property(br, "R", MP.MP_ROUGHNESS)
    if bm:
        mel.connect_material_property(bm, "R", MP.MP_METALLIC)
    # (Round 6, main: the town draws these on Nanite meshes; without the flag the game drew the default grid material on
    # building1, 2 and 9 - "missing usage flag Nanite! Default Material will be used in game.")
    mat.set_editor_property("used_with_nanite", True)
    mel.recompile_material(mat)
    eal.save_asset(path)
    log("made %s (two-sided %s, from %s)" % (path, mat.get_editor_property("two_sided"), src_name))
    return path


det_c = eal.load_asset(KB + "/KB3D_WWT_ConcreteRoughLight_basecolor")
det_n = eal.load_asset(KB + "/KB3D_WWT_ConcreteRoughLight_normal")
if not (det_c and det_n):
    log("detail textures missing (KB3D_WWT_ConcreteRoughLight): nothing made")
else:
    made = 0
    for i in range(1, 11):
        if shell_material("M_building%d" % i, det_c, det_n):
            made += 1
    log("shell HD materials: %d made" % made)
for f in FAILED:
    log("LINK FAILED " + f)
log("done (%d links failed)" % len(FAILED))
