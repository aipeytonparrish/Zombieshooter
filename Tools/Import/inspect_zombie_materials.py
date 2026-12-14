"""Print every material the zombie bodies and outfits use: parent, parameters, and each texture's size / LOD settings."""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

mel = unreal.MaterialEditingLibrary
paths = []
for folder in ["/Game/ZombieCity01/Mesh", "/Game/ZombieDoctor/Mesh"]:
    for a in zs.eal.list_assets(folder, recursive=True):
        if a.split(".")[0].split("/")[-1].startswith("SK_"):
            paths.append(a.split(".")[0])

seen = set()
for p in sorted(paths):
    m = unreal.load_asset(p)
    if not isinstance(m, unreal.SkeletalMesh):
        continue
    zs.log("MESH %s" % p)
    for slot in m.get_editor_property("materials"):
        mi = slot.material_interface
        if not mi or mi.get_path_name() in seen:
            continue
        seen.add(mi.get_path_name())
        parent = mi
        while isinstance(parent, unreal.MaterialInstance) and parent.get_editor_property("parent"):
            parent = parent.get_editor_property("parent")
        zs.log("  MAT %s (%s) parent=%s" % (mi.get_name(), type(mi).__name__, parent.get_path_name()))
        try:
            zs.log("    scalars=%s" % [str(n) for n in mel.get_scalar_parameter_names(mi)])
            zs.log("    vectors=%s" % [str(n) for n in mel.get_vector_parameter_names(mi)])
            zs.log("    textures=%s" % [str(n) for n in mel.get_texture_parameter_names(mi)])
        except Exception as e:  # noqa: BLE001
            zs.log("    params: %s" % e)
        texs = mel.get_used_textures(mi)
        for t in texs:
            if t.get_path_name() in seen:
                continue
            seen.add(t.get_path_name())
            try:
                zs.log("    TEX %s %dx%d lodbias=%d group=%s maxsize=%d neverstream=%s" % (
                    t.get_name(), t.blueprint_get_size_x(), t.blueprint_get_size_y(), t.get_editor_property("lod_bias"),
                    t.get_editor_property("lod_group"), t.get_editor_property("max_texture_size"),
                    t.get_editor_property("never_stream")))
            except Exception as e:  # noqa: BLE001
                zs.log("    TEX %s (%s)" % (t.get_name(), e))
