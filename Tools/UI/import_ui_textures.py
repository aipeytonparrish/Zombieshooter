import unreal, os
src = os.environ["ZS_UI_DIR"]
tasks = []
for f in sorted(os.listdir(src)):
    if not f.startswith("T_") or not f.endswith(".png"): continue
    t = unreal.AssetImportTask(); t.filename = os.path.join(src, f); t.destination_path = "/Game/ZS/UI"; t.destination_name = f[:-4]
    t.replace_existing = True; t.automated = True; t.save = False; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        tex = unreal.load_asset(p)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("srgb", True)
        unreal.EditorAssetLibrary.save_asset(p.split(".")[0])
        unreal.log_warning("[ZSImport] imported " + p)
