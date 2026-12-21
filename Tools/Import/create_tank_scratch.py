"""1947: a round's scratch on a tank's armour - paint scraped back to bright steel, not a dark hole.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/create_tank_scratch.py" -unattended -nullrhi

Makes (ours) /Game/ZS_Imported/Materials/M_ZS_TankScratch, a deferred decal AZSWarTank lays where a round strikes
(zs.Tank.Scratch 1; 0 = the old bullet hole, /Game/ZS/Materials/MI_ZS_BulletHole). The packs' textures are only read.

The decal's UV: U across the round's path, V along it (AZSWarTank turns the decal's Y along the path and draws it out for
a round that glanced, so a glancing round leaves a long streak and one straight on a short gouge).
- Shape: an oval (the decal's own UV) with a ragged edge from a grunge mask.
- Inside: bare steel, light, in streaks along the path - a scratch texture drawn out along V.
- A narrow bright rim at the edge (the paint's broken lip catching the light), no dark core; "Pit" (set per hit, for a
  round straight on) darkens only the very centre.
Parameters: Tint, Opacity, Metal, Rough, Pit, Seed (moves the textures per mark), Streaks/Grunge/Fine (textures:
Bunker T_Grunge03_Mask streaks, T_Grunge02_Mask edge, NYC RustScratches0047_5_S fine lines), FineAmount,
StreakTile (U, V tiling of the streaks), StreakContrast, StreakInvert, Jag (how ragged the edge), Rim.

export_candidates() (not called now; it was used once to pick these) writes the candidate pack textures to
Saved/TankScratch/*.png to look at (only read). The shape and colour are worked out in Custom nodes (plain HLSL): a graph
of Add nodes on a vector parameter failed to compile for SM6 (float3 + float2).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

MAT_DIR = "/Game/ZS_Imported/Materials"
NAME = "M_ZS_TankScratch"
SCRATCH = "/Game/UndergroundBunker/Textures/T_Grunge03_Mask"     # long light streaks one way (along V)
GRUNGE = "/Game/UndergroundBunker/Textures/T_Grunge02_Mask"      # cloudy, fine-edged: the ragged edge
FINE = "/Game/NYC_PostApoc/PostApocNY/Textures/RustScratches0047_5_S"   # fine scratch lines (set as a normal map: R read)
CANDIDATES = [
    "/Game/NYC_PostApoc/PostApocNY/Textures/RustScratches0047_5_S",
    "/Game/NYC_PostApoc/PostApocNY/Textures/RustScratches0047_5_S1",
    "/Game/UndergroundBunker/Textures/T_Grunge02_Mask",
    "/Game/UndergroundBunker/Textures/T_Grunge03_Mask",
    "/Game/UndergroundBunker/Textures/T_Grunge06_Mask",
    "/Game/UndergroundBunker/Textures/T_Grunge12_Mask",
]
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "TankScratch")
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


def op(mat, cls, a, apin, b, bpin, x, y):
    m = node(mat, cls, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    return m


def opc(mat, cls, a, apin, const_b, x, y):
    m = node(mat, cls, x, y, const_b=const_b)
    link(a, apin, m, "A")
    return m


def one(mat, cls, a, apin, x, y, **props):
    m = node(mat, cls, x, y, **props)
    link(a, apin, m, "")
    return m


def lerp(mat, a, apin, b, bpin, alpha, alpha_pin, x, y):
    m = node(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    link(a, apin, m, "A")
    link(b, bpin, m, "B")
    link(alpha, alpha_pin, m, "Alpha")
    return m


def scalar(mat, name, val, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val)


def sampler_for(tex):
    cs = tex.get_editor_property("compression_settings")
    srgb = tex.get_editor_property("srgb")
    if cs == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if cs == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    if cs in (unreal.TextureCompressionSettings.TC_GRAYSCALE, unreal.TextureCompressionSettings.TC_ALPHA):
        return unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
    return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR


def tex_param(mat, name, tex, uv, x, y):
    s = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y, parameter_name=name, texture=tex)
    s.set_editor_property("sampler_type", sampler_for(tex))
    link(uv, "", s, "UVs")
    return s


def export_candidates():
    if not os.path.isdir(OUT):
        os.makedirs(OUT)
    for path in CANDIDATES:
        t = eal.load_asset(path)
        if not t:
            zs.log("MISSING " + path)
            continue
        zs.log("%s: %dx%d, %s, srgb %s" % (path, t.blueprint_get_size_x(), t.blueprint_get_size_y(),
                                           t.get_editor_property("compression_settings"), t.get_editor_property("srgb")))
        task = unreal.AssetExportTask()
        task.set_editor_property("object", t)
        task.set_editor_property("filename", os.path.join(OUT, path.split("/")[-1] + ".png"))
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        task.set_editor_property("exporter", unreal.TextureExporterPNG())
        ok = unreal.Exporter.run_asset_export_task(task)
        zs.log("exported %s: %s" % (path, ok))


def custom(mat, x, y, code, out_type, names):
    c = node(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out_type)
    ins = []
    for n in names:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    return c


# The shape, the streaks and the rim, written out (one place, the types plain): C in -1..1 across the mark, D its
# distance from the middle; EDGE ~1 inside, ~0 at the ragged edge; S the streak value, light where the steel shows.
COMMON = """
float2 C = (UV - 0.5) * 2.0;
float D = length(C);
float EDGE = (1.0 - D) + (G - 0.5) * Jag;
float BORDER = saturate((1.0 - max(abs(C.x), abs(C.y))) * 6.0);
float SHAPE = saturate((EDGE - 0.12) * 4.0) * BORDER;
float RIM = saturate(1.0 - abs(EDGE - 0.2) * 7.0) * BORDER;
float S0 = lerp(S, 1.0 - S, Invert);
S0 = saturate((S0 - 0.5) * Contrast + 0.5);
float FL = saturate(((1.0 - F) - 0.3) * 2.5) * FineAmount;
S0 = max(S0, FL);
float PIT = saturate(1.0 - D * 4.5);
PIT = PIT * PIT * Pit;
"""
NAMES = ["UV", "G", "S", "F", "Jag", "Invert", "Contrast", "FineAmount", "Pit"]


def tank_scratch():
    scratch = eal.load_asset(SCRATCH)
    grunge = eal.load_asset(GRUNGE)
    fine_t = eal.load_asset(FINE)
    if not (scratch and grunge and fine_t):
        zs.log("tank scratch: textures missing; not made")
        return
    path = MAT_DIR + "/" + NAME
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = zs.asset_tools.create_asset(NAME, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    X = -2400
    F2 = unreal.CustomMaterialOutputType.CMOT_FLOAT2
    F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
    F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3

    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, X, 0)
    seed = scalar(mat, "Seed", 0.0, X, 150)
    tile = node(mat, unreal.MaterialExpressionVectorParameter, X, 300, parameter_name="StreakTile",
                default_value=unreal.LinearColor(2.4, 0.45, 0, 0))
    # The three textures' UVs: streaks drawn out along V (few along, many across), the edge at the mark's scale, the
    # fine lines a little drawn out; each moved by the mark's seed.
    uv_s = custom(mat, X + 300, 300, "return UV * float2(Tile.r, Tile.g) + Seed * float2(0.37, 0.71);", F2, ["UV", "Tile", "Seed"])
    link(uv, "", uv_s, "UV")
    link(tile, "", uv_s, "Tile")
    link(seed, "", uv_s, "Seed")
    uv_g = custom(mat, X + 300, 100, "return UV * 0.8 + Seed * float2(0.53, 0.29);", F2, ["UV", "Seed"])
    link(uv, "", uv_g, "UV")
    link(seed, "", uv_g, "Seed")
    uv_f = custom(mat, X + 300, 500, "return UV * float2(1.3, 0.6) + Seed * float2(0.21, 0.83);", F2, ["UV", "Seed"])
    link(uv, "", uv_f, "UV")
    link(seed, "", uv_f, "Seed")
    g = tex_param(mat, "Grunge", grunge, uv_g, X + 700, 100)
    s = tex_param(mat, "Streaks", scratch, uv_s, X + 700, 300)
    f = tex_param(mat, "Fine", fine_t, uv_f, X + 700, 500)   # (a normal map: its R comes back as R*2-1)

    params = {
        "Jag": scalar(mat, "Jag", 0.45, X + 700, 800),
        "Invert": scalar(mat, "StreakInvert", 0.0, X + 700, 880),
        "Contrast": scalar(mat, "StreakContrast", 1.6, X + 700, 960),
        "FineAmount": scalar(mat, "FineAmount", 0.7, X + 700, 1040),
        "Pit": scalar(mat, "Pit", 0.0, X + 700, 1120),
    }

    def wire(c):
        link(uv, "", c, "UV")
        link(g, "R", c, "G")
        link(s, "R", c, "S")
        link(f, "R", c, "F")
        for k, v in params.items():
            link(v, "", c, k)

    # Colour: steel, lighter in the streaks, brighter at the lip, darker only in a straight-on round's pit; x Tint.
    col = custom(mat, X + 1200, 0, COMMON + """
