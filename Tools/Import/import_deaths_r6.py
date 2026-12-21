"""Round 6: the hit-and-fold death clips made in Blender (Tools/Blender/make_deaths_r6.py) into the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_deaths_r6.py"
      imports Saved/Blender/Deaths_r6/A_ZS_D6_*.fbx onto the UE4 mannequin skeleton the rifle clips and the 1947
      soldiers use, into /Game/ZS_Imported/Animations/Deaths_r6 (git-ignored: derived from the pack's skeleton), and
      logs each clip's length and a few bone poses (Saved/Blender/Deaths_r6/import_log.txt).
"""
import os
import unreal
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Blender", "Deaths_r6").replace("\\", "/") + "/"
NAMES = ["HeadBack", "HeadFwd", "ChestBack", "GutFold", "LegL", "LegR", "ShoulderL", "ShoulderR", "BackArch", "RunTumble", "KneelSlump", "SideL", "SideR"]
DEST = "/Game/ZS_Imported/Animations/Deaths_r6"
log = open(OUT + "import_log.txt", "w")
skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")
tasks = []
for n in NAMES:
    n = "A_ZS_D6_" + n
    if not os.path.exists(OUT + n + ".fbx"):
        unreal.log_warning("Deaths r6: no %s.fbx (run Tools/Blender/make_deaths_r6.py first)" % n)
        continue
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
def pose(a, bone, tm):
    tr = unreal.AnimationLibrary.get_bone_pose_for_time(a, bone, tm, False)
    l = tr.translation; r = tr.rotation.rotator()
    return "loc(%.1f,%.1f,%.1f) rot(%.0f,%.0f,%.0f)" % (l.x, l.y, l.z, r.roll, r.pitch, r.yaw)
ok = 0
for n in NAMES:
    a = unreal.load_asset(DEST + "/A_ZS_D6_" + n)
    if not a:
        log.write("MISSING %s\n" % n)
        unreal.log_warning("Deaths r6: MISSING %s" % n)
        continue
    ok += 1
    L = a.get_play_length()
    log.write("%s len %.2f skel %s\n" % (n, L, a.get_editor_property("skeleton").get_name()))
    for b in ["pelvis", "thigh_l", "head"]:
        log.write("   t0 %-10s %s | end %s\n" % (b, pose(a, b, 0.0), pose(a, b, L)))
    unreal.log("Deaths r6: %s imported, %.2f s" % (n, L))
unreal.log("Deaths r6: %d of %d clips in %s" % (ok, len(NAMES), DEST))
log.close()
