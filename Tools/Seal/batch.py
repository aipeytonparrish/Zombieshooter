"""Everything the helpers have downloaded, made ready for the game: characters rigged, tiles made, props cut. Skips what is done.
  python Tools/Seal/batch.py [chars] [tiles] [props] [--jobs 3]
"""
import json, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
ART = ROOT + "/SourceArt/ThirdParty/SealAfghan/"; PY = sys.executable; TOOLS = ROOT + "/Tools/Seal/"
BL = "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe"
S = json.load(open(TOOLS + "assets.json")); T0 = time.time()
what = [a for a in sys.argv[1:] if a in ("chars", "tiles", "props")] or ["chars", "tiles", "props"]
jobs = int(sys.argv[sys.argv.index("--jobs") + 1]) if "--jobs" in sys.argv else 3
newer = lambda out, *src: os.path.exists(out) and all(os.path.getmtime(out) > os.path.getmtime(s) for s in src)


def run(label, *cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    tail = [l for l in (r.stdout + r.stderr).splitlines() if any(k in l for k in ("Error", "PROP", "Traceback", "DONE", "done"))][-3:]
    print("%5.0fs %s: %s %s" % (time.time() - T0, label, "ok" if r.returncode == 0 else "FAILED %d" % r.returncode, tail), flush=True); return r.returncode == 0


def pull(name):     # the textures out of the model file
    g = ART + "glb/" + name
    return newer(g + ".png", g + ".glb") or run("extract " + name, PY, "-I", TOOLS + "glb_extract.py", g + ".glb")


def char(sk, c):
    src, rig = ART + "glb/%s.glb" % c["src"], ART + "motion/rig/%s.glb" % c["src"]; out = ROOT + "/Saved/Blender/Meshy/%s/%s.fbx" % (sk, sk)
    if not (os.path.exists(src) and os.path.exists(rig)) or newer(out, src, rig): return
    if not pull(c["src"]): return
    bare = rig[:-4] + "_bare.glb"
    if newer(bare, rig) or run("strip " + sk, PY, "-I", TOOLS + "glb_strip.py", rig):
        run("rig " + sk, BL, "-b", "--factory-startup", "--python", TOOLS + "rig_char.py", "--", "--in", src, "--rig", bare, "--name", sk, "--height", str(c["height"]))


def tile(name, t):
    src = ART + "ref/%s.png" % t.get("src", name); out = ROOT + "/Saved/Blender/Seal/" + name
    if not os.path.exists(src) or newer(out + "_C.png", src): return
    a = []
    for k in ("bump", "rough", "edge", "flat", "crop", "size", "soft"):
        if k in t: a += ["--" + k, str(t[k])]
    run("tile " + name, PY, "-I", TOOLS + "make_tiling.py", src, out, *a)


def prop(name, p):
    src = p.get("src", name); g = ART + "glb/%s.glb" % src
    if not os.path.exists(g) or newer(ROOT + "/Saved/Blender/Seal/%s.fbx" % name, g): return
    if pull(src): run("prop " + name, BL, "-b", "--factory-startup", "--python", TOOLS + "prep_props.py", "--", name)


with ThreadPoolExecutor(jobs) as ex:
    if "tiles" in what: [ex.submit(tile, n, t) for n, t in S["tiles"].items()]
    if "chars" in what: [ex.submit(char, n, c) for n, c in S["chars"].items() if c.get("src")]
    if "props" in what: [ex.submit(prop, n, p) for n, p in S["props"].items() if "own" not in p]
print("batch done %.0f s" % (time.time() - T0))
