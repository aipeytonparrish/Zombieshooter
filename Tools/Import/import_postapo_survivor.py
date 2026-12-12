"""Move the Post-Apocalyptic Survivor pack (copied into /Game/Models, /Game/Materials, /Game/Textures at the pack's own
paths so its references resolve) into the git-ignored /Game/PostApoSurvivor folder, fixing references, then log the
mesh's material slots and bones (for the modular outfit catalog)."""
import unreal

def L(m):
    unreal.log_warning("[ZSImport] " + m)

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
reg = unreal.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(["/Game/Models", "/Game/Materials", "/Game/Textures"], True)

moves = []
for src_dir, dst_dir in (("/Game/Models", "/Game/PostApoSurvivor/Models"), ("/Game/Materials", "/Game/PostApoSurvivor/Materials")):
    for path in eal.list_assets(src_dir, recursive=True, include_folder=False):
        obj = path.split(".")[0]
        name = obj.split("/")[-1]
        moves.append(unreal.AssetRenameData(unreal.load_asset(obj), dst_dir, name))
# Textures: only the pack's (T_*), the folder is shared with our blood textures.
for path in eal.list_assets("/Game/Textures", recursive=False, include_folder=False):
    obj = path.split(".")[0]
    name = obj.split("/")[-1]
    if name.startswith("T_"):
        moves.append(unreal.AssetRenameData(unreal.load_asset(obj), "/Game/PostApoSurvivor/Textures", name))
L("moving %d assets" % len(moves))
ok = tools.rename_assets(moves)
L("rename ok=%s" % ok)
unreal.EditorAssetLibrary.save_directory("/Game/PostApoSurvivor", only_if_is_dirty=False, recursive=True)
# Clean the redirectors left behind.
for d in ("/Game/Models", "/Game/Materials", "/Game/Textures"):
    reds = [p for p in eal.list_assets(d, recursive=True, include_folder=False) if unreal.EditorAssetLibrary.find_asset_data(p).asset_class_path.asset_name == "ObjectRedirector"]
    for r in reds:
        eal.delete_asset(r.split(".")[0])
    L("%s: removed %d redirectors" % (d, len(reds)))

for mesh_name in ("SK_Post_Apo_Survivor_a", "SK_Post_Apo_Survivor_a_Maskless"):
    m = unreal.load_asset("/Game/PostApoSurvivor/Models/" + mesh_name)
    if not m:
        L("missing " + mesh_name)
        continue
    mats = m.get_editor_property("materials")
    L("%s slots=%d skeleton=%s" % (mesh_name, len(mats), m.get_editor_property("skeleton").get_path_name()))
    for i, sm in enumerate(mats):
        L("  slot %d %s -> %s" % (i, sm.get_editor_property("material_slot_name"), sm.get_editor_property("material_interface").get_name() if sm.get_editor_property("material_interface") else None))
    sk = m.get_editor_property("skeleton")
    n = unreal.SkeletalMeshEditorSubsystem if hasattr(unreal, "SkeletalMeshEditorSubsystem") else None
    try:
        bones = [str(sk.get_reference_pose().get_bone_name(i)) for i in range(sk.get_reference_pose().get_num_bones())]
    except Exception:
        bones = []
    if not bones:
        try:
            refskel = m.get_editor_property("ref_skeleton") if False else None
        except Exception:
            pass
    L("  bones(%d): %s" % (len(bones), " ".join(bones[:90])))
    lod = m.get_editor_property("lod_info")
    L("  lods=%d" % len(lod))
