"""Round 6 (sights): the 1947 guns' iron sights (Tools/Blender/iron_sight_prep.py -- build).

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_iron_sights.py" -unattended -nullrhi

  - The bodies with the lumps that hid the iron sights cut off (the Thompson's and BAR's moulded sight blocks, the BAR's
    carry handle, the MP 40's and MG 42's moulded reflex sights): /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_BodyBare.
    The three scope guns (Garand, G41, G41B) get SM_<Gun>_BodyBare6: round 5's cut body with the moulded front block off too.
  - Our own plain iron-sight parts, modelled in each gun's own space: SM_<Gun>_IronRear, SM_<Gun>_IronFront, wearing
    /Game/ZS_Imported/Materials/M_ZS_IronSight (matte black steel; "Lift" = a trace of its own light so the sights
    read against a dark background).
  Derived from the owner's models: git-ignored with the rest of /Game/ZS_Imported.
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
MESHY = ROOT + "/Saved/Blender/Meshy"
PARTS = ROOT + "/Saved/Blender/Sights/Parts"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
BODIES = [("Thompson", "_Bare", "BodyBare"), ("BAR", "_Bare", "BodyBare"), ("MP40", "_Bare", "BodyBare"), ("MG42", "_Bare", "BodyBare"),
          ("Garand", "_Bare6", "BodyBare6"), ("G41", "_Bare6", "BodyBare6"), ("G41B", "_Bare6", "BodyBare6")]
MAT = "/Game/ZS_Imported/Materials/M_ZS_IronSight"


def log(msg):
    unreal.log("[ZSImport] iron sights: " + msg)


def ensure_material():
    # (Rebuilt in place, so the sight meshes that wear it keep it.)
    if eal.does_asset_exist(MAT):
        mat = eal.load_asset(MAT)
        mel.delete_all_material_expressions(mat)
    else:
        folder, name = MAT.rsplit("/", 1)
        mat = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 0)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.010, 0.0105, 0.0115, 1.0))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # Matte black, as real sights are finished against glare: the low sun behind the shooter lights an upright leaf six
    # times as strongly as the ground, and at metallic 0.55, roughness 0.68 it shone the colour of the dirt behind it.
    for pname, val, prop, y in (("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC, 200), ("Roughness", 0.92, unreal.MaterialProperty.MP_ROUGHNESS, 350),
                                ("Specular", 0.12, unreal.MaterialProperty.MP_SPECULAR, 650)):
        e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("default_value", val)
        mel.connect_material_property(e, "", prop)
    lift = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, 500)
    lift.set_editor_property("parameter_name", "Lift")
    lift.set_editor_property("default_value", 0.0)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 450)
    mel.connect_material_expressions(col, "", mul, "A")
    mel.connect_material_expressions(lift, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def import_as(fbx, dest, target_name):
    target = dest + "/" + target_name
    objs = zs.import_files([fbx], dest, zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED " + fbx)
        return None
    path = mesh.get_path_name().split(".")[0]
    if path != target:
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(path, target)
        mesh = eal.load_asset(target)
    return mesh


mat = ensure_material()
if os.environ.get("ZS_SIGHTS_MATERIAL_ONLY"):   # (only the steel: the meshes stay as they are)
    log("material only: done")
    BODIES = []
for gun, suffix, name in BODIES:
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun
    fbx = "%s/SM_ZS_%s%s/SM_ZS_%s%s.fbx" % (MESHY, gun, suffix, gun, suffix)
    if os.path.exists(fbx):
        body = eal.load_asset(dest + "/SM_%s_Body" % gun)
        mesh = import_as(fbx, dest, "SM_%s_%s" % (gun, name))
        if mesh:
            if body:
                mesh.set_material(0, body.get_material(0))
            s = mesh.get_editor_property("nanite_settings")
            s.set_editor_property("enabled", True)
            mesh.set_editor_property("nanite_settings", s)
            eal.save_loaded_asset(mesh)
            log("%s body -> %s: %s, material %s" % (gun, name, zs.describe_mesh(mesh), body.get_material(0).get_name() if body else None))
    else:
        log("no " + fbx)
    for which in ("IronRear", "IronFront"):
        fbx = "%s/SM_ZS_%s_%s.fbx" % (PARTS, gun, which)
        if not os.path.exists(fbx):
            continue
        mesh = import_as(fbx, dest, "SM_%s_%s" % (gun, which))
        if mesh:
            mesh.set_material(0, mat)
            eal.save_loaded_asset(mesh)
            log("%s %s: %s" % (gun, which, zs.describe_mesh(mesh)))
log("done")
