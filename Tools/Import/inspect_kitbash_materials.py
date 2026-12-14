"""Print the materials on the kitbash skyline buildings and their parameters (to weather the clean far towers)."""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

mel = unreal.MaterialEditingLibrary
seen = set()
for b in ["SM_Building02", "SM_Building03", "SM_Building04", "SM_Building05", "SM_Building06", "SM_Building07"]:
    m = unreal.load_asset("/Game/MS_NewYorkCityKitbash_Assets/Meshes-Buildings/" + b)
    if not m:
        zs.log("missing " + b)
        continue
    mats = [s.material_interface for s in m.get_editor_property("static_materials")]
    zs.log("%s: %d slots %s" % (b, len(mats), [x.get_name() if x else None for x in mats]))
    for mi in mats:
        if not mi or mi.get_path_name() in seen:
            continue
        seen.add(mi.get_path_name())
        parent = mi
        while isinstance(parent, unreal.MaterialInstance) and parent.get_editor_property("parent"):
            parent = parent.get_editor_property("parent")
        zs.log("  %s (%s) parent=%s" % (mi.get_name(), type(mi).__name__, parent.get_name()))
        try:
            zs.log("    S=%s" % [str(n) for n in mel.get_scalar_parameter_names(mi)])
            zs.log("    V=%s" % [str(n) for n in mel.get_vector_parameter_names(mi)])
        except Exception as e:  # noqa: BLE001
            zs.log("    params: %s" % e)
