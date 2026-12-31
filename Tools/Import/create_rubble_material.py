"""1947's rubble: one material for every broken piece of the Post-Apocalyptic pack's rubble, the blast slabs and heaps.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_rubble_material.py" -unattended -nullrhi

Makes (ours, versioned) /Game/ZS/Materials/M_ZS_RubbleWorld. The pack's rubble pieces each came with a material of their
own (a pale green concrete, a building's wall texture over a smooth dome); the KitBash3D brick materials put on them
instead (their UVs are laid out for the kit's own meshes) came out stretched or one flat colour. This one ignores the
UVs: it projects the textures from the world on three sides (triplanar) - the valley's own mud brick and the pack's
concrete, mixed by a cloud noise - with brick dust settled on the tops. Packs are only read, never changed.
Parameters: Scale (cm the brick texture covers), Dust (0-1), Tint.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS/Materials"
KB = "/Game/worldwartwo/Textures"
PA = "/Game/PostApocalypticPack/Textures"
ATMOS = "/Game/EasyAtmos/Textures/systemTextures"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
FAILED = []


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


def sampler_for(tex):
    cs = tex.get_editor_property("compression_settings")
    if cs == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if cs == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    if cs == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        return unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE if not tex.get_editor_property("srgb") else unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE
    if not tex.get_editor_property("srgb"):
        return unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR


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


def rubble_world():
    brick_bc = load("/Game/ZS_Imported/Seal/Tiles/mudbrick_C")
    brick_n = load("/Game/ZS_Imported/Seal/Tiles/mudbrick_N")
    brick_arm = load("/Game/ZS_Imported/Seal/Tiles/mudbrick_ORH")
    conc_bc = load(PA + "/T_concrete_color")
    noise_t = load(ATMOS + "/T_smoothCloudsNoise_02_D")
    if not (brick_bc and brick_n and brick_arm and conc_bc):
        zs.log("rubble: textures missing; not made")
        return
    name = "M_ZS_RubbleWorld"
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = zs.asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_nanite", True)
    X = -3000

    # ---- The three projections' coordinates, and their weights from the surface's facing (sharpened, summing to 1).
    scale = node(mat, unreal.MaterialExpressionScalarParameter, X, -900, parameter_name="Scale", default_value=170.0)
    wp = node(mat, unreal.MaterialExpressionWorldPosition, X, -800)
    inv = node(mat, unreal.MaterialExpressionDivide, X + 150, -820, const_a=1.0)
    link(scale, "", inv, "B")
    wps = mul(mat, wp, "", inv, "", X + 300, -800)
    uv_x = mask(mat, wps, "", X + 450, -900, g=True, b=True)   # (seen from +-X: Y and Z)
    uv_y = mask(mat, wps, "", X + 450, -800, r=True, b=True)   # (seen from +-Y: X and Z)
    uv_z = mask(mat, wps, "", X + 450, -700, r=True, g=True)   # (from above: X and Y)

    vn = node(mat, unreal.MaterialExpressionVertexNormalWS, X, -500)
    ab = node(mat, unreal.MaterialExpressionAbs, X + 150, -500)
    link(vn, "", ab, "")
    pw = node(mat, unreal.MaterialExpressionPower, X + 300, -500, const_exponent=4.0)
    link(ab, "", pw, "Base")
    one3 = node(mat, unreal.MaterialExpressionConstant3Vector, X + 300, -400, constant=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    tot = node(mat, unreal.MaterialExpressionDotProduct, X + 450, -450)
    link(pw, "", tot, "A")
    link(one3, "", tot, "B")
    w = node(mat, unreal.MaterialExpressionDivide, X + 600, -500)
    link(pw, "", w, "A")
    link(tot, "", w, "B")
    wx = mask(mat, w, "", X + 750, -560, r=True)
    wy = mask(mat, w, "", X + 750, -500, g=True)
    wz = mask(mat, w, "", X + 750, -440, b=True)

    def tri(tex, y, pin="RGB"):
        """The texture from the three sides, blended by the weights."""
        outs = []
        for i, (uv, wt) in enumerate(((uv_x, wx), (uv_y, wy), (uv_z, wz))):
            s = node(mat, unreal.MaterialExpressionTextureSample, X + 1000, y + i * 160, texture=tex)
            s.set_editor_property("sampler_type", sampler_for(tex))
            link(uv, "", s, "UVs")
            outs.append(mul(mat, s, pin, wt, "", X + 1250, y + i * 160))
        a = add(mat, outs[0], "", outs[1], "", X + 1400, y + 60)
        return add(mat, a, "", outs[2], "", X + 1550, y + 120)

    brick = tri(brick_bc, -300)
    conc = tri(conc_bc, 250)
    nrm = tri(brick_n, 800)
    arm = tri(brick_arm, 1350)

    # ---- Brick or concrete: a slow cloud noise across the world (a heap is mostly one or the other, with patches).
    if noise_t:
        nuv = mask(mat, wp, "", X + 450, 1900, r=True, g=True)
        nuvs = node(mat, unreal.MaterialExpressionMultiply, X + 600, 1900, const_b=1.0 / 900.0)
        link(nuv, "", nuvs, "A")
        nz = node(mat, unreal.MaterialExpressionTextureSample, X + 1000, 1900, texture=noise_t)
        nz.set_editor_property("sampler_type", sampler_for(noise_t))
        link(nuvs, "", nz, "UVs")
        mix_src, mix_pin = nz, "R"
    else:
        mix_src = node(mat, unreal.MaterialExpressionConstant, X + 1000, 1900, r=0.5)
        mix_pin = ""
    mix_a = node(mat, unreal.MaterialExpressionMultiply, X + 1250, 1900, const_b=2.2)
    link(mix_src, mix_pin, mix_a, "A")
    mix_b = node(mat, unreal.MaterialExpressionAdd, X + 1400, 1900, const_b=-0.7)
    link(mix_a, "", mix_b, "A")
    mix = node(mat, unreal.MaterialExpressionSaturate, X + 1550, 1900)
    link(mix_b, "", mix, "")
    # (The concrete a little darker and cooler, the brick a touch dustier: the street's own greys and reds.)
    conc_t = node(mat, unreal.MaterialExpressionMultiply, X + 1750, 300, const_b=0.0)
    ctint = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1600, 400, constant=unreal.LinearColor(0.62, 0.62, 0.64, 1.0))
    link(conc, "", conc_t, "A")
    link(ctint, "", conc_t, "B")
    btint = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1600, -200, constant=unreal.LinearColor(0.86, 0.8, 0.76, 1.0))
    brick_t = mul(mat, brick, "", btint, "", X + 1750, -250)
    col = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2000, 0)
    link(brick_t, "", col, "A")
    link(conc_t, "", col, "B")
    link(mix, "", col, "Alpha")

    # ---- Dust settled on what faces up.
    nz_up = mask(mat, vn, "", X + 1750, 700, b=True)
    up_a = node(mat, unreal.MaterialExpressionMultiply, X + 1900, 700, const_b=2.5)
    link(nz_up, "", up_a, "A")
    up_b = node(mat, unreal.MaterialExpressionAdd, X + 2050, 700, const_b=-1.4)
    link(up_a, "", up_b, "A")
    up = node(mat, unreal.MaterialExpressionSaturate, X + 2200, 700)
    link(up_b, "", up, "")
    dust_amt = node(mat, unreal.MaterialExpressionScalarParameter, X + 2050, 800, parameter_name="Dust", default_value=0.4)
    dust_a = mul(mat, up, "", dust_amt, "", X + 2350, 720)
    # (0.36 / 0.32 / 0.28 at 0.55 read as snow on the big slabs in sunlight: a darker street dust.)
    dust_col = node(mat, unreal.MaterialExpressionConstant3Vector, X + 2200, 550, constant=unreal.LinearColor(0.16, 0.135, 0.11, 1.0))
    col2 = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2500, 100)
    link(col, "", col2, "A")
    link(dust_col, "", col2, "B")
    link(dust_a, "", col2, "Alpha")
    tint = node(mat, unreal.MaterialExpressionVectorParameter, X + 2500, 300, parameter_name="Tint", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    col3 = mul(mat, col2, "", tint, "", X + 2700, 150)
    mel.connect_material_property(col3, "", MP.MP_BASE_COLOR)

    # ---- Normal (the brick's, flattened under the dust and a little overall), roughness and occlusion from the ARM map.
    flat = node(mat, unreal.MaterialExpressionConstant3Vector, X + 1750, 950, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    keep = node(mat, unreal.MaterialExpressionLinearInterpolate, X + 2500, 900)
    link(nrm, "", keep, "A")
    link(flat, "", keep, "B")
    keep_a = node(mat, unreal.MaterialExpressionAdd, X + 2350, 1000, const_b=0.25)
    link(dust_a, "", keep_a, "A")
    link(keep_a, "", keep, "Alpha")
    mel.connect_material_property(keep, "", MP.MP_NORMAL)
    rough = mask(mat, arm, "", X + 1750, 1400, g=True)
    rough_up = node(mat, unreal.MaterialExpressionAdd, X + 1900, 1400, const_b=0.12)
    link(rough, "", rough_up, "A")
    rough_s = node(mat, unreal.MaterialExpressionSaturate, X + 2050, 1400)
    link(rough_up, "", rough_s, "")
    mel.connect_material_property(rough_s, "", MP.MP_ROUGHNESS)
    ao = mask(mat, arm, "", X + 1750, 1550, r=True)
    mel.connect_material_property(ao, "", MP.MP_AMBIENT_OCCLUSION)

    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path + (("; FAILED links: " + ", ".join(FAILED)) if FAILED else ""))


rubble_world()
