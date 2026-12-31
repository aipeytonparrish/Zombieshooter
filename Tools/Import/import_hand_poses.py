"""The hands on each 1947 gun, made in Blender (Tools/Blender/hand_poses.py), into the editor.

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="Tools/Import/import_hand_poses.py"
      imports Saved/Blender/Hands/A_ZS_Hand_<Gun>.fbx (two frames, finger bones only posed: the carry, then aimed) onto the
      UE4 mannequin skeleton the soldiers use, into /Game/ZS_Imported/Animations/Hands (git-ignored: derived), and logs a
      few finger bones to check. The game reads the finger bones' rotations out of them when a gun is made
      (AZSWeaponBase::LoadHandPose) and lays them on the hands in place of the worked-out wrap (zs.Grip.Pose).
"""
import os
import sys
import unreal
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Blender", "Hands").replace("\\", "/") + "/"
GUNS = ["Garand", "Thompson", "BAR", "MP40", "MG42", "G41", "G41B", "SFCQB", "SFSCAR", "SFDMR", "SFLMG", "SFShot", "SFAK", "SFPKM", "SFSVD", "SFM4", "SF416", "SFMK48", "SFBolt", "SFPDW"]
if len(sys.argv) > 1: GUNS = [g for g in GUNS if g in sys.argv[1:]]
DEST = "/Game/ZS_Imported/Animations/Hands"
log = open(OUT + "import_log.txt", "w")
def say(s):
    log.write(s + "\n"); unreal.log("[hands] " + s)
skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")
tasks = []
for g in GUNS:
    n = "A_ZS_Hand_" + g
    if not os.path.exists(OUT + n + ".fbx"):
        say("no file for %s" % g); continue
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
    say("imported: %s" % list(t.imported_object_paths))
idle = unreal.load_asset("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Idle")
def pose(a, bone, tm):
    tr = unreal.AnimationLibrary.get_bone_pose_for_time(a, bone, tm, False)
    r = tr.rotation.rotator()
    return "rot(%.0f,%.0f,%.0f)" % (r.roll, r.pitch, r.yaw)
BONES = ["index_01_r", "index_02_r", "middle_01_r", "middle_02_r", "thumb_01_r", "middle_01_l", "middle_02_l", "thumb_02_l", "hand_r", "upperarm_r"]
if idle:
    say("IDLE  " + " | ".join("%s %s" % (b, pose(idle, b, 0.0)) for b in BONES))
for g in GUNS:
    a = unreal.load_asset(DEST + "/A_ZS_Hand_" + g)
    if not a:
        say("MISSING %s" % g); continue
    L = a.get_play_length()
    say("%s len %.3f skel %s" % (g, L, a.get_editor_property("skeleton").get_name()))
    say("   carry " + " | ".join("%s %s" % (b, pose(a, b, 0.0)) for b in BONES))
    say("   aimed " + " | ".join("%s %s" % (b, pose(a, b, L)) for b in BONES))
log.close()
