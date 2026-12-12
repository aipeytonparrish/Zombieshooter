"""Import the owner's Basemesh Mask / Bandana headwear collection (Desktop Military Assets zip -> Mask_Bandama_Collection_FBX
.rar, extracted to SourceArt/ThirdParty/Headwear) as wearable face gear: /Game/ZS_Imported/Gear/Headwear/SM_Mask_NNN.

The pack ships untextured, fitted to a 175 cm base mesh (in place at head height, face toward -Y). Each mesh is
re-centred so its pivot is the head's centre, and given a reduced LOD 0 (the sculpts are 70k-400k triangles).
Colours come from the gear catalog (tinted cloth material). No collision.
"""
import os
import sys
import unreal

sys.path.append(os.path.dirname(__file__))
import zs_import_common as zs  # noqa: E402

SRC = os.path.join(zs.SOURCE_ART, "Headwear")
DEST = zs.IMPORT_ROOT + "/Gear/Headwear"
# The base mesh's head centre (cm) in the pack's space: the pivot every piece is moved to.
HEAD_CENTRE = unreal.Vector(0.0, -3.0, 165.0)


def run():
    if not os.path.isdir(SRC):
        zs.log("Headwear source missing - skipped")
        return
    sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    n = 0
    for i in range(1, 17):
        fbx = os.path.join(SRC, "Mask_Bandama_%03d.fbx" % i)
        if not os.path.exists(fbx):
            continue
        opts = zs.static_mesh_fbx_options(True)
        sd = opts.static_mesh_import_data
        sd.set_editor_property("import_translation", unreal.Vector(-HEAD_CENTRE.x, -HEAD_CENTRE.y, -HEAD_CENTRE.z))
        paths = zs.import_files([fbx], DEST, opts)
        sm = next((zs.eal.load_asset(p) for p in paths if isinstance(zs.eal.load_asset(p), unreal.StaticMesh)), None)
        if not sm:
            zs.log("FAILED " + fbx)
            continue
        target = DEST + "/SM_Mask_%03d" % i
        if sm.get_path_name().split(".")[0] != target:
            if zs.eal.does_asset_exist(target):
                zs.eal.delete_asset(target)
            zs.eal.rename_asset(sm.get_path_name().split(".")[0], target)
            sm = zs.eal.load_asset(target)
        # Reduce: LOD 0 at ~6k triangles.
        tris = max(1, sm.get_num_triangles(0))
        red = unreal.EditorScriptingMeshReductionOptions()
        lod0 = unreal.EditorScriptingMeshReductionSettings()
        lod0.percent_triangles = min(1.0, 6000.0 / tris)
        lod0.screen_size = 1.0
        red.reduction_settings = [lod0]
        red.auto_compute_lod_screen_size = False
        sm_sub.set_lods(sm, red)
        body = sm.get_editor_property("body_setup")
        if body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        zs.eal.save_loaded_asset(sm)
        zs.log("mask %d %s tris %d -> %d" % (i, zs.describe_mesh(sm), tris, sm.get_num_triangles(0)))
        n += 1
    zs.log("headwear: %d" % n)


run()
