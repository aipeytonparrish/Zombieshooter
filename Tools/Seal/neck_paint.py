# The neck made by neck_make.py wore one even piece of skin, so it met the head in a hard line: another tone on some men, a bare gash
# up into the hair on others. Here every neck gets its own piece of the man's picture, painted to start in the very colours of the head
# above it and to fade into his skin. Three steps, each safe to run again:
#   blender -b --factory-startup --python Tools/Seal/neck_paint.py -- --step look --men AB --tmp DIR     what is where (nothing is changed)
#   python Tools/Seal/neck_paint.py paint AB DIR [M]                                                        paints Saved/Blender/Seal/kit/T_SK_ZS_Op?_{C,N,M}.png
#   blender -b --factory-startup --python Tools/Seal/neck_paint.py -- --step wear --men AB --tmp DIR     the necks of all heads use it
# then Tools/Body/fbx_root.py --fix on the heads, and import_kit.sh SK_ZS_OpA ...
import sys, os, glob, math
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); CH = ROOT + "/Saved/Blender/Meshy/"; TEX = ROOT + "/Saved/Blender/Seal/kit/"
STEP, NC = 0.004, 288      # a row of the neck (metres), columns looked at


def load(f):
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); ob = next(o for o in bpy.data.objects if o.type == "MESH"); me = ob.data; bpy.context.view_layer.update()
    me.calc_loop_triangles(); T = np.array([list(t.vertices) for t in me.loop_triangles]); TL = np.array([list(t.loops) for t in me.loop_triangles])
    uv = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 2); M = np.array(ob.matrix_world); P = np.array([list(v.co) for v in me.vertices]) @ M[:3, :3].T + M[:3, 3]
    bone = lambda b: np.array(arm.matrix_world @ arm.data.bones[b].head_local); return arm, ob, T, TL, uv, P, bone("head"), bone("neck_01")


def neck_of(T, TL, uv, P, H):      # the made neck's faces: they all wear the same small spot of the picture (or, once painted, the painted piece)
    c = P[T].mean(1); m = uv[TL].mean(1); low = c[:, 2] < H[2] + 0.11; g = np.floor(m * 512).astype(int); key = g[:, 0] * 4096 + g[:, 1]; k, n = np.unique(key[low], return_counts=True); best = None
    for q in k[np.argsort(-n)[:6]]:
        mid = np.median(m[low & (key == q)], 0); box = low & (np.abs(m - mid).max(1) < 0.0075); s = int(box.sum())
        if best is None or s > best[0]: best = (s, box)
    return best[1]


def line(H, N1): return lambda z: np.interp(z, [N1[2], H[2], H[2] + 0.06], [N1[1] - 0.008, H[1] - 0.008, H[1] - 0.008])


