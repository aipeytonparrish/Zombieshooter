"""M_ZS_Beam: a searchlight's beam through the haze - unlit, additive, soft at its edges (by the angle you see the
surface at), fading along its length from the lamp, where it passes through walls or ground, and when seen end-on.
Params: Color (vector), Intensity (scalar), SourceZ and FarZ (scalars: the mesh's local Z at the lamp and at the far end;
the light fades from full at SourceZ to nothing at FarZ).

Run: UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script=<abs path to this file> -unattended -nop4 -nosplash
(A path with a space in it runs nothing: run it through a runpy wrapper kept in a folder without spaces.)
"""
import unreal

DEST = "/Game/ZS/Materials"
NAME = "M_ZS_Beam"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

path = DEST + "/" + NAME
if eal.does_asset_exist(path):
    eal.delete_asset(path)
mat = tools.create_asset(NAME, DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_static_lighting", False)


def node(cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(name, value, x, y):
    return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


color = node(unreal.MaterialExpressionVectorParameter, -1400, -300, parameter_name="Color",
             default_value=unreal.LinearColor(0.75, 0.82, 1.0, 1.0))
inten = scalar("Intensity", 1.0, -1400, -100)

# Soft edges: full where the surface faces you (the beam's middle), nothing at its silhouette.
fres = node(unreal.MaterialExpressionFresnel, -1400, 100, exponent=1.6, base_reflect_fraction=0.0)
soft = node(unreal.MaterialExpressionOneMinus, -1200, 100)
mel.connect_material_expressions(fres, "", soft, "")
soft2 = node(unreal.MaterialExpressionMultiply, -1050, 100)
mel.connect_material_expressions(soft, "", soft2, "A")
mel.connect_material_expressions(soft, "", soft2, "B")

# Along the beam: t = (Z - FarZ) / (SourceZ - FarZ), squared.
local = node(unreal.MaterialExpressionLocalPosition, -1400, 300)
z = node(unreal.MaterialExpressionComponentMask, -1250, 300, r=False, g=False, b=True, a=False)
mel.connect_material_expressions(local, "", z, "")
src = scalar("SourceZ", 50.0, -1400, 450)
far = scalar("FarZ", -50.0, -1400, 550)
num = node(unreal.MaterialExpressionSubtract, -1100, 300)
mel.connect_material_expressions(z, "", num, "A")
mel.connect_material_expressions(far, "", num, "B")
den = node(unreal.MaterialExpressionSubtract, -1100, 480)
mel.connect_material_expressions(src, "", den, "A")
mel.connect_material_expressions(far, "", den, "B")
div = node(unreal.MaterialExpressionDivide, -950, 380)
mel.connect_material_expressions(num, "", div, "A")
mel.connect_material_expressions(den, "", div, "B")
sat = node(unreal.MaterialExpressionSaturate, -800, 380)
mel.connect_material_expressions(div, "", sat, "")
along = node(unreal.MaterialExpressionMultiply, -650, 380)
mel.connect_material_expressions(sat, "", along, "A")
mel.connect_material_expressions(sat, "", along, "B")

# Where it goes into a wall or the ground: no hard line.
depth = node(unreal.MaterialExpressionDepthFade, -800, 600)
depth.set_editor_property("fade_distance_default", 400.0)

# Seen end-on, the additive glow piles up along the whole beam into a glaring blob: faded by sin^2 of the angle between
# the view and the beam's axis (the mesh's own Z).
axis = node(unreal.MaterialExpressionObjectOrientation, -1400, 800)
cam = node(unreal.MaterialExpressionCameraVectorWS, -1400, 900)
dot = node(unreal.MaterialExpressionDotProduct, -1200, 850)
mel.connect_material_expressions(axis, "", dot, "A")
mel.connect_material_expressions(cam, "", dot, "B")
dd = node(unreal.MaterialExpressionMultiply, -1050, 850)
mel.connect_material_expressions(dot, "", dd, "A")
mel.connect_material_expressions(dot, "", dd, "B")
side = node(unreal.MaterialExpressionOneMinus, -900, 850)
mel.connect_material_expressions(dd, "", side, "")

m1 = node(unreal.MaterialExpressionMultiply, -800, -200)
mel.connect_material_expressions(color, "", m1, "A")
mel.connect_material_expressions(inten, "", m1, "B")
m2 = node(unreal.MaterialExpressionMultiply, -600, -100)
mel.connect_material_expressions(m1, "", m2, "A")
mel.connect_material_expressions(soft2, "", m2, "B")
m3 = node(unreal.MaterialExpressionMultiply, -450, 0)
mel.connect_material_expressions(m2, "", m3, "A")
mel.connect_material_expressions(along, "", m3, "B")
m4 = node(unreal.MaterialExpressionMultiply, -300, 100)
mel.connect_material_expressions(m3, "", m4, "A")
mel.connect_material_expressions(depth, "", m4, "B")
m5 = node(unreal.MaterialExpressionMultiply, -150, 150)
mel.connect_material_expressions(m4, "", m5, "A")
mel.connect_material_expressions(side, "", m5, "B")
mel.connect_material_property(m5, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mat)
eal.save_loaded_asset(mat)
unreal.log("ZSImport: made " + path)

# Which end of the engine's cone is its point (the lamp goes there).
cone = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")
if cone:
    b = cone.get_bounds()
    unreal.log("ZSImport: cone bounds origin %s extent %s" % (b.origin, b.box_extent))
    try:
        verts = unreal.KismetProceduralMeshLibrary.get_section_from_static_mesh(cone, 0, 0)[0]
        lo = min(v.z for v in verts)
        hi = max(v.z for v in verts)
        def spread(zv):
            pts = [v for v in verts if abs(v.z - zv) < 0.5]
            return max((v.x * v.x + v.y * v.y) ** 0.5 for v in pts) if pts else -1
        unreal.log("ZSImport: cone z %.1f radius %.1f; z %.1f radius %.1f" % (lo, spread(lo), hi, spread(hi)))
    except Exception as e:
        unreal.log("ZSImport: cone vertices not read: %s" % e)
