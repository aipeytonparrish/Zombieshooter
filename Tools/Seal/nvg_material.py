"""/Game/ZS/Materials/M_ZS_SealNVG: what he sees through the goggles. Four tubes side by side: wide, green, grainy.
Run in the editor's Python (Tools/Seal/import_kit.py runs it with "nvg")."""
import unreal
PATH, NAME = "/Game/ZS/Materials", "M_ZS_SealNVG"
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
full = PATH + "/" + NAME
m = eal.load_asset(full) if eal.does_asset_exist(full) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
def node(c, x, y, **k):
    n = mel.create_material_expression(m, c, x, y)
    for a, b in k.items(): n.set_editor_property(a, b)
    return n
scene = node(unreal.MaterialExpressionSceneTexture, -900, 0, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
uv = node(unreal.MaterialExpressionScreenPosition, -900, 260)
t = node(unreal.MaterialExpressionTime, -900, 420)
size = node(unreal.MaterialExpressionViewSize, -900, 520)
c = node(unreal.MaterialExpressionCustom, -400, 0, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Nvg", code="""
float l = dot(Scene.rgb, float3(0.42, 0.46, 0.12));                       // (the tube sees red and near red best)
float2 cell = floor(UV * Size / 2.0);
float n = frac(sin(dot(cell + frac(T * 7.13) * 91.7, float2(12.9898, 78.233))) * 43758.5453) - 0.5;
float n2 = frac(sin(dot(floor(cell / 2.0) + frac(T * 5.71) * 57.3, float2(39.346, 11.135))) * 24634.6345) - 0.5;
l = saturate(l * 0.92);
l = lerp(l, l * l * (3.0 - 2.0 * l), 0.75);                               // (more bite: shadow stays shadow)
l = saturate(l + (n * 0.07 + n2 * 0.045) * (1.0 - 0.6 * l) + 0.015);
float3 dark = float3(0.010, 0.040, 0.020), mid = float3(0.22, 0.56, 0.29), hot = float3(0.82, 1.0, 0.84);
float3 g = l < 0.55 ? lerp(dark, mid, l / 0.55) : lerp(mid, hot, (l - 0.55) / 0.45);
float2 p = (UV - 0.5) * float2(Size.x / max(Size.y, 1.0), 1.0);
float d = length(float2(max(abs(p.x) - 0.42, 0.0), p.y));                 // (four tubes side by side: wide, round at the ends)
float mask = 1.0 - smoothstep(0.47, 0.585, d);
g *= lerp(1.0, 0.74, smoothstep(0.18, 0.5, d));
return g * lerp(0.035, 1.0, mask);
""")
ins = []
for nme in ("Scene", "UV", "T", "Size"):
    i = unreal.CustomInput(); i.set_editor_property("input_name", nme); ins.append(i)
c.set_editor_property("inputs", ins)
mel.connect_material_expressions(scene, "Color", c, "Scene"); mel.connect_material_expressions(uv, "ViewportUV", c, "UV")
mel.connect_material_expressions(t, "", c, "T"); mel.connect_material_expressions(size, "", c, "Size")
mel.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(m); eal.save_loaded_asset(m, False)
unreal.log_warning("nvg: made " + full)
