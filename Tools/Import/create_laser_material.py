"""M_ZS_Laser: unlit, additive glow for the laser sight's beam and dot. Params: Color (vector), Intensity (scalar).

Run: UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs path to this file> -unattended -nop4 -nosplash
"""
import unreal

DEST = "/Game/ZS/Materials"
NAME = "M_ZS_Laser"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

path = DEST + "/" + NAME
if eal.does_asset_exist(path):
    eal.delete_asset(path)
mat = tools.create_asset(NAME, DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("used_with_static_lighting", False)

color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.04, 0.02, 1.0))
inten = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 200)
inten.set_editor_property("parameter_name", "Intensity")
inten.set_editor_property("default_value", 6.0)
mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -250, 100)
mel.connect_material_expressions(color, "", mul, "A")
mel.connect_material_expressions(inten, "", mul, "B")
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mat)
eal.save_loaded_asset(mat)
unreal.log("ZSImport: made " + path)
