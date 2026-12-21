"""Our own scorch decal for explosions (versioned: /Game/ZS/Materials/M_ZS_Scorch).

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/create_blast_materials.py"

A deferred decal, translucent: soot black in a rough ring, darkest in the middle, fading out to its edge in a ragged
line (engine noise), a little rougher than the ground. ZSBlast.cpp lays it under grenades and shells and fades it out.
Parameters: Darkness (how black, 0..1) and Opacity (the whole mark's strength).
"""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
PATH = "/Game/ZS/Materials/M_ZS_Scorch"
LOG = []


def X(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


if eal.does_asset_exist(PATH):
    eal.delete_asset(PATH)
mat = tools.create_asset("M_ZS_Scorch", "/Game/ZS/Materials", unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

# Radial: 1 in the middle, 0 at the edge: 1 - saturate((|uv*2-1| - 0.3) / 0.7), squared for a soft rim.
uv = X(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
half = X(unreal.MaterialExpressionConstant2Vector, -1400, 150)
half.set_editor_property("r", 0.5); half.set_editor_property("g", 0.5)
sub = X(unreal.MaterialExpressionSubtract, -1200, 50)
mel.connect_material_expressions(uv, "", sub, "A"); mel.connect_material_expressions(half, "", sub, "B")
ln = X(unreal.MaterialExpressionLength, -1050, 50)
mel.connect_material_expressions(sub, "", ln, "")
two = X(unreal.MaterialExpressionMultiply, -900, 50)
two.set_editor_property("const_b", 2.0)
mel.connect_material_expressions(ln, "", two, "A")
# The ragged edge: noise on the world position (each mark different) nudges the distance.
wp = X(unreal.MaterialExpressionWorldPosition, -1400, 350)
noise = X(unreal.MaterialExpressionNoise, -1150, 350)
noise.set_editor_property("scale", 0.012)
noise.set_editor_property("levels", 4)
noise.set_editor_property("output_min", -0.25)
noise.set_editor_property("output_max", 0.25)
mel.connect_material_expressions(wp, "", noise, "Position")
dist = X(unreal.MaterialExpressionAdd, -750, 100)
mel.connect_material_expressions(two, "", dist, "A"); mel.connect_material_expressions(noise, "", dist, "B")
s1 = X(unreal.MaterialExpressionSubtract, -600, 100)
s1.set_editor_property("const_b", 0.25)
mel.connect_material_expressions(dist, "", s1, "A")
d1 = X(unreal.MaterialExpressionDivide, -480, 100)
d1.set_editor_property("const_b", 0.75)
mel.connect_material_expressions(s1, "", d1, "A")
sat = X(unreal.MaterialExpressionSaturate, -360, 100)
mel.connect_material_expressions(d1, "", sat, "")
inv = X(unreal.MaterialExpressionOneMinus, -250, 100)
mel.connect_material_expressions(sat, "", inv, "")
sq = X(unreal.MaterialExpressionPower, -130, 100)
sq.set_editor_property("const_exponent", 1.6)
mel.connect_material_expressions(inv, "", sq, "Base")
op = X(unreal.MaterialExpressionScalarParameter, -130, 250)
op.set_editor_property("parameter_name", "Opacity"); op.set_editor_property("default_value", 0.92)
mul = X(unreal.MaterialExpressionMultiply, 20, 150)
mel.connect_material_expressions(sq, "", mul, "A"); mel.connect_material_expressions(op, "", mul, "B")
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_OPACITY)
# Colour: soot, with a little brown at the rim where the earth was only scorched.
dk = X(unreal.MaterialExpressionScalarParameter, -400, -250)
dk.set_editor_property("parameter_name", "Darkness"); dk.set_editor_property("default_value", 0.92)
soot = X(unreal.MaterialExpressionConstant3Vector, -400, -400)
soot.set_editor_property("constant", unreal.LinearColor(0.012, 0.011, 0.010, 1))
rim = X(unreal.MaterialExpressionConstant3Vector, -400, -550)
rim.set_editor_property("constant", unreal.LinearColor(0.085, 0.065, 0.045, 1))
lerp = X(unreal.MaterialExpressionLinearInterpolate, -150, -450)
mel.connect_material_expressions(rim, "", lerp, "A"); mel.connect_material_expressions(soot, "", lerp, "B")
mel.connect_material_expressions(sq, "", lerp, "Alpha")
mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
rough = X(unreal.MaterialExpressionConstant, -150, -150)
rough.set_editor_property("r", 0.97)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat)
eal.save_loaded_asset(mat)
unreal.log("ZSImport: made " + PATH)
