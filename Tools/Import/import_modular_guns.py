"""
The owner's Ultimate Modular Guns Bundle (/Game/ModularGunBundle) as guns of the weapon collection.

Each gun is one of the pack's own assembled blueprints. Its parts sit at offsets on a rigged receiver there; here every
part is baked in place (an FBX round trip: out of the editor and back in as a static mesh, moved to where the blueprint
puts it), into /Game/ZS_Imported/Weapons/Collection/<Gun>/SM_<Gun>_<Part>, wearing the pack's own materials. Then
Source/Zombieshooter/Private/Weapons/ZSGunModularParts.inl lists the parts with their roles and weapon-space bounds, and
AZSWeapon_Collection builds the gun from them as it does the rest of the collection (sight line, muzzle, where the
hands close round it).

Run with the editor closed:
  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<this file>" -unattended -nullrhi -nosplash
The pack's assets are not edited.
"""
import os
import sys
import tempfile

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import zs_import_common as zs  # noqa: E402

PROJECT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
INL = os.path.join(PROJECT, "Source", "Zombieshooter", "Private", "Weapons", "ZSGunModularParts.inl")
DEST_ROOT = "/Game/ZS_Imported/Weapons/Collection"
BP_ROOT = "/Game/ModularGunBundle/Modular_AR_Pack/Blueprints/"
SMG_ROOT = "/Game/ModularGunBundle/ModularSMGPack/Blueprints/"

# Our name for the gun -> the pack's blueprint, and any of its parts swapped for another of the pack's (by mesh name).
GUNS = {
    "AKS74": (BP_ROOT + "BP_AKS_1", {}),     # wood and steel, folding stock: the militia's rifle
    "AKS74T": (BP_ROOT + "BP_AKS_2", {}),    # the same with a polymer kit and a drum
    # The A15 with iron sights is the drum build: the standard 30-round magazine in its place.
    "A15": (BP_ROOT + "BP_A15_3", {"SM_Drum_Mag_A15": "/Game/ModularGunBundle/Modular_AR_Pack/Mesh/A15/SM_A15_Mag"}),
    "T21": (BP_ROOT + "BP_T21_1", {}),       # bullpup, iron sights
    "MP5": (SMG_ROOT + "BP_MS5_1", {}),      # the roller-locked 9 mm
    "UMP45": (SMG_ROOT + "BP_UPR_1", {}),    # the polymer .45
}


def role_of(mesh_name, bounds_height):
    n = mesh_name.lower()
    if "receiver" in n or n.startswith("skm_t21"):
        return "Receiver"
    if "sight_rear" in n or "sight_front" in n:
        return "Ironsight"
    if "mag" in n:
        return "Magazine"
    if "grip" in n:
        return "Grip"
    if "stock" in n:
        return "Stock"
    if "rail" in n:
        return "Rail"
    if "barrel" in n:
        # The AK's and the A15's barrel parts carry the handguard (and the gas tube): the left hand goes on them.
        return "Handguard" if bounds_height > 5.0 else "Barrel"
    return "Receiver"


def spawn_gun(bp_path):
    cls = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    return unreal.EditorLevelLibrary.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))


def export_fbx(asset, path):
    t = unreal.AssetExportTask()
    t.object = asset
    t.filename = path
    t.automated = True
    t.prompt = False
    t.replace_identical = True
    t.exporter = unreal.SkeletalMeshExporterFBX() if isinstance(asset, unreal.SkeletalMesh) else unreal.StaticMeshExporterFBX()
    opts = unreal.FbxExportOption()
    opts.collision = False
    opts.level_of_detail = False
    opts.export_morph_targets = False
    t.options = opts
    return unreal.Exporter.run_asset_export_task(t)


def materials_of(asset):
    if isinstance(asset, unreal.SkeletalMesh):
        return [(m.material_slot_name, m.material_interface) for m in asset.materials]
    return [(m.material_slot_name, m.material_interface) for m in asset.static_materials]


