import unreal, os
reg = unreal.AssetRegistryHelpers.get_asset_registry()
opt = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
seen = set(); todo = ["/Game/ZS/Maps/L_Rooftop"]
while todo:
    p = todo.pop()
    if p in seen: continue
    seen.add(p)
    for d in (reg.get_dependencies(unreal.Name(p), opt) or []):
        d = str(d)
        if d.startswith("/Game") and d not in seen: todo.append(d)
log = []
for p in sorted(seen):
    if not p.startswith("/Game/CityCore_HongKong"): continue
    a = unreal.EditorAssetLibrary.find_asset_data(p)
    if not a or str(a.asset_class_path.asset_name) != "Texture2D": continue
    t = a.get_asset()
    b = t.get_editor_property("lod_bias")
    if b > 0:
        t.set_editor_property("lod_bias", 0)
        unreal.EditorAssetLibrary.save_asset(p, only_if_is_dirty=False)
        log.append("%s %d" % (p, b))
open(os.environ["ZS_LOG"], "w").write("\n".join(log))
unreal.log_warning("[Unbias] %d textures set from LOD bias >0 to 0" % len(log))
