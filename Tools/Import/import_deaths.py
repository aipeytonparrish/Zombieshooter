"""The collapse deaths made in Blender (Tools/Blender/make_deaths.py), in and out of the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_deaths.py export"
      writes Saved/Blender/Deaths/Rifle_Idle.fbx (the RifleAnimsetPro rifle idle, skeleton and all) for Blender;
  ... -script="Tools/Import/import_deaths.py"
      imports Saved/Blender/Deaths/A_ZS_Death_*.fbx onto the UE4 mannequin skeleton the rifle clips use, into
      /Game/ZS_Imported/Animations/Deaths (git-ignored: derived from the pack), and logs a few bone poses to check.
"""
import os
import sys
import unreal
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Blender", "Deaths").replace("\\", "/") + "/"
os.makedirs(OUT, exist_ok=True)
if len(sys.argv) > 1 and sys.argv[1] == "export":
    t = unreal.AssetExportTask()
    t.object = unreal.load_asset("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Idle")
    t.filename = OUT + "Rifle_Idle.fbx"
    t.automated = True
    t.prompt = False
    t.replace_identical = True
    t.exporter = unreal.AnimSequenceExporterFBX()
    t.options = unreal.FbxExportOption()
    unreal.log("Rifle idle exported: %s" % unreal.Exporter.run_asset_export_task(t))
    raise SystemExit(0)
NAMES = ["A_ZS_Death_CrumpleFwd", "A_ZS_Death_CrumpleBack", "A_ZS_Death_TwistLeft", "A_ZS_Death_TwistRight"]
DEST = "/Game/ZS_Imported/Animations/Deaths"
log = open(OUT + "import_log.txt", "w")
skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")
tasks = []
for n in NAMES:
    ui = unreal.FbxImportUI()
    ui.import_mesh = False
    ui.import_as_skeletal = True
    ui.import_animations = True
    ui.import_materials = False
    ui.import_textures = False
    ui.skeleton = skel
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    ad = ui.anim_sequence_import_data
    ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    ad.set_editor_property("remove_redundant_keys", False)
    ad.set_editor_property("import_bone_tracks", True)
    ad.set_editor_property("convert_scene", True)
    ad.set_editor_property("convert_scene_unit", True)
    t = unreal.AssetImportTask()
    t.filename = OUT + n + ".fbx"
    t.destination_path = DEST
    t.destination_name = n
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.options = ui
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    log.write("imported: %s\n" % list(t.imported_object_paths))
idle = unreal.load_asset("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Idle")
def pose(a, bone, tm):
    tr = unreal.AnimationLibrary.get_bone_pose_for_time(a, bone, tm, False)
    l = tr.translation; r = tr.rotation.rotator()
    return "loc(%.1f,%.1f,%.1f) rot(%.0f,%.0f,%.0f)" % (l.x, l.y, l.z, r.roll, r.pitch, r.yaw)
for b in ["pelvis", "spine_01", "thigh_l", "calf_l", "head", "upperarm_r"]:
    log.write("IDLE  %-10s %s\n" % (b, pose(idle, b, 0.0)))
for n in NAMES:
    a = unreal.load_asset(DEST + "/" + n)
    if not a:
        log.write("MISSING %s\n" % n); continue
    L = a.get_play_length()
    log.write("%s len %.2f skel %s\n" % (n, L, a.get_editor_property("skeleton").get_name()))
    for b in ["pelvis", "thigh_l", "calf_l", "head"]:
        log.write("   t0 %-10s %s | end %s\n" % (b, pose(a, b, 0.0), pose(a, b, L)))
log.close()
