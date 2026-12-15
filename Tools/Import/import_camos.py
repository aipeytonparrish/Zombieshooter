"""Real camo patterns for the guns: the 10 tileable camo textures from the AAA Modular FPS Arms Pack (CGTrader), and
the overlay material that wraps them round a gun.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_camos.py" -unattended

Textures -> /Game/ZS_Imported/Camo/T_Camo_<Name>_Tile (git-ignored, derived from SourceArt/ThirdParty/FPSArms_CGTrader).
Material -> /Game/ZS/Materials/M_ZS_CamoTex, a translucent mesh overlay (UMeshComponent::SetOverlayMaterial).
  Params: Pattern (texture), Scale (tiles per cm), Tint (multiplies the pattern), Rough, Metal, Wear (how much of the
  gun's own edges show through).
  The pattern is box-projected in the mesh's pre-skinned space, so it stays put on the gun as it moves and on the
  magazine as it comes out, and wraps all six sides without stretching.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

mel = unreal.MaterialEditingLibrary
SRC = os.path.join(zs.SOURCE_ART, "FPSArms_CGTrader", "CGTrader", "Textures", "Camo Tiles")
DEST = zs.IMPORT_ROOT + "/Camo"
MAT = "/Game/ZS/Materials"

BOX_HLSL = r"""
float3 n = abs(normalize(N));
float3 w = n * n * n * n;
w /= (w.x + w.y + w.z + 1e-4);
float3 a = Texture2DSample(Tex, TexSampler, P.yz * S).rgb;
float3 b = Texture2DSample(Tex, TexSampler, P.xz * S).rgb;
float3 c = Texture2DSample(Tex, TexSampler, P.xy * S).rgb;
return a * w.x + b * w.y + c * w.z;
"""


def expr(mat, cls, x, y, **props):
    node = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        node.set_editor_property(k, v)
    return node


def link(a, b, pin="", out=""):
    mel.connect_material_expressions(a, out, b, pin)


def import_textures():
    first = None
    for f in sorted(os.listdir(SRC)):
        if not f.lower().endswith(".tga"):
            continue
        tex = zs.import_texture(os.path.join(SRC, f), DEST, "color")
        if tex:
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WEAPON)
            zs.eal.save_loaded_asset(tex)
            first = first or tex
            zs.log("camo texture " + tex.get_path_name())
    return first


def build_material(default_tex):
    path = MAT + "/M_ZS_CamoTex"
    if zs.eal.does_asset_exist(path):
        zs.eal.delete_asset(path)
    mat = zs.asset_tools.create_asset("M_ZS_CamoTex", MAT, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)   # forward-lit: every light, its channels respected (the icon studio needs it)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("used_with_static_lighting", False)

    # Pre-skinned position / normal only exist in the vertex shader: pass them through interpolators.
    raw_p = expr(mat, unreal.MaterialExpressionPreSkinnedPosition, -1600, 0)
    p = expr(mat, unreal.MaterialExpressionVertexInterpolator, -1400, 0)
    link(raw_p, p, "VS")
    raw_n = expr(mat, unreal.MaterialExpressionPreSkinnedNormal, -1600, 150)
    n = expr(mat, unreal.MaterialExpressionVertexInterpolator, -1400, 150)
    link(raw_n, n, "VS")
    tex = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1400, 300, parameter_name="Pattern")
    if default_tex:
        tex.set_editor_property("texture", default_tex)
    scale = expr(mat, unreal.MaterialExpressionScalarParameter, -1400, 450, parameter_name="Scale", default_value=0.035)

    c = expr(mat, unreal.MaterialExpressionCustom, -1100, 100)
    c.set_editor_property("code", BOX_HLSL)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    c.set_editor_property("description", "BoxCamo")
    inputs = []
    for nm in ("Tex", "P", "N", "S"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", nm)
        inputs.append(ci)
    c.set_editor_property("inputs", inputs)
    link(tex, c, "Tex")
    link(p, c, "P")
    link(n, c, "N")
    link(scale, c, "S")

    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -900, -150, parameter_name="Tint",
                default_value=unreal.LinearColor(1, 1, 1, 1))
    col = expr(mat, unreal.MaterialExpressionMultiply, -700, 0)
    link(c, col, "A")
    link(tint, col, "B")
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    metal = expr(mat, unreal.MaterialExpressionScalarParameter, -700, 200, parameter_name="Metal", default_value=0.0)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    rough = expr(mat, unreal.MaterialExpressionScalarParameter, -700, 300, parameter_name="Rough", default_value=0.62)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Wear: the paint thins on the edges facing the camera (a fresnel), so the gun's own metal reads through.
    fres = expr(mat, unreal.MaterialExpressionFresnel, -900, 450, exponent=3.0, base_reflect_fraction=0.0)
    wear = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 600, parameter_name="Wear", default_value=0.35)
    fw = expr(mat, unreal.MaterialExpressionMultiply, -700, 500)
    link(fres, fw, "A")
    link(wear, fw, "B")
    op = expr(mat, unreal.MaterialExpressionSubtract, -500, 500, const_a=0.97)
    link(fw, op, "B")
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(mat)
    zs.eal.save_loaded_asset(mat)
    zs.log("built " + path)


build_material(import_textures())
