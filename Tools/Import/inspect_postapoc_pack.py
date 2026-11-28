"""Log every static mesh in the owner's UE5 Post-Apocalyptic City pack (/Game/PostApocalypticPack) with its bounds,
collision, Nanite flag and material slots, so the map scripts can place the pieces at the right scale."""
import unreal

eal = unreal.EditorAssetLibrary
for path in sorted(eal.list_assets("/Game/PostApocalypticPack", recursive=True, include_folder=False)):
    a = eal.find_asset_data(path)
    cls = str(a.asset_class_path.asset_name)
    if cls != "StaticMesh":
        if cls not in ("Texture2D", "MaterialInstanceConstant"):
            unreal.log_warning("[ZSPack] %s %s" % (cls, path))
        continue
    sm = eal.load_asset(path)
    b = sm.get_bounding_box()
    mn, mx = b.min, b.max
    body = sm.get_editor_property("body_setup")
    n = unreal.EditorStaticMeshLibrary.get_simple_collision_count(sm)
    ct = str(body.get_editor_property("collision_trace_flag")).split(".")[-1] if body else "none"
    nan = sm.get_editor_property("nanite_settings").enabled
    unreal.log_warning("[ZSPack] %s size(%d,%d,%d) min(%d,%d,%d) coll=%d %s nanite=%s slots=%d" % (
        path.replace("/Game/PostApocalypticPack/", "").split(".")[0], mx.x - mn.x, mx.y - mn.y, mx.z - mn.z, mn.x, mn.y, mn.z,
        n, ct, nan, len(sm.static_materials)))