float3 COL = lerp(float3(0.46, 0.46, 0.45), float3(0.86, 0.85, 0.82), S0) + RIM * Rim;
COL *= (1.0 - 0.75 * PIT);
return saturate(COL * Tint.rgb);
""", F3, NAMES + ["Rim", "Tint"])
    wire(col)
    link(scalar(mat, "Rim", 0.6, X + 1000, 1200), "", col, "Rim")
    link(node(mat, unreal.MaterialExpressionVectorParameter, X + 1000, 1300, parameter_name="Tint",
              default_value=unreal.LinearColor(1.3, 1.3, 1.26, 1)), "", col, "Tint")
    mel.connect_material_property(col, "", MP.MP_BASE_COLOR)

    # Opacity: the patch, a little patchy in the streaks, the lip solid.
    opa = custom(mat, X + 1200, 400, COMMON + "return max(lerp(0.6, 1.0, S0), RIM) * SHAPE * Opacity;", F1, NAMES + ["Opacity"])
    wire(opa)
    link(scalar(mat, "Opacity", 1.0, X + 1000, 1400), "", opa, "Opacity")
    mel.connect_material_property(opa, "", MP.MP_OPACITY)

    # Bare steel: metallic, fairly smooth, smoother at the lip, rough in the pit.
    rou = custom(mat, X + 1200, 800, COMMON + "return saturate(Rough - 0.15 * RIM + 0.45 * PIT);", F1, NAMES + ["Rough"])
    wire(rou)
    link(scalar(mat, "Rough", 0.38, X + 1000, 1500), "", rou, "Rough")
    mel.connect_material_property(rou, "", MP.MP_ROUGHNESS)
    mel.connect_material_property(scalar(mat, "Metal", 0.45, X + 1000, 1600), "", MP.MP_METALLIC)

    mel.recompile_material(mat)
    eal.save_asset(path)
    zs.log("made " + path)


tank_scratch()
for f_ in FAILED:
    zs.log("LINK FAILED " + f_)
zs.log("tank scratch done (%d links failed)" % len(FAILED))
