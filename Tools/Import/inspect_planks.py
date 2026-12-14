"""Print the plank meshes' sizes (bounding box) and materials, to pick real boards for the window barricades."""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

for i in range(1, 18):
    p = "/Game/PostApocalypticPack/Models/Other/SM_plank%d" % i
    m = unreal.load_asset(p)
    if not m:
        continue
    b = m.get_bounding_box()
    size = b.max - b.min
    mats = [s.material_interface.get_path_name() if s.material_interface else None for s in m.get_editor_property("static_materials")]
    zs.log("SM_plank%d size=(%.0f, %.0f, %.0f) center=(%.0f, %.0f, %.0f) tris=%d mats=%s" % (
        i, size.x, size.y, size.z, (b.max.x + b.min.x) / 2, (b.max.y + b.min.y) / 2, (b.max.z + b.min.z) / 2,
        m.get_num_triangles(0), mats))

for i in range(2, 8):
    m = unreal.load_asset("/Game/PostApocalypticPack/Models/Other/SM_plank%d" % i)
    zs.log("SM_plank%d simple_collision=%d nanite=%s" % (i, unreal.EditorStaticMeshLibrary.get_simple_collision_count(m),
           m.get_editor_property("nanite_settings").enabled))