if len(sys.argv) > 1 and sys.argv[1] == "paint":
    from PIL import Image, ImageDraw
    from PIL import ImageFilter
    Image.MAX_IMAGE_PIXELS = None; DIR = sys.argv[3]; LUM = np.array([.3, .59, .11])

    def soft(a, sx, sy=0):      # round the ring, and up and down
        for s, ax in ((sx, 0), (sy, 1)):
            if s <= 0: continue
            h = int(3 * s) + 1; k = np.exp(-0.5 * (np.arange(-h, h + 1) / s) ** 2); k /= k.sum(); pad = [(0, 0)] * a.ndim; pad[ax] = (h, h); b = np.pad(a, pad, mode="wrap" if ax == 0 else "edge"); a = np.apply_along_axis(lambda v: np.convolve(v, k, "valid"), ax, b)
        return a

    for X in sys.argv[2]:
        d = np.load(DIR + "/neck_%s.npz" % X); hit, Z, face = d["hit"], d["z"], d["skin"]; known = np.isfinite(hit[..., 0]); nz = len(Z)
        # a free place in the picture, clear of everything he wears
        R = 2048; im = Image.new("L", (R, R), 0); dr = ImageDraw.Draw(im)
        for t in d["uvs"]: dr.polygon([(float(p[0] * R), float((1 - p[1]) * R)) for p in t], fill=1, outline=1)
        busy = np.array(im.filter(ImageFilter.MaxFilter(5))) > 0; I = np.pad(busy.astype(np.int64).cumsum(0).cumsum(1), ((1, 0), (1, 0))); at = None
        for w in range(112, 28, -4):      # (the largest that fits, lying or standing: round the neck is the long side)
            for a, b in ((w, w // 2), (w // 2, w)):
                free = (I[b:, a:] - I[:-b, a:] - I[b:, :-a] + I[:-b, :-a]) == 0
                if free.any(): y, x = np.argwhere(free)[0]; at = (x / R, 1 - y / R, a / R, b / R, float(b > a)); break
            if at: break
        if not at: print("PAINT", X, "no room"); continue
        u0, v1, WU, HU, up_ = at
        C = Image.open(TEX + "T_SK_ZS_Op%s_C.png" % X).convert("RGB"); N = Image.open(TEX + "T_SK_ZS_Op%s_N.png" % X).convert("RGB"); Mk = Image.open(TEX + "T_SK_ZS_Op%s_M.png" % X)
        def take(pic, blur):      # the colours the rays found
            s = pic.resize((2048, 2048), Image.LANCZOS) if pic.size[0] != 2048 else pic; a = np.array(s).astype(float); q = np.zeros((NC, nz, a.shape[2])); u = np.nan_to_num(hit) % 1; q[:] = a[np.clip(((1 - u[..., 1]) * 2048).astype(int), 0, 2047), np.clip((u[..., 0] * 2048).astype(int), 0, 2047)]; return q
        c = take(C, 1); m = take(Mk, 1); rim = np.array([np.argmax(known[a]) if known[a].any() else nz - 1 for a in range(NC)])
        # the edge's own colour: the middle one of the first centimetre of the head, column by column, then softened round the ring
        near = lambda a, src: np.median(np.concatenate([src[(a + o) % NC][known[(a + o) % NC]][1:6] for o in (-2, -1, 0, 1, 2)] + [src[a][-1:]]), 0)
        e = np.stack([near(a, c) for a in range(NC)]); em = np.stack([near(a, m) for a in range(NC)])
        mx, mn = e.max(1), e.min(1); hue = np.degrees(np.arctan2(1.7320508 * (e[:, 1] - e[:, 2]), 2 * e[:, 0] - e[:, 1] - e[:, 2])) % 360; lum = e @ LUM; fl = (face * 255) @ LUM; skin = (hue > 4) & (hue < 40) & (lum > 0.62 * fl) & (mx - mn > 0.15 * mx)
        front = np.cos(np.arange(NC) / NC * 2 * math.pi) < 0.35      # (not the back of his head)
        base = np.median(e[skin & front], 0) if (skin & front).sum() > 20 else np.median(e[skin], 0) if skin.sum() > 20 else face * 255 * 0.9
        if base @ LUM < 0.72 * fl: base = base * (0.72 * fl / (base @ LUM))
        bm = np.median(em[skin], 0) if skin.sum() > 10 else np.median(em, 0); bm[0] = max(bm[0], 205); em[:, 0] = np.maximum(em[:, 0], 150)      # (the scan's shade under his jaw does not go on down his neck)
        hair = lum < 0.6 * (base @ LUM); odd = ~skin & ~hair; e[odd] = base; em[odd] = bm
        e = soft(e, 3); em = soft(em, 3); hs = soft(hair.astype(float)[:, None], 3)[:, 0]
        # hair runs down to where it ends on either side of a gap, then thins out; skin fades slowly
        r = rim.astype(float); lo = np.array([np.percentile(r[(a + np.arange(-28, 29)) % NC], 25) for a in range(NC)]); hold = np.minimum(r, np.maximum(lo, r - 0.07 / 0.002)); hold = np.where(hs > 0.5, hold, r); hold = soft(hold[:, None], 2)[:, 0]; L = (0.030 * (1 - hs) + 0.013 * hs) / 0.002
        J = np.arange(nz)[None, :]; t = np.clip((hold[:, None] - J) / L[:, None], 0, 1); t = (t * t * (3 - 2 * t))[..., None]
        rs = np.random.default_rng(7); rough = soft(rs.normal(size=(NC, nz)), 0.8, 2.2); rough /= rough.std(); fine = soft(rs.normal(size=(NC, nz)), .7, .7); fine /= fine.std(); edge = (t[..., 0] * (1 - t[..., 0]) * 4) * hs[:, None]; t = np.clip(t + (0.16 * rough * edge)[..., None], 0, 1)
        out = e[:, None] * (1 - t) + base * t; out = out * (1 + 0.018 * fine + 0.05 * rough * (1 - t[..., 0]) * hs[:, None])[..., None]; outm = em[:, None] * (1 - t) + bm * t
        kn = soft(known.astype(float), 1.5, 1.5)[..., None] * known[..., None]; kn = np.clip(kn * 1.6 - .6, 0, 1); out = out * (1 - kn) + c * kn; outm = outm * (1 - kn) + m * kn      # (under the ragged edge: the head's own colours)
        out = np.concatenate([out, out[:1]]); outm = np.concatenate([outm, outm[:1]])
        def put(pic, arr):
            s = pic.size[0]; x0, x1, y0, y1 = int(u0 * s), int((u0 + WU) * s), int((1 - v1) * s), int((1 - v1 + HU) * s); a = np.clip(arr if up_ else arr.transpose(1, 0, 2)[::-1], 0, 255).round().astype(np.uint8); a = a[::-1] if up_ else a; g = max(1, s // 1024); pt = Image.merge(pic.mode, [b.resize((x1 - x0, y1 - y0), Image.BICUBIC) for b in Image.fromarray(a, pic.mode).split()])      # (one by one: with an empty fourth channel Pillow blacks out the other three, and his neck shone like glass)
            big = Image.fromarray(np.pad(np.array(pt), ((g, g), (g, g), (0, 0)), mode="edge"), pic.mode); pic.paste(big, (x0 - g, y0 - g)); return pic
        flat = np.zeros_like(out); flat[:] = (128, 128, 255)
        for k_, pic, arr in (("C", C, out), ("N", N, flat), ("M", Mk, outm)):
            if len(sys.argv) < 5 or k_ in sys.argv[4]: put(pic, arr).save(TEX + "T_SK_ZS_Op%s_%s.png" % (X, k_), compress_level=1)
        np.save(DIR + "/at_%s.npy" % X, np.array([u0, v1, Z[0], Z[-1], WU, HU, up_])); Image.fromarray(np.clip(np.concatenate([np.where(known[..., None], c, 0), out[:NC]], 1).transpose(1, 0, 2)[::-1], 0, 255).astype(np.uint8)).save(DIR + "/see_%s.png" % X)
        print("PAINT", X, "at %.3f %.3f, %.3f by %.3f" % (u0, v1, WU, HU), "skin", base.round(), "face", (face * 255).round(), "hair %.0f%%" % (hair.mean() * 100), "odd %.0f%%" % (odd.mean() * 100), "rough", bm.round(), flush=True)
    sys.exit()

import bpy, json
from mathutils import Vector
from mathutils.bvhtree import BVHTree
argv = sys.argv[sys.argv.index("--") + 1:]; A = dict(zip([a.lstrip("-") for a in argv[::2]], argv[1::2])); DIR = A["tmp"]
for X in A["men"]:
    n = "SK_ZS_Op" + X; heads = [CH + n + "/" + n + "_Head.fbx"] + [g for g in sorted(glob.glob(CH + n + "/" + n + "_Head*.fbx")) if not g.endswith("_Head.fbx")]
    if A["step"] == "look":
        arm, ob, T, TL, uv, P, H, N1 = load(heads[0]); nk = neck_of(T, TL, uv, P, H); cy = line(H, N1); uvs = [uv[TL][~nk]]; zs = P[T[nk]][:, :, 2]; Z = np.arange(zs.min(), zs.max() + 0.002, 0.002)
        bvh = BVHTree.FromPolygons([Vector(p) for p in P], [tuple(int(i) for i in t) for t in T[~nk]]); own = np.where(~nk)[0]; hit = np.full((NC, len(Z), 2), np.nan); nb = BVHTree.FromPolygons([Vector(p) for p in P], [tuple(int(i) for i in t) for t in T[nk]])
        for a in range(NC):
            th = a / NC * 2 * math.pi; d = Vector((math.sin(th), math.cos(th), 0))
            for j, z in enumerate(Z):
                o = Vector((H[0], cy(z), z)) ; g = nb.ray_cast(o + d * 0.16, -d, 0.16); far = (g[3] if g[0] is not None else 0.10); q = bvh.ray_cast(o + d * (0.16 - far + 0.014), -d, 0.024)      # (from just outside the neck, inwards)
                if q[0] is None: continue
                k = own[q[2]]; p0, p1, p2 = P[T[k]]; e0, e1, v = p1 - p0, p2 - p0, np.array(q[0]) - p0; d00, d01, d11, d20, d21 = e0 @ e0, e0 @ e1, e1 @ e1, v @ e0, v @ e1; den = d00 * d11 - d01 * d01
                if abs(den) < 1e-18: continue
                b1 = (d11 * d20 - d01 * d21) / den; b2 = (d00 * d21 - d01 * d20) / den; hit[a, j] = uv[TL[k]].T @ np.array([1 - b1 - b2, b1, b2])
        for f in heads[1:] + [CH + n + "/" + n + "_%s.fbx" % p for p in ("Top", "Legs", "LegsLong", "Hands", "Feet", "FeetIn")]:
            if os.path.exists(f) and "Head" not in f: q = load(f); uvs.append(q[4][q[3]])
        np.savez(DIR + "/neck_%s.npz" % X, hit=hit, z=Z, uvs=np.concatenate(uvs), skin=np.array(json.load(open(CH + n + "/kit.json"))["face"])); print("LOOK", X, "neck faces", int(nk.sum()), "of", len(T), "rows", len(Z), "seen %.2f" % np.isfinite(hit[..., 0]).mean(), flush=True); continue
    u0, v1, z0, z1, WU, HU, up_ = np.load(DIR + "/at_%s.npy" % X)
    for f in heads:
        arm, ob, T, TL, uv, P, H, N1 = load(f); cy = line(H, N1); q = uv[TL]; on = ((q[..., 0] > u0 - 1e-4) & (q[..., 0] < u0 + WU + 1e-4) & (q[..., 1] < v1 + 1e-4) & (q[..., 1] > v1 - HU - 1e-4)).all(1); nk = on if on.sum() > 1000 else neck_of(T, TL, uv, P, H); i = np.where(nk)[0]      # (painted before: all that is on the painted piece)
        for k in i:
            p = P[T[k]]; a = np.array([math.atan2(q[0] - H[0], q[1] - cy(q[2])) / (2 * math.pi) for q in p]) % 1.0
            if a.max() - a.min() > 0.5: a = np.where(a < 0.5, a + 1, a)
            a = np.clip(a, 0, 1); h = np.clip((p[:, 2] - z0) / (z1 - z0), 0, 1); uv[TL[k], 0] = u0 + WU * (h if up_ else a); uv[TL[k], 1] = v1 - HU + HU * (a if up_ else h)
        if X in A.get("lift", ""):      # (once: where the scan has a hole above the neck, its top edge goes up inside the head, so nobody sees through)
            import collections; ec = collections.Counter(tuple(sorted((int(t[a]), int(t[(a + 1) % 3])))) for t in T[nk] for a in range(3)); ed = {q for e, c_ in ec.items() if c_ == 1 for q in e}; Mi = np.linalg.inv(np.array(ob.matrix_world))
            for q in ed:
                p = P[q]
                if p[2] < (z0 + z1) / 2: continue
                v = np.array([H[0] + (p[0] - H[0]) * 0.93, cy(p[2]) + (p[1] - cy(p[2])) * 0.93, p[2] + 0.02]); ob.data.vertices[q].co = Mi[:3, :3] @ v + Mi[:3, 3]
        ob.data.uv_layers[0].data.foreach_set("uv", uv.ravel()); ob.data.update(); nm = os.path.basename(f)[:-4]; ob.data.materials.clear(); ob.data.materials.append(bpy.data.materials.new("M_" + nm)); ob.name = nm
        for o in bpy.data.objects: o.select_set(o in (arm, ob))
        bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=f, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, use_armature_deform_only=False, apply_unit_scale=True, global_scale=1.0, mesh_smooth_type="FACE", use_tspace=True, use_mesh_modifiers=False)
        print("WEAR", nm, int(nk.sum()), flush=True)
print("DONE")
