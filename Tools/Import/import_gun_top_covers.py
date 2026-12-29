"""28 December: the machined top covers of the MG 42 and the BAR (Tools/Blender/gun_top_covers.py).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_gun_top_covers.py" -unattended -nullrhi

  SM_<Gun>_TopCover beside each gun's body, wearing /Game/ZS_Imported/Materials/M_ZS_GunSteel: blued steel with a brushed,
  uneven gloss, bright where the chamfers are worn (their faces carry u + 4). Our own shapes and material.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
MAT = "/Game/ZS_Imported/Materials/M_ZS_GunSteel"


def log(msg):
    unreal.log("[ZSImport] top covers: " + msg)


def material():
    if eal.does_asset_exist(MAT):
        mat = eal.load_asset(MAT)
        mel.delete_all_material_expressions(mat)
    else:
        folder, name = MAT.rsplit("/", 1)
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())

    def ex(cls, x, y, **props):
        e = mel.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(a, b, pin, out=""):
        if not mel.connect_material_expressions(a, out, b, pin):
            raise RuntimeError("no pin %s on %s" % (pin, b.get_name()))

    uv = ex(unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    u = ex(unreal.MaterialExpressionComponentMask, -1300, 0, r=True, g=False, b=False, a=False)
    link(uv, u, "")
    # the wear mask: 1 on the chamfers (u is 2.8 or more there, 1.2 or less everywhere else)
    far = ex(unreal.MaterialExpressionSubtract, -1100, 0, const_b=2.0)
    link(u, far, "A")
    worn = ex(unreal.MaterialExpressionSaturate, -950, 0)
    link(far, worn, "")
    # brushed streaks along the gun, and slow patches, both in the UVs (they do not swim as the gun moves)
    def noise(sx, sy, y):
        k = ex(unreal.MaterialExpressionConstant3Vector, -1500, y, constant=unreal.LinearColor(sx, sy, 1.0, 0.0))
        z = ex(unreal.MaterialExpressionConstant, -1500, y + 120, r=0.37)
        ap = ex(unreal.MaterialExpressionAppendVector, -1300, y)
        link(uv, ap, "A"); link(z, ap, "B")
        mul = ex(unreal.MaterialExpressionMultiply, -1150, y)
        link(ap, mul, "A"); link(k, mul, "B")
        n = ex(unreal.MaterialExpressionNoise, -1000, y, scale=1.0, levels=3, output_min=0.0, output_max=1.0, turbulence=False)
        link(mul, n, "")   # (its first pin)
        return n
    streak = noise(180.0, 6.0, 250)
    patch = noise(14.0, 9.0, 550)
    wear = ex(unreal.MaterialExpressionMultiply, -700, 100)
    link(worn, wear, "A"); link(patch, wear, "B")
    dark = ex(unreal.MaterialExpressionVectorParameter, -700, -300, parameter_name="Steel", default_value=unreal.LinearColor(0.055, 0.058, 0.064, 1.0))
    bright = ex(unreal.MaterialExpressionVectorParameter, -700, -100, parameter_name="Worn", default_value=unreal.LinearColor(0.46, 0.45, 0.43, 1.0))
    col = ex(unreal.MaterialExpressionLinearInterpolate, -400, -200)
    link(dark, col, "A"); link(bright, col, "B"); link(wear, col, "Alpha")
    mel.connect_material_property(col, "", MP.MP_BASE_COLOR)
    metal = ex(unreal.MaterialExpressionScalarParameter, -400, 50, parameter_name="Metallic", default_value=0.9)
    mel.connect_material_property(metal, "", MP.MP_METALLIC)
    both = ex(unreal.MaterialExpressionLinearInterpolate, -700, 400, const_alpha=0.5)
    link(streak, both, "A"); link(patch, both, "B")
    rough = ex(unreal.MaterialExpressionLinearInterpolate, -400, 400, const_a=0.34, const_b=0.62)
    link(both, rough, "Alpha")
    mel.connect_material_property(rough, "", MP.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


mat = material()
for gun in ("MG42", "BAR"):
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun
    target = dest + "/SM_%s_TopCover" % gun
    fbx = "%s/Saved/Blender/Sights/Parts/SM_ZS_%s_TopCover.fbx" % (ROOT, gun)
    objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + fbx)
        continue
    path = mesh.get_path_name().split(".")[0]
    if path != target:
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(path, target)
        mesh = eal.load_asset(target)
    mesh.set_material(0, mat)
    eal.save_loaded_asset(mesh)
    log("%s: %s" % (gun, zs.describe_mesh(mesh)))
log("done")
