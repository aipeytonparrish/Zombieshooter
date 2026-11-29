"""Flag the owner's art packs' materials for the meshes they're actually used on, then resave them.

The New York packs ship materials without the Nanite usage flag on Nanite meshes, and -game / packaged builds then draw
those surfaces with the grey default material ("missing usage flag Nanite! Default Material will be used in game").
Many instances also "recompile every editor launch until resaved". This sets used_with_nanite on every parent material
under the folders below (and used_with_skeletal_mesh where asked), recompiles, and resaves them and their instances.
The packs are git-ignored third-party content: this only fixes this PC's copy (re-run after re-importing a pack).
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

ROOTS = ["/Game/NYC_PostApoc", "/Game/MS_NewYorkCityKitbash_Assets", "/Game/PostApocalypticPack", "/Game/CityCore_HongKong"]

reg = unreal.AssetRegistryHelpers.get_asset_registry()
mel = unreal.MaterialEditingLibrary
fixed = resaved = 0
for root in ROOTS:
    if not unreal.EditorAssetLibrary.does_directory_exist(root):
        continue
    for data in reg.get_assets_by_path(root, recursive=True):
        cls = str(data.asset_class_path.asset_name)
        if cls not in ("Material", "MaterialInstanceConstant"):
            continue
        path = str(data.package_name)
        asset = unreal.load_asset(path)
        if not asset:
            continue
        if cls == "Material":
            if not asset.get_editor_property("used_with_nanite"):
                asset.set_editor_property("used_with_nanite", True)
                mel.recompile_material(asset)
                fixed += 1
        zs.eal.save_loaded_asset(asset, only_if_is_dirty=False)
        resaved += 1
zs.log("Material usage: %d materials flagged for Nanite, %d assets resaved" % (fixed, resaved))
