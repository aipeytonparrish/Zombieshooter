"""M_ZS_ScreenBlood: the HUD's blood-on-the-lens splats (AZSHUD::DrawScreenBlood).

A UI-domain translucent material: Splat (colour texture) x Tint for colour, Mask (opacity texture) x Alpha for opacity.
The HUD feeds it the blood decal pack's splatter textures (/Game/textures/bs_N_color / bs_N_opacity) at run time, so this
tracked material doesn't reference the git-ignored pack; without the pack the HUD falls back to its plain shapes.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

PATH = "/Game/ZS/Materials"
NAME = "M_ZS_ScreenBlood"
full = PATH + "/" + NAME
if zs.eal.does_asset_exist(full):
    zs.eal.delete_asset(full)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mel = unreal.MaterialEditingLibrary
white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")

splat = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -150)
splat.set_editor_property("parameter_name", "Splat")
splat.set_editor_property("texture", white)
mask = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 200)
mask.set_editor_property("parameter_name", "Mask")
mask.set_editor_property("texture", white)
# (colour sampler: the white default must compile; the pack's linear masks just read a little denser)
tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, -300)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(0.55, 0.02, 0.02, 1))
alpha = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, 380)
alpha.set_editor_property("parameter_name", "Alpha")
alpha.set_editor_property("default_value", 1.0)

col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, -150)
mel.connect_material_expressions(splat, "RGB", col, "A")
mel.connect_material_expressions(tint, "", col, "B")
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
# Contrast on the mask: its faint grey border showed as the edge of a square.
cut = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -450, 200)
cut.set_editor_property("const_b", 0.14)
mel.connect_material_expressions(mask, "R", cut, "A")
gain = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 200)
gain.set_editor_property("const_b", 1.6)
mel.connect_material_expressions(cut, "", gain, "A")
sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -300, 200)
mel.connect_material_expressions(gain, "", sat, "")
op = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 250)
mel.connect_material_expressions(sat, "", op, "A")
mel.connect_material_expressions(alpha, "", op, "B")
mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(mat)
zs.eal.save_loaded_asset(mat)
zs.log("Created " + full)
