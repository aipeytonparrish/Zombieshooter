"""The team's taxi (Tools/City/taxi_open.py) into the game: /Game/ZS_Imported/City/Cars/Taxi. Run: sh Tools/City/import_taxi.sh (close the game first)."""
import os
_here = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(_here, "..", "Seal", "import_seal.py"), encoding="utf-8").read().split("\nPROP = mat(")[0]      # (its helpers, none of its work)
__file__ = os.path.join(_here, "..", "Seal", "import_seal.py")
exec(compile(_src, __file__, "exec"))
import unreal  # noqa: E402,F811
SRC = ROOT + "/Saved/Blender/City/Taxi/"; D = "/Game/ZS_Imported/City/Cars/Taxi"; LOG = open(SRC + "import_log.txt", "w")


def car_glass():
    g = G("/Game/ZS/Materials/M_ZS_CarGlass", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    g.out(g.v("Tint", .012, .016, .018), "BASE_COLOR"); g.out(g.s("Roughness", .06), "ROUGHNESS"); g.out(g.s("Specular", .6), "SPECULAR")
    f = g.n("Fresnel", exponent=4.0, base_reflect_fraction=.0); g.out(g.op("LinearInterpolate", g.s("Clear", .16), g.s("Edge", .6), f), "OPACITY"); return g.done()


def car_cloth():
    g = G("/Game/ZS/Materials/M_ZS_CarCloth", two_sided=True); g.out(g.v("Colour", .2, .19, .17), "BASE_COLOR"); g.out(g.s("Roughness", .9), "ROUGHNESS"); g.out(g.s("Specular", .25), "SPECULAR"); return g.done()


GLASS = mat("M_ZS_CarGlass", car_glass); CLOTH = mat("M_ZS_CarCloth", car_cloth); PROP = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealProp"); GL = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/city/"
LOOK = {"Paint": unreal.load_asset("/Game/ZS_Imported/City/Cars/MI_car_taxi"), "Glass": instance(D + "/MI_taxi_glass", GLASS, {}, {}), "Liner": instance(D + "/MI_taxi_liner", CLOTH, {}, {}, {"Colour": (.23, .215, .19)}), "Trim": instance(D + "/MI_taxi_trim", CLOTH, {}, {"Roughness": .7}, {"Colour": (.022, .022, .024)})}
for nm in ("seat", "bench", "dash"):
    g_ = GL + "taxi_" + nm; t = {"BaseColor": texture(g_ + ".png", D + "/T", "color"), "Normal": texture(g_ + "_normal.png", D + "/T", "normal"), "Roughness": texture(g_ + "_roughness.png", D + "/T", "gray"), "Metallic": texture(g_ + "_metallic.png", D + "/T", "gray")}
    LOOK[nm.capitalize()] = instance(D + "/MI_taxi_" + nm, PROP, t, {"Dust": .06, "RoughnessScale": 1.0, "Specular": .4}, {"Tint": (1, 1, 1), "DustColour": (.33, .28, .22)})
for f in sorted(os.listdir(SRC)):
    if not f.endswith(".fbx"): continue
    name = f[:-4]; objs = zs.import_files([SRC + f], D + "/tmp", zs.static_mesh_fbx_options()); target = D + "/SM_" + name
    if not objs: log("FAILED " + name); continue
    if eal.does_asset_exist(target): eal.delete_asset(target)
    eal.rename_asset(objs[0].split(".")[0], target); mesh = eal.load_asset(target); bad = []
    for i, sl in enumerate(mesh.get_editor_property("static_materials")):
        nm = str(sl.get_editor_property("imported_material_slot_name")).split(".")[0]
        if LOOK.get(nm): mesh.set_material(i, LOOK[nm])
        else: bad.append(nm)
    solid(mesh, False); eal.save_loaded_asset(mesh); log("%s: %s %s" % (name, zs.describe_mesh(mesh), bad))
log("done")