def bake_part(gun, part, asset, offset, tmp):
    """The part as a static mesh of its own, moved to where the blueprint puts it."""
    fbx = os.path.join(tmp, "%s_%s.fbx" % (gun, part))
    if not export_fbx(asset, fbx):
        zs.log("%s: export FAILED %s" % (gun, asset.get_path_name()))
        return None
    dest = DEST_ROOT + "/" + gun
    ui = zs.static_mesh_fbx_options(combine=True)
    ui.static_mesh_import_data.import_translation = offset
    objs = zs.import_files([fbx], dest, ui)
    meshes = [o for o in objs if isinstance(zs.eal.load_asset(o), unreal.StaticMesh)]
    if not meshes:
        zs.log("%s: import FAILED %s" % (gun, fbx))
        return None
    target = "%s/SM_%s_%s" % (dest, gun, part)
    if meshes[0].split(".")[0] != target:
        if zs.eal.does_asset_exist(target):
            zs.eal.delete_asset(target)
        zs.eal.rename_asset(meshes[0].split(".")[0], target)
    mesh = zs.eal.load_asset(target)
    # The pack's materials: by slot name where the round trip kept it, else in order.
    src = materials_of(asset)
    by_name = {str(n): m for n, m in src}
    for i, slot in enumerate(mesh.static_materials):
        m = by_name.get(str(slot.material_slot_name))
        if m is None and i < len(src):
            m = src[i][1]
        if m is not None:
            mesh.set_material(i, m)
    zs.eal.save_loaded_asset(mesh)
    return mesh


def import_gun(gun, bp_path, swaps, tmp):
    actor = spawn_gun(bp_path)
    if not actor:
        zs.log("%s: no blueprint %s" % (gun, bp_path))
        return []
    for c in actor.get_components_by_class(unreal.StaticMeshComponent):
        m = c.get_editor_property("static_mesh")
        if m is not None and m.get_name() in swaps:
            other = zs.eal.load_asset(swaps[m.get_name()])
            if other:
                c.set_static_mesh(other)
                zs.log("%s: %s swapped for %s" % (gun, m.get_name(), other.get_name()))
    root = actor.get_actor_transform()
    out = []
    used = set()
    for c in actor.get_components_by_class(unreal.PrimitiveComponent):
        if isinstance(c, unreal.StaticMeshComponent):
            asset = c.get_editor_property("static_mesh")
        elif isinstance(c, unreal.SkeletalMeshComponent):
            asset = c.get_editor_property("skeletal_mesh_asset")
        else:
            continue
        if asset is None or not c.is_visible():
            continue
        rel = c.get_world_transform().make_relative(root)
        part = asset.get_name().replace("SKM_", "").replace("SM_", "")
        while part in used:
            part += "_b"
        used.add(part)
        mesh = bake_part(gun, part, asset, rel.translation, tmp)
        if not mesh:
            continue
        b = mesh.get_bounding_box()
        role = role_of(asset.get_name(), b.max.z - b.min.z)
        # Weapon space: modelled along +Y; yaw -90 puts the barrel on +X: (x, y) -> (y, -x).
        mn = (b.min.y, -b.max.x, b.min.z)
        mx = (b.max.y, -b.min.x, b.max.z)
        out.append((part, role, mn, mx))
        zs.log("%s %-10s %-24s at (%.1f %.1f %.1f) min(%.1f %.1f %.1f) max(%.1f %.1f %.1f)" % (
            gun, role, part, rel.translation.x, rel.translation.y, rel.translation.z, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]))
    actor.destroy_actor()
    # The rear sight first: the gun's sight line is taken from the first iron sight listed.
    out.sort(key=lambda p: (p[1] != "Ironsight", p[2][0]))
    return out


def write_inl(all_parts):
    lines = ["// Generated by Tools/Import/import_modular_guns.py - the owner's Ultimate Modular Guns Bundle, baked part by part.",
             "// Bounds are in weapon space (X = barrel, Y = right, Z = up), cm. Re-run the script to regenerate.",
             "// clang-format off"]
    for gun, parts in all_parts.items():
        lines.append("ZS_GUN_BEGIN(%s)" % gun)
        for part, role, mn, mx in parts:
            lines.append("\tZS_GUN_PART(%s, TEXT(\"%s\"), EZSGunPartRole::%s, FVector(%.2ff, %.2ff, %.2ff), FVector(%.2ff, %.2ff, %.2ff))" % (
                gun, part, role, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]))
        lines.append("ZS_GUN_END(%s)" % gun)
    lines.append("// clang-format on")
    with open(INL, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines) + "\n")
    zs.log("Wrote " + INL)


def main():
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    tmp = tempfile.mkdtemp(prefix="zs_modular_")
    results = {}
    for gun, (bp, swaps) in GUNS.items():
        results[gun] = import_gun(gun, bp, swaps, tmp)
    if all(results.values()):
        write_inl(results)
    else:
        zs.log("Not all guns imported; ZSGunModularParts.inl left as it was: %s" % [g for g, p in results.items() if not p])


main()
