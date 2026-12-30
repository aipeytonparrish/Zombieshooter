# Contact sheets of the captured footage (8 frames a clip, 6 clips a sheet), with Blender's own movie reader.
#   blender -b --factory-startup --python Tools/Seal/video_sheet.py -- <folder> <out.png prefix> [names...]
import bpy, sys, os
import numpy as np
a = sys.argv[sys.argv.index("--") + 1:]; D, OUT = a[0], a[1]; names = a[2:] or sorted(f[:-4] for f in os.listdir(D) if f.endswith(".mp4"))
sc = bpy.context.scene; sc.render.resolution_x = 240; sc.render.resolution_y = 135; sc.render.image_settings.file_format = "PNG"; sc.view_settings.view_transform = "Standard"
sc.sequence_editor_create(); rows = []
for n in names:
    for s in list(sc.sequence_editor.strips): sc.sequence_editor.strips.remove(s)
    st = sc.sequence_editor.strips.new_movie(n, os.path.join(D, n + ".mp4"), 1, 1, fit_method="FIT"); L = st.frame_final_duration; r = []
    for i in range(8):
        sc.frame_set(1 + int((L - 2) * i / 7)); sc.render.filepath = OUT + "_tmp.png"; bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(OUT + "_tmp.png", check_existing=False); p = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(p); r.append(p.reshape(135, 240, 4)); bpy.data.images.remove(im)
    rows.append(np.concatenate(r, 1)); print("SHEET", n, L)
for k in range(0, len(rows), 6):
    g = np.concatenate(rows[k:k + 6][::-1], 0); im = bpy.data.images.new("s", g.shape[1], g.shape[0]); im.pixels.foreach_set(g.ravel()); im.filepath_raw = OUT + "_%d.png" % (k // 6); im.file_format = "PNG"; im.save()
