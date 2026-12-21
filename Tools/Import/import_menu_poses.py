"""The front end's relaxed poses made in Blender (Tools/Blender/make_menu_poses.py), into the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_menu_poses.py"
      imports Saved/Blender/Menu/A_ZS_Menu_*.fbx onto the UE4 mannequin skeleton the rifle clips use, into
      /Game/ZS_Imported/Animations/Menu (git-ignored: derived from the pack), and logs a few bone poses to check.
"""
import os
import sys
import unreal
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Blender", "Menu").replace("\\", "/") + "/"
NAMES = ["A_ZS_Menu_AtEase", "A_ZS_Menu_AtEaseB", "A_ZS_Menu_Sit", "A_ZS_Menu_Kneel"]
DEST = "/Game/ZS_Imported/Animations/Menu"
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
