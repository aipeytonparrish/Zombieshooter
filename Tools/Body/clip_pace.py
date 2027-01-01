# The ground speed a walking or running clip was really made at: how fast the planted foot goes back under the hips.
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script="<repo>/Tools/Body/clip_pace.py /Game/Path/Clip ..." -nullrhi   (writes Saved/clip_pace.txt)
import sys, unreal
out = []
opt = unreal.AnimPoseEvaluationOptions()
for path in sys.argv[1:]:
    seq = unreal.load_asset(path)
    if not seq: out.append("%s: not found" % path); continue
    L = seq.get_play_length(); N = max(20, int(L * 60)); pts = {"ball_l": [], "ball_r": []}; hips = []
    for i in range(N + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq, min(L - 1e-3, L * i / N), opt)
        for b in pts:
            t = unreal.AnimPoseExtensions.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD).translation; pts[b].append((t.x, t.y, t.z))
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, "pelvis", unreal.AnimPoseSpaces.WORLD).translation; hips.append((t.x, t.y, t.z))
    dt = L / N; low = {b: min(p[2] for p in P) for b, P in pts.items()}; v = []
    for b, P in pts.items():
        for i in range(N):
            if P[i][2] < low[b] + 2.0 and P[i + 1][2] < low[b] + 2.0: v.append((((P[i + 1][0] - P[i][0]) ** 2 + (P[i + 1][1] - P[i][1]) ** 2) ** .5) / dt)
    v.sort(); hv = ((hips[-1][0] - hips[0][0]) ** 2 + (hips[-1][1] - hips[0][1]) ** 2) ** .5 / L
    out.append("%s: %.2f s, planted foot goes back at %.0f cm a second (middle of %d looks; a quarter under %.0f, a quarter over %.0f); hips travel %.0f" % (seq.get_name(), L, v[len(v) // 2] if v else 0, len(v), v[len(v) // 4] if v else 0, v[3 * len(v) // 4] if v else 0, hv))
open(unreal.Paths.project_saved_dir() + "clip_pace.txt", "w").write("\n".join(out) + "\n")
