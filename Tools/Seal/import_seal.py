"""The SEAL raid's art (Meshy models, tiling sets and motion clips prepared by the other scripts here) into the game.

  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="Tools/Seal/import_seal.py [name ...]" -unattended -nullrhi

What to bring in is in assets.json; anything already imported and not newer on disk is skipped unless named. Goes under
/Game/ZS_Imported (git-ignored). The master materials are ours: /Game/ZS/Materials/M_ZS_SealProp and M_ZS_SealTile.
"""
import json
import os
import sys
import time

import unreal

sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Import"))
import zs_import_common as zs  # noqa: E402
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Body"))
import body_standard  # noqa: E402      (Docs/BodyStandard.md: every body has its root, or it does not come in)

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")
SPEC = json.load(open(ROOT + "/Tools/Seal/assets.json"))
GLB = ROOT + "/SourceArt/ThirdParty/SealAfghan/glb/"
PREP = ROOT + "/Saved/Blender/Seal/"
CHAR = ROOT + "/Saved/Blender/Meshy/"
ANIM = ROOT + "/Saved/Blender/SealAnims/"
ONLY = [a for a in sys.argv[1:] if not a.startswith("-")]
mel, eal, E = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary, unreal
ST = unreal.MaterialSamplerType
white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
flat = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
LOG = open(ROOT + "/Saved/Blender/Seal/import_log.txt", "a")


def log(m):
    unreal.log_warning("[seal] " + m); LOG.write(time.strftime("%H:%M:%S ") + m + "\n"); LOG.flush()


def need(name, asset, *files):
    if ONLY:
        return any(o == name for o in ONLY)
    if not files or not all(os.path.exists(f) for f in files):
        return False
    pkg = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + asset[len("/Game/"):] + ".uasset"
    return not os.path.exists(pkg) or max(os.path.getmtime(f) for f in files) > os.path.getmtime(pkg)


class G:
    """A little shorthand for material graphs."""
    def __init__(self, path, **flags):
        folder, name = path.rsplit("/", 1)
        if eal.does_asset_exist(path):
            self.m = unreal.load_asset(path); mel.delete_all_material_expressions(self.m)
        else:
            self.m = zs.asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in flags.items():
            self.m.set_editor_property(k, v)
        self.y = -1600

    def n(self, cls, **p):
        self.y += 90
        self.made = getattr(self, 'made', {})
        e = mel.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), -1800 + (self.y % 900), self.y)
        for k, v in p.items():
            e.set_editor_property(k, v)
        self.made[cls] = e
        return e

    def last(self, cls):
        return self.made[cls]

    def link(self, a, b, pin):
        a, out = a if isinstance(a, tuple) else (a, "")
        if not mel.connect_material_expressions(a, out, b, pin):
            log("LINK FAILED %s.%s -> %s.%s" % (a.get_class().get_name(), out, b.get_class().get_name(), pin))
        return b

    def op(self, cls, *ins, **p):
        e = self.n(cls, **p)
        pins = {"LinearInterpolate": ("A", "B", "Alpha"), "Power": ("Base", "Exp"), "Saturate": ("",), "OneMinus": ("",), "ComponentMask": ("",),
                "Clamp": ("", "Min", "Max"), "Normalize": ("VectorInput",), "Abs": ("",), "Frac": ("",), "TruncateLWC": ("",), "DDX": ("Value",), "DDY": ("Value",)}.get(cls, ("A", "B"))
        for i, pin in zip(ins, pins):
            if i is not None:
                self.link(i, e, pin)
        return e

    def s(self, name, v):
        return self.n("ScalarParameter", parameter_name=name, default_value=v)

    def v(self, name, r, g, b):
        return self.n("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1))

    def tex(self, name, kind, uv=None, shared=True):
        k = {"color": ST.SAMPLERTYPE_COLOR, "normal": ST.SAMPLERTYPE_NORMAL, "mask": ST.SAMPLERTYPE_MASKS, "gray": ST.SAMPLERTYPE_LINEAR_GRAYSCALE}[kind]
        e = self.n("TextureSampleParameter2D", parameter_name=name, sampler_type=k, texture=flat if kind == "normal" else white)
        if shared:
            e.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        if uv:
            self.link(uv, e, "UVs")
        return e

    def out(self, e, prop, pin=""):
        if isinstance(e, tuple):
            e, pin = e
        mel.connect_material_property(e, pin, getattr(unreal.MaterialProperty, "MP_" + prop))

    def done(self):
        mel.recompile_material(self.m); eal.save_loaded_asset(self.m); return self.m


def air(g, cm, top, span):
    """Loose cloth in the wind: what hangs below Top (cm up the man as he was modelled) lifts off him and settles, in waves that
    run down it, never inwards, so nothing under it can come through. The cloth nearest the ground (his boots) is left alone."""
    w = g.n("Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="wind", code="float z=P.z; float m=saturate((Top-z)/Span); m=m*m*(3-2*m)*saturate((z-12)/8);\n"
            "float t=Tm+Ph*17; float gust=0.35+0.65*saturate(0.5+0.35*sin(t*0.61)+0.3*sin(t*1.37+1.3)); float w=0.5+0.32*sin(t*6.3+z*0.17+P.x*0.13)+0.18*sin(t*10.7+z*0.31-P.y*0.23+P.x*0.08);\nreturn N*(Cm*m*gust*w);")
    L_ = []
    for nm in ("P", "N", "Tm", "Ph", "Cm", "Top", "Span"):
        i = unreal.CustomInput(); i.set_editor_property("input_name", nm); L_.append(i)
    w.set_editor_property("inputs", L_)
    for nm, e in (("P", g.n("PreSkinnedPosition")), ("N", g.n("VertexNormalWS")), ("Tm", g.n("Time")), ("Ph", g.s("FlutterPhase", 0.0)), ("Cm", g.s("Flutter", cm)), ("Top", g.s("FlutterTop", top)), ("Span", g.s("FlutterSpan", span))): g.link(e, w, nm)
    return w


def prop_master(robe=False):
    g = G("/Game/ZS/Materials/M_ZS_SealRobe", used_with_skeletal_mesh=True, used_with_morph_targets=True) if robe else G("/Game/ZS/Materials/M_ZS_SealProp", used_with_nanite=True, used_with_instanced_static_meshes=True, used_with_skeletal_mesh=True, used_with_morph_targets=True)
    c = g.tex("BaseColor", "color"); n = g.tex("Normal", "normal"); r = g.tex("Roughness", "gray"); m = g.tex("Metallic", "gray"); ao = g.tex("AO", "gray")
    lum = g.op("DotProduct", (c, "RGB"), g.n("Constant3Vector", constant=unreal.LinearColor(0.3, 0.59, 0.11, 1)))
    sat = g.op("Max", g.op("LinearInterpolate", lum, (c, "RGB"), g.s("Saturation", 1.0)), None, const_b=0.0)
    col = g.op("Multiply", g.op("Power", sat, g.s("Contrast", 1.05)), g.v("Tint", 1, 1, 1))
    aol = g.op("LinearInterpolate", None, (ao, "R"), g.s("AOInColour", 0.45), const_a=1.0)
    col = g.op("Multiply", col, aol)
    # dust: the country's own colour settled on whatever faces up, broken by the texture's own light and dark
    nw = g.op("Transform", (n, "RGB")) if False else g.n("PixelNormalWS")
    up = g.op("ComponentMask", nw, r=False, g=False, b=True, a=False)
    d = g.op("Saturate", g.op("Multiply", g.op("Add", up, g.op("Multiply", lum, None, const_b=0.6)), g.s("Dust", 0.0)))
    col = g.op("LinearInterpolate", col, g.v("DustColour", 0.42, 0.32, 0.21), d)
    g.out(col, "BASE_COLOR"); g.out((n, "RGB"), "NORMAL"); g.out((ao, "R"), "AMBIENT_OCCLUSION")
    rr = g.op("Saturate", g.op("Multiply", (r, "R"), g.s("RoughnessScale", 1.0)))
    g.out(g.op("LinearInterpolate", rr, None, d, const_b=0.95), "ROUGHNESS")
    g.out(g.op("Multiply", (m, "R"), g.op("Multiply", g.s("MetalScale", 1.0), g.op("OneMinus", d))), "METALLIC")
    g.out(g.s("Specular", 0.45), "SPECULAR")
    if robe: g.out(air(g, 0.9, 98.0, 40.0), "WORLD_POSITION_OFFSET")
    return g.done()


def tile_master():
    """Tiling surfaces for our own architecture: laid by the mesh's UVs (metres), with big slow light and dark over it, and
    damp or dust climbing from the ground (the mesh's vertex red = how near the foot of the wall)."""
    g = G("/Game/ZS/Materials/M_ZS_SealTile", used_with_nanite=True, used_with_instanced_static_meshes=True)
    uv = g.op("Multiply", g.n("TextureCoordinate"), g.s("Tiling", 0.4))
    c = g.tex("BaseColor", "color", uv); n = g.tex("Normal", "normal", uv); o = g.tex("ORH", "mask", uv)
    uv2 = g.op("Multiply", g.n("TextureCoordinate"), g.s("MacroTiling", 0.043))
    mac = g.tex("ORHMacro", "mask", uv2)
    k = g.op("LinearInterpolate", g.s("MacroDark", 0.72), g.s("MacroLight", 1.18), (mac, "B"))
    col = g.op("Multiply", g.op("Multiply", (c, "RGB"), k), g.v("Tint", 1, 1, 1))
    vc = g.n("VertexColor")
    foot = g.op("Saturate", g.op("Multiply", (vc, "R"), g.op("Add", (o, "B"), None, const_b=0.35)))
    col = g.op("LinearInterpolate", col, g.op("Multiply", g.v("FootColour", 0.36, 0.27, 0.18), (c, "RGB")) if False else g.v("FootColour", 0.36, 0.27, 0.18), g.op("Multiply", foot, g.s("Foot", 0.6)))
    col = g.op("Multiply", col, g.op("LinearInterpolate", None, (o, "R"), g.s("AOInColour", 0.6), const_a=1.0))
    g.out(col, "BASE_COLOR")
    nn = g.op("Multiply", (n, "RGB"), g.op("AppendVector", g.op("AppendVector", g.s("Bump", 1.0), g.s("Bump", 1.0)), g.n("Constant", r=1.0)))
    g.out(g.op("Normalize", nn), "NORMAL")
    g.out(g.op("Saturate", g.op("Multiply", (o, "G"), g.s("RoughnessScale", 1.0))), "ROUGHNESS"); g.out((o, "R"), "AMBIENT_OCCLUSION"); g.out(g.s("Specular", 0.3), "SPECULAR")
    return g.done()


def adobe_master():
    """Mud walls: plaster, and the brick under it where the mesh says it has fallen (vertex green); damp and dust at the
    foot (vertex red); slow light and dark over the whole wall so no two metres are the same."""
    g = G("/Game/ZS/Materials/M_ZS_SealAdobe", used_with_nanite=True, used_with_instanced_static_meshes=True)
    c = g.n("Custom", code=ADOBE, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="mud")
    outs = []
    for nm, ty in (("Nrm", "FLOAT3"), ("Rough", "FLOAT1"), ("Occ", "FLOAT1")):
        o = unreal.CustomOutput(); o.set_editor_property("output_name", nm); o.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, "CMOT_" + ty)); outs.append(o)
    tex = [("A", "color"), ("AN", "normal"), ("AO", "mask"), ("B", "color"), ("BN", "normal"), ("BO", "mask")]
    custom(g, c, outs, tex, [("UV", g.n("TextureCoordinate")), ("DU", g.op("DDX", g.n("TextureCoordinate"))), ("DV", g.op("DDY", g.n("TextureCoordinate"))), ("VC", g.n("VertexColor")), ("WP", g.op("TruncateLWC", g.n("WorldPosition"))),
        ("ScaleA", g.s("ScaleA", 0.4)), ("ScaleB", g.s("ScaleB", 0.55)), ("Tint", g.v("Tint", 1, 1, 1)), ("Foot", g.v("FootColour", 0.30, 0.225, 0.15)), ("FootAmount", g.s("FootAmount", 0.7)), ("Bump", g.s("Bump", 1.0)), ("Macro", g.s("Macro", 0.3)), ("Fallen", g.s("Fallen", 1.0))])
    g.out(c, "BASE_COLOR"); g.out((c, "Nrm"), "NORMAL"); g.out((c, "Rough"), "ROUGHNESS"); g.out((c, "Occ"), "AMBIENT_OCCLUSION"); g.out(g.s("Specular", 0.25), "SPECULAR"); return g.done()


NOISE = """struct FN { float H(float2 p) { p = frac(p * float2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return frac((p.x + p.y) * p.x); }
 float N(float2 p) { float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f); return lerp(lerp(H(i), H(i + float2(1, 0)), f.x), lerp(H(i + float2(0, 1)), H(i + 1), f.x), f.y); }
 float F(float2 p) { return N(p) * 0.55 + N(p * 2.13 + 7.7) * 0.29 + N(p * 4.31 + 3.1) * 0.16; } }; FN n;
#define SMP GetMaterialSharedSampler(ASampler, View.MaterialTextureBilinearWrapedSampler)
#define TG(T, uv, k) Texture2DSampleGrad(T, SMP, uv, (k) * DU, (k) * DV)
"""
ADOBE = NOISE + """float3 a = TG(A, UV * ScaleA, ScaleA).rgb; float3 ao = TG(AO, UV * ScaleA, ScaleA).rgb; float3 na = UnpackNormalMap(TG(AN, UV * ScaleA, ScaleA)).xyz;
float2 q = WP.xy * 0.01 + WP.z * float2(0.007, 0.004); float big = n.F(q * 0.45 + 11), mid = n.F(q * 1.7);
float d = saturate((VC.g * Fallen - (ao.b - 0.5) * 0.5 - 0.42) * 6);
float rough = ao.g, occ = ao.r; float3 col = a * lerp(1 - Macro, 1 + Macro * 0.75, big) * lerp(0.93, 1.05, mid);
if (d > 0.002) { float3 b = TG(B, UV * ScaleB, ScaleB).rgb; float3 bo = TG(BO, UV * ScaleB, ScaleB).rgb; float3 nb = UnpackNormalMap(TG(BN, UV * ScaleB, ScaleB)).xyz;
 float rim = saturate(1 - abs(d - 0.35) * 2.6); col = lerp(col, b * 0.86, d) * (1 - rim * 0.28); na = lerp(na, nb, d); rough = lerp(rough, bo.g, d); occ = lerp(occ, bo.r, d) * (1 - rim * 0.3); }
float foot = saturate(VC.r * 1.25 + (mid - 0.5) * 0.7 * (VC.r > 0.01)) * FootAmount; col = lerp(col, Foot * (0.6 + dot(col, 0.6)), foot * 0.75);
float streak = saturate(n.F(float2(WP.x + WP.y, WP.z * 0.06) * 0.045) - 0.55) * 1.2; col *= 1 - streak * 0.4;
Nrm = normalize(float3(na.xy * Bump, na.z)); Rough = saturate(rough); Occ = occ; return col * Tint * lerp(1, occ, 0.5);"""

GROUND = NOISE + """float2 p = WP.xy * 0.01; float3 Nv = normalize(VN); float slope = 1 - Nv.z; float dist = length(WP - CP) * 0.01; float far = saturate((dist - 9) / 55); float vf = saturate((dist - 160) / 700);
float m1 = n.F(p * 0.05), m2 = n.F(p * 0.31 + 9), m3 = n.F(p * 1.3 + 4);
float ridge = saturate(VC.b * 5.5) * (1 - VC.a) * saturate((dist - 150) / 120), m0 = n.F(p * 0.011 + 3); float wC = smoothstep(0.20, 0.36, slope + ridge * 0.30 + (m2 - 0.5) * 0.20 + (m3 - 0.5) * 0.10 + (m1 - 0.5) * 0.14 + (m0 - 0.5) * 0.18 * saturate(dist / 200)), wS = smoothstep(0.07, 0.17, slope + (m1 - 0.5) * 0.12) * (1 - VC.a * 0.6);
float wG = saturate((VC.g - 0.25 + (m3 - 0.5) * 0.5) * 2.4), wF = saturate((VC.b - 0.35 + (m3 - 0.5) * 0.3) * 4), wP = saturate((VC.r - 0.3 + (m3 - 0.5) * 0.45) * 2.2), wR = saturate((m1 - 0.5 + (m2 - 0.5) * 0.8) * 3.5) * 0.85 * VC.a;
float3 col = 0; float2 nr = 0; float ro = 0; float hb = 0;
float vk = n.F(p * 0.031 + 21) * 9, vi = floor(vk), vb = smoothstep(0.25, 0.75, vk - vi); float2 vo0 = sin(float2(3, 7) * vi) * 3.7, vo1 = sin(float2(3, 7) * (vi + 1)) * 3.7;   // (which part of the picture lies here changes from place to place: from the air the river bed showed a grid)
#define LAYER(T, TN, k, w, r) { float h0 = 0; if ((w) > 0.004) { float3 c = TG(T, p * (k), (k)).rgb; float2 uf = float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) * (k) * 0.171 + 0.37; float3 cf = lerp(TG(T, uf + vo0, (k) * 0.171).rgb, TG(T, uf + vo1, (k) * 0.171).rgb, vb); float2 nn = UnpackNormalMap(TG(TN, p * (k), (k))).xy; c = lerp(c, cf, 0.3 + far * 0.5); if (vf > 0) { float2 pv = float2(p.x * 0.82 - p.y * 0.57, p.x * 0.57 + p.y * 0.82); c = lerp(c, TG(T, pv * (k) * 0.031, (k) * 0.031).rgb, vf * 0.85); } float l = dot(c, float3(0.4, 0.4, 0.2)); float a = saturate(((w) * 2 - 1 + (l - hb) * 1.1 * (1 - abs((w) * 2 - 1))) * 1.9 * 0.5 + 0.5); a = (w) >= 0.999 ? 1 : a; col = lerp(col, c, a); nr = lerp(nr, nn, a); ro = lerp(ro, r, a); hb = lerp(hb, l, a); } }
LAYER(A, AN, 0.31, 1.0, 0.93)
LAYER(GR, GRN, 0.42, wR * (1 - wP), 0.95)
{ float gl = dot(col, float3(0.3, 0.59, 0.11)); col = lerp(col, gl * float3(1.12, 1.0, 0.80), 0.55 * wR); }
LAYER(SC, SCN, 0.30, wS, 0.92)
LAYER(GV, GVN, 0.62, wG, 0.80)
LAYER(FD, FDN, 0.38, wF, 0.95)
LAYER(PT, PTN, 0.37, wP, 0.94)
float2 mu = p / 708.0 + 0.5; float3 mk = all(abs(p) < 353) ? Texture2DSampleGrad(MK, SMP, mu, DU / 708.0, DV / 708.0).rgb : float3(0, 0, 0.5); mk = lerp(mk, float3(0, 0, 0.5), smoothstep(0.30, 0.55, slope));
float wT = saturate((mk.g - 0.28 + (m3 - 0.5) * 0.55 + (m2 - 0.5) * 0.35) * 2.3) * (1 - wG * 0.6), wW = saturate((mk.r - 0.34 + (m3 - 0.5) * 0.75 + (m2 - 0.5) * 0.55) * 2.0), gn = saturate((mk.b - 0.56) * 2.6 + (m3 - 0.5) * 0.7 * step(0.56, mk.b)), rd = saturate((0.46 - mk.b) * 2.2);
LAYER(TD, TDN, 0.40, wT, 0.90)
LAYER(SW, SWN, 0.50, wW, 0.95)
col *= 1 - 0.42 * rd; ro -= 0.10 * rd; { float gl = dot(col, float3(0.3, 0.59, 0.11)); col = lerp(col, gl * float3(0.92, 1.0, 0.56), gn * 0.45); }
float3 N = normalize(Nv + float3(nr * lerp(1.15, 0.6, far), 0));
if (wC > 0.004) { float3 bw = pow(abs(Nv), 4); bw /= dot(bw, 1); float ks = 0.115; float3 q = WP * 0.01 * ks; float3 qx = DDXP * ks, qy = DDYP * ks; float3 c = 0; float3 na = 0;
 #define TP(T, uv, dx, dy) Texture2DSampleGrad(T, SMP, uv, dx, dy)
 if (bw.x > 0.02) { float2 u = float2(q.y, -q.z); float3 t = lerp(TP(CL, u, float2(qx.y, -qx.z), float2(qy.y, -qy.z)).rgb, TP(CL, u * 0.13, float2(qx.y, -qx.z) * 0.13, float2(qy.y, -qy.z) * 0.13).rgb, 0.35 + far * 0.35); t = lerp(t, TP(CL, float2(u.x * 0.8 + u.y * 0.25, u.y) * 0.019, float2(qx.y, -qx.z) * 0.019, float2(qy.y, -qy.z) * 0.019).rgb, vf * 0.8); c += bw.x * t; float2 nn = UnpackNormalMap(TP(CLN, u, float2(qx.y, -qx.z), float2(qy.y, -qy.z))).xy; nn += UnpackNormalMap(TP(CLN, u * 0.13, float2(qx.y, -qx.z) * 0.13, float2(qy.y, -qy.z) * 0.13)).xy * 1.3; na += bw.x * float3(0, nn.x, -nn.y); }
 if (bw.y > 0.02) { float2 u = float2(q.x, -q.z); float3 t = lerp(TP(CL, u, float2(qx.x, -qx.z), float2(qy.x, -qy.z)).rgb, TP(CL, u * 0.13, float2(qx.x, -qx.z) * 0.13, float2(qy.x, -qy.z) * 0.13).rgb, 0.35 + far * 0.35); t = lerp(t, TP(CL, float2(u.x * 0.8 + u.y * 0.25, u.y) * 0.019, float2(qx.x, -qx.z) * 0.019, float2(qy.x, -qy.z) * 0.019).rgb, vf * 0.8); c += bw.y * t; float2 nn = UnpackNormalMap(TP(CLN, u, float2(qx.x, -qx.z), float2(qy.x, -qy.z))).xy; nn += UnpackNormalMap(TP(CLN, u * 0.13, float2(qx.x, -qx.z) * 0.13, float2(qy.x, -qy.z) * 0.13)).xy * 1.3; na += bw.y * float3(nn.x, 0, -nn.y); }
 if (bw.z > 0.02) { c += bw.z * TP(CL, q.xy, qx.xy, qy.xy).rgb; float2 nn = UnpackNormalMap(TP(CLN, q.xy, qx.xy, qy.xy)).xy; na += bw.z * float3(nn, 0); }
 float beds = n.F(float2(WP.z * 0.0019 + m1 * 2.4 + m2 * 0.7, 3.3)); if (dist > 40) { float gk = saturate((dist - 40) / 160) * lerp(1.0, 0.45, saturate((dist - 1500) / 3000)); float3 hv = 0; for (int gi = 0; gi < 3; ++gi) { float2 gp = p + float2(gi == 1 ? 1.6 : 0, gi == 2 ? 1.6 : 0); float2 gw = gp + 9 * float2(n.F(gp * 0.021), n.F(gp * 0.021 + 40)); hv[gi] = abs(n.F(gw * 0.045) - 0.5) * 9 + abs(n.F(gw * 0.12 + 7) - 0.5) * 3.4; } na += float3(hv.x - hv.y, hv.x - hv.z, 0) * 0.42 * gk; c *= lerp(1, 0.62 + 0.13 * hv.x, gk); }
 c = lerp(c, c * float3(1.25, 1.02, 0.80), 0.75) * lerp(0.72, 1.28, beds); col = lerp(col, c * RockTint.rgb, wC); N = normalize(lerp(N, normalize(Nv + na * 1.1 * (1 - vf * 0.65)), wC)); ro = lerp(ro, 0.88, wC); }
col *= lerp(0.80, 1.18, m1) * lerp(0.92, 1.07, m2); float lum = dot(col, float3(0.3, 0.59, 0.11)); col = lerp(col, lum * float3(1.22, 1.0, 0.74), Dust * saturate(0.35 + far * 0.5) * (1 - wF * 0.7) * (1 - wG * 0.5) * (1 - gn * 0.8) * (1 - max(wT, wW) * 0.55));
Nrm = N; Rough = ro; Occ = saturate(0.55 + hb * 1.6); return col * Tint.rgb;"""


def custom(g, c, outs, tex, ins):
    names = [n_ for n_, _ in tex] + [n_ for n_, _ in ins]; arr = []
    for nm in names:
        i = unreal.CustomInput(); i.set_editor_property("input_name", nm); arr.append(i)
    c.set_editor_property("inputs", arr); c.set_editor_property("additional_outputs", outs)
    for nm, kind in tex:
        e = g.n("TextureObjectParameter", parameter_name="T_" + nm, sampler_type={"color": ST.SAMPLERTYPE_COLOR, "normal": ST.SAMPLERTYPE_NORMAL, "mask": ST.SAMPLERTYPE_MASKS}[kind], texture=flat if kind == "normal" else white); g.link(e, c, nm)
    for nm, e in ins:
        g.link(e, c, nm)


def ground_master():
    g = G("/Game/ZS/Materials/M_ZS_SealGround", used_with_nanite=True, tangent_space_normal=False)
    c = g.n("Custom", code=GROUND, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="ground"); outs = []
    for nm, ty in (("Nrm", "FLOAT3"), ("Rough", "FLOAT1"), ("Occ", "FLOAT1")):
        o = unreal.CustomOutput(); o.set_editor_property("output_name", nm); o.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, "CMOT_" + ty)); outs.append(o)
    wp = g.op("TruncateLWC", g.n("WorldPosition")); m = g.op("Multiply", wp, None, const_b=0.01); dx, dy = g.op("DDX", m), g.op("DDY", m)
    custom(g, c, outs, [(a + b, k) for a in ("A", "GR", "SC", "GV", "FD", "PT", "TD", "SW", "CL") for b, k in (("", "color"), ("N", "normal"))] + [("MK", "mask")],
           [("WP", wp), ("DDXP", dx), ("DDYP", dy), ("DU", g.op("ComponentMask", dx, r=True, g=True, b=False, a=False)), ("DV", g.op("ComponentMask", dy, r=True, g=True, b=False, a=False)), ("VN", g.n("VertexNormalWS")), ("VC", vc4(g)), ("CP", g.op("TruncateLWC", g.n("CameraPositionWS"))),
            ("Tint", g.v("Tint", 1, 1, 1)), ("RockTint", g.v("RockTint", 1.0, 0.92, 0.82)), ("Dust", g.s("Dust", 0.55))])
    g.out(c, "BASE_COLOR"); g.out((c, "Nrm"), "NORMAL"); g.out((c, "Rough"), "ROUGHNESS"); g.out((c, "Occ"), "AMBIENT_OCCLUSION"); g.out(g.s("Specular", 0.22), "SPECULAR"); return g.done()


def vc4(g):
    v = g.n("VertexColor"); return g.op("AppendVector", (v, ""), (v, "A"))


def texture(path, dest, kind, name=None, cap=0):
    if not os.path.exists(path):
        return None
    t = zs.import_texture(path, dest, {"gray": "mask"}.get(kind, kind))
    if not t:
        return None
    if kind == "normal":
        t.set_editor_property("flip_green_channel", False)
    if cap:
        t.set_editor_property("max_texture_size", cap)
    eal.save_loaded_asset(t)
    return t


def instance(path, parent, texs, scalars=None, vectors=None):
    folder, name = path.rsplit("/", 1)
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else zs.asset_tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, t in texs.items():
        if t:
            mel.set_material_instance_texture_parameter_value(mi, k, t)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1))
    eal.save_loaded_asset(mi)
    return mi


# What men walk and shoot against is the fallback mesh: a rock or a tree does not need 5,000 triangles of it, 200 times over.
LIGHT = ("tr_", "goat", "stall", "laundry", "pump", "threshing", "rock_", "tree_", "bush", "bricks", "sacks", "pots", "firewood", "drum_", "cart", "jerry", "satdish", "hay", "weapon_rack", "crate", "car_", "truck", "motorbike", "generator", "goat_pen", "rockets", "bed_", "cushions", "radio", "well")


def light(name):
    n = name.lower().replace("sm_", "")
    if n.startswith("tr_") and (n.endswith("_l") or "straw" in n or "stubble" in n): return 1.0
    return 0.12 if any(n.startswith(k) for k in LIGHT) else 1.0


def solid(mesh, nanite=True):
    keep = light(mesh.get_name())
    if nanite:
        s = mesh.get_editor_property("nanite_settings"); s.set_editor_property("enabled", True)
        for k, v in (("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES), ("fallback_percent_triangles", keep), ("keep_percent_triangles", 1.0)):
            s.set_editor_property(k, v)
        if mesh.get_name().endswith("_l"):
            try: s.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
            except Exception as e: log("no shape preservation: %s" % e)
        mesh.set_editor_property("nanite_settings", s)
    bs = mesh.get_editor_property("body_setup")
    if bs:
        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)


_opts = zs.static_mesh_fbx_options


def _with_colours(*a):
    ui = _opts(*a); ui.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE); return ui


zs.static_mesh_fbx_options = _with_colours


def mat(name, builder):
    p = "/Game/ZS/Materials/" + name
    return builder() if (not eal.does_asset_exist(p) or "materials" in ONLY) else unreal.load_asset(p)


PROP = mat("M_ZS_SealProp", prop_master)
if not PROP.get_editor_property("used_with_morph_targets"):      # (without it a face that moves is drawn in the engine's plain black-grey)
    PROP.set_editor_property("used_with_morph_targets", True); mel.recompile_material(PROP); eal.save_loaded_asset(PROP); log("prop material: morph targets on")
ROBE = mat("M_ZS_SealRobe", lambda: prop_master(True))      # (the same, on men whose clothes hang loose: they move in the wind)
TILE = mat("M_ZS_SealTile", tile_master)
ADOBEM = mat("M_ZS_SealAdobe", adobe_master)
GROUNDM = mat("M_ZS_SealGround", ground_master)


def leaf_master():
    """Leaves: cut out, lit through, no two trees quite one green, moved a little by the air."""
    g = G("/Game/ZS/Materials/M_ZS_SealLeaf", blend_mode=unreal.BlendMode.BLEND_MASKED, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, two_sided=True, used_with_nanite=True, used_with_instanced_static_meshes=True, opacity_mask_clip_value=0.4)
    c = g.tex("Leaf", "color"); vc = g.n("VertexColor"); rnd = g.n("VertexInterpolator"); g.link(g.n("PerInstanceRandom"), rnd, "")
    lum = g.op("DotProduct", (c, "RGB"), g.n("Constant3Vector", constant=unreal.LinearColor(0.3, 0.59, 0.11, 1)))
    tone = g.op("LinearInterpolate", g.v("ToneA", 0.86, 1.0, 0.62), g.v("ToneB", 1.22, 1.04, 0.58), g.op("Saturate", g.op("Add", g.op("Multiply", rnd, None, const_b=0.6), g.op("Multiply", (vc, "G"), None, const_b=0.4))))
    col = g.op("Multiply", g.op("LinearInterpolate", (c, "RGB"), g.op("Multiply", lum, tone), g.s("Tone", 0.55)), g.op("Multiply", g.s("Bright", 1.0), g.op("LinearInterpolate", None, None, (vc, "R"), const_a=0.55, const_b=1.05)))
    g.out(col, "BASE_COLOR"); g.out(g.op("Multiply", col, g.v("Through", 0.75, 0.95, 0.35)), "SUBSURFACE_COLOR"); g.out((c, "A"), "OPACITY_MASK"); g.out(g.s("Roughness", 0.72), "ROUGHNESS"); g.out(g.s("Specular", 0.22), "SPECULAR"); g.out(g.op("LinearInterpolate", None, None, (vc, "R"), const_a=0.45, const_b=1.0), "AMBIENT_OCCLUSION")
    side = g.n("TwoSidedSign"); g.out(g.op("AppendVector", g.n("Constant2Vector", r=0.0, g=0.0), side), "NORMAL")      # (the light is the crown's, whichever way a card is seen)
    w = g.n("Custom", code="float3 w = WP * 0.01; float t = Tm; float gust = 0.55 + 0.45 * sin(t * 0.37 + dot(w.xy, float2(0.05, 0.03))); float3 o = float3(sin(t * 1.9 + dot(w, float3(1.7, 1.1, 0.9))), cos(t * 1.6 + dot(w, float3(1.2, 1.9, 0.7))), 0.6 * sin(t * 2.7 + dot(w, float3(2.3, 0.7, 1.9)))); return o * gust * Tip * Amount;", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="air")
    arr = []
    for nm in ("WP", "Tm", "Tip", "Amount"):
        i = unreal.CustomInput(); i.set_editor_property("input_name", nm); arr.append(i)
    w.set_editor_property("inputs", arr)
    for nm, e in (("WP", g.op("TruncateLWC", g.n("WorldPosition", world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS))), ("Tm", g.n("Time")), ("Tip", (vc, "B")), ("Amount", g.s("Air", 2.2))): g.link(e, w, nm)
    g.out(w, "WORLD_POSITION_OFFSET"); return g.done()


LEAFM = mat("M_ZS_SealLeaf", leaf_master)
for nm in ("poplar", "mulberry"):
    d_ = "/Game/ZS_Imported/Seal/Tiles"
    if need("leaves", d_ + "/MI_leaf_" + nm, PREP + "leaf_%s_C.png" % nm):
        t = texture(PREP + "leaf_%s_C.png" % nm, d_, "color")
        t.set_editor_property("do_scale_mips_for_alpha_coverage", True); t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4)); eal.save_loaded_asset(t)
        instance(d_ + "/MI_leaf_" + nm, LEAFM, {"Leaf": t}, {"Tone": 0.6, "Bright": 1.12}, {"ToneA": (0.74, 1.0, 0.46), "ToneB": (1.02, 1.04, 0.50)}); log("leaves " + nm)

d_ = "/Game/ZS_Imported/Seal/Tiles"
if need("leaf_valley", d_ + "/MI_leaf_valley", PREP + "leaf_valley_C.png"):      # (the small plants keep the colours of their pictures: the tone only takes the edge off)
    t = texture(PREP + "leaf_valley_C.png", d_, "color", cap=4096); t.set_editor_property("do_scale_mips_for_alpha_coverage", True); t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4)); eal.save_loaded_asset(t)
    instance(d_ + "/MI_leaf_valley", LEAFM, {"Leaf": t}, {"Tone": 0.25, "Bright": 1.0, "Air": 3.0}, {"ToneA": (0.95, 0.98, 0.70), "ToneB": (1.12, 1.0, 0.66), "Through": (0.42, 0.38, 0.18)}); log("leaves valley")

for name, s in SPEC.get("tiles", {}).items():
    dest = "/Game/ZS_Imported/Seal/Tiles"; b = PREP + name
    if not need(name, dest + "/MI_" + name, b + "_C.png"):
        continue
    t = {"BaseColor": texture(b + "_C.png", dest, "color"), "Normal": texture(b + "_N.png", dest, "normal"), "ORH": texture(b + "_ORH.png", dest, "gray")}
    t["ORHMacro"] = t["ORH"]
    instance(dest + "/MI_" + name, TILE, t, s.get("scalars"), s.get("vectors"))
    log("tile " + name)

for name, s in SPEC.get("props", {}).items():
    dest = "/Game/ZS_Imported/Seal/Props"; src = s.get("src", name)
    if not need(name, dest + "/SM_" + name, PREP + name + ".fbx"):
        continue
    objs = zs.import_files([PREP + name + ".fbx"], dest + "/tmp", zs.static_mesh_fbx_options())
    mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh:
        log("FAILED prop " + name); continue
    target = dest + "/SM_" + name
    if eal.does_asset_exist(target):
        eal.delete_asset(target)
    eal.rename_asset(objs[0].split(".")[0], target); mesh = eal.load_asset(target)
    td = dest + "/T"; cap = s.get("tex", 4096); g = GLB.replace("SealAfghan", s.get("art", "SealAfghan")) + src
    t = {"BaseColor": texture(g + ".png", td, "color", cap=cap), "Normal": texture(g + "_normal.png", td, "normal", cap=min(cap, 4096)),
         "Roughness": texture(g + "_roughness.png", td, "gray", cap=2048), "Metallic": texture(g + "_metallic.png", td, "gray", cap=1024)}
    mi = instance(dest + "/MI_" + name, PROP, t, s.get("scalars"), s.get("vectors"))
    mesh.set_material(0, mi); solid(mesh); eal.save_loaded_asset(mesh)
    log("prop %s: %s" % (name, zs.describe_mesh(mesh)))

TD = "/Game/ZS_Imported/Seal/Tiles/"


def tile_tex(n_, k):
    p = TD + n_ + k; return unreal.load_asset(p) if eal.does_asset_exist(p) else None


# What the surfaces are in daylight, set on the textures themselves: the generated soil threw back 53-60 % of the light (dry
# soil: 25-30 %), so it burnt white through every door, and the plaster had four times as much red as blue in it.
#                 brightness, saturation
GRADE = {"mudplaster": (1.0, 0.56), "mudbrick": (0.92, 0.60), "ground_01": (0.50, 0.86), "dirt": (0.56, 0.80), "gravel": (0.66, 1.0), "grass": (0.62, 0.76), "field": (0.95, 0.80), "ceiling": (1.1, 0.70),
         "roofmud": (1.0, 0.80), "plasterwhite": (0.86, 1.0), "scree": (1.05, 0.9), "straw": (0.66, 0.92), "trampled": (0.86, 0.85), "barkpale": (0.62, 0.9), "barkdark": (0.80, 0.75)}
for n_, (br, sa) in GRADE.items():
    t = tile_tex(n_, "_C")
    if t and (abs(t.get_editor_property("adjust_brightness") - br) > 0.001 or abs(t.get_editor_property("adjust_saturation") - sa) > 0.001):
        t.set_editor_property("adjust_brightness", br); t.set_editor_property("adjust_saturation", sa); eal.save_loaded_asset(t); log("graded " + n_)

for nm, a_, b_, sc, ve in (("Adobe", "mudplaster", "mudbrick", {}, {"Tint": (0.86, 0.87, 0.90)}), ("AdobeGrey", "mudplaster", "mudbrick", {"Macro": 0.38}, {"Tint": (0.66, 0.70, 0.77)}), ("AdobePale", "mudplaster", "mudbrick", {}, {"Tint": (1.05, 1.09, 1.13)}),
        ("InWhite", "plasterwhite", "mudplaster", {"FootAmount": 0.45}, {"Tint": (0.92, 0.88, 0.80)}), ("InBlue", "plasterpaint", "mudplaster", {"FootAmount": 0.45}, {"Tint": (0.85, 0.85, 0.82)}), ("InMud", "mudplaster", "mudbrick", {"FootAmount": 0.4}, {"Tint": (0.84, 0.86, 0.90)}),
        ("Floor", "dirtfloor", "dirt", {"Macro": 0.35}, {}), ("Roof", "roofmud", "mudplaster", {"FootAmount": 0.0}, {"Tint": (1.05, 0.98, 0.88)}), ("Wood", "planks", "planks", {"ScaleA": 0.8, "Fallen": 0.0, "FootAmount": 0.0}, {"Tint": (0.75, 0.6, 0.48)}), ("Ceil", "ceiling", "ceiling", {"ScaleA": 0.9, "Fallen": 0.0, "FootAmount": 0.0}, {"Tint": (0.7, 0.66, 0.6)}),
        ("Iron", "roofmud", "roofmud", {"ScaleA": 1.5, "Fallen": 0.0, "FootAmount": 0.0}, {"Tint": (0.25, 0.25, 0.27)}),
        ("strawstalk", "straw", "straw", {"ScaleA": 1.0, "Fallen": 0.0, "FootAmount": 0.0, "Bump": 0.0}, {"Tint": (1.35, 1.34, 1.16)}),
        ("Stone", "stonewall", "stonewall", {"ScaleA": 0.5, "Fallen": 0.0}, {})):
    if (not eal.does_asset_exist(TD + "MI_" + nm) or "looks" in ONLY) and tile_tex(a_, "_C"):
        instance(TD + "MI_" + nm, ADOBEM, {"T_A": tile_tex(a_, "_C"), "T_AN": tile_tex(a_, "_N"), "T_AO": tile_tex(a_, "_ORH"), "T_B": tile_tex(b_, "_C"), "T_BN": tile_tex(b_, "_N"), "T_BO": tile_tex(b_, "_ORH")}, sc, ve); log("surface " + nm)
if (not eal.does_asset_exist(TD + "MI_Ground") or "looks" in ONLY) and tile_tex("cliff", "_C"):
    t = {}
    for k, n_ in (("A", "ground_01"), ("GR", "grass"), ("SC", "scree"), ("GV", "gravel"), ("FD", "field"), ("PT", "dirt"), ("TD", "trampled"), ("SW", "straw"), ("CL", "cliff")):
        t["T_" + k] = tile_tex(n_, "_C"); t["T_" + k + "N"] = tile_tex(n_, "_N")
    t["T_MK"] = texture(PREP + "ground_mask.png", TD[:-1], "gray")
    instance(TD + "MI_Ground", GROUNDM, t); log("surface Ground")
VAL = PREP + "valley/"; VD = "/Game/ZS_Imported/Seal/Valley"
for f in sorted(os.listdir(VAL)) if os.path.isdir(VAL) else []:
    n_ = f[:-4]
    if not (need("valley", VD + "/SM_" + n_, VAL + f)):
        continue
    objs = zs.import_files([VAL + f], VD + "/tmp", zs.static_mesh_fbx_options())
    if not objs:
        log("FAILED valley " + f); continue
    tg = VD + "/SM_" + n_
    if eal.does_asset_exist(tg):
        eal.delete_asset(tg)
    eal.rename_asset(objs[0].split(".")[0], tg); mesh = eal.load_asset(tg); mesh.set_material(0, unreal.load_asset(TD + "MI_Ground")); solid(mesh); eal.save_loaded_asset(mesh)
    log("valley %s: %s" % (n_, zs.describe_mesh(mesh)))

for name, s in SPEC.get("meshes", {}).items():     # our own Blender architecture: several slots, each named for a tile set
    dest = "/Game/ZS_Imported/Seal/Arch"
    if not need(name, dest + "/SM_" + name, PREP + name + ".fbx"):
        continue
    objs = zs.import_files([PREP + name + ".fbx"], dest + "/tmp", zs.static_mesh_fbx_options())
    if not objs:
        log("FAILED mesh " + name); continue
    target = dest + "/SM_" + name
    if eal.does_asset_exist(target):
        eal.delete_asset(target)
    eal.rename_asset(objs[0].split(".")[0], target); mesh = eal.load_asset(target)
    slots = []
    for i, sl in enumerate(mesh.get_editor_property("static_materials")):
        nm = str(sl.get_editor_property("imported_material_slot_name")).split(".")[0]
        path = s.get("mats", {}).get(nm, "/Game/ZS_Imported/Seal/Tiles/MI_" + {"InWall": "InWhite"}.get(nm, nm))
        mi = unreal.load_asset(path) if eal.does_asset_exist(path) else None
        if mi:
            mesh.set_material(i, mi)
        slots.append(nm + ("" if mi else "(MISSING)"))
    solid(mesh, s.get("nanite", True)); eal.save_loaded_asset(mesh)
    log("mesh %s: %s; slots %s" % (name, zs.describe_mesh(mesh), slots))

GUNM = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealGun") if eal.does_asset_exist("/Game/ZS/Materials/M_ZS_SealGun") else unreal.load_asset("/Game/ZS/Materials/M_ZS_SealProp")
MAGS = ROOT + "/Saved/Blender/Mags/"; PISTOLS = ("SFPistol", "SFP27", "SFP45", "SFP1911")     # (cut into slide and frame: pistol_cut.py)
for name, gun in SPEC.get("guns", {}).items():     # the body, the body without its magazine (_NM) and the magazine (_Mag)
    dest = "/Game/ZS_Imported/Weapons/Collection/" + gun; src = CHAR + name + "/"
    if not need(name, dest + "/SM_%s_Body" % gun, src + name + ".fbx"):
        continue
    t = {"BaseColor": texture(src + name + "_BaseColor.png", dest, "color"), "Normal": texture(src + name + "_Normal.png", dest, "normal"),
         "Roughness": texture(src + name + "_Roughness.png", dest, "gray"), "Metallic": texture(src + name + "_Metallic.png", dest, "gray"), "AO": texture(src + name + "_AO.png", dest, "gray")}
    mi = instance(dest + "/MI_" + name, GUNM, t)
    for part, fbx in (("Body", src + name + ".fbx"), ("NM", MAGS + name + "_NM.fbx"), ("Mag", MAGS + name + "_Mag.fbx"), ("Reticle", PREP + "holo_ring.fbx" if gun == "SFHolo" else ""),
                      ("Slide", PREP + ("pistol_Slide.fbx" if gun == "SFPistol" else "pistol_%s_Slide.fbx" % gun) if gun in PISTOLS else ""), ("Frame", PREP + ("pistol_Frame.fbx" if gun == "SFPistol" else "pistol_%s_Frame.fbx" % gun) if gun in PISTOLS else "")):
        if not os.path.exists(fbx):
            continue
        objs = zs.import_files([fbx], dest + "/tmp", zs.static_mesh_fbx_options())
        mesh = eal.load_asset(objs[0]) if objs else None
        if not mesh:
            log("FAILED gun %s %s" % (name, part)); continue
        target = dest + "/SM_%s_%s" % (gun, part)
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(mesh.get_path_name().split(".")[0], target); mesh = eal.load_asset(target)
        mesh.set_material(0, mi); solid(mesh); eal.save_loaded_asset(mesh)
        log("gun %s %s: %s" % (name, part, zs.describe_mesh(mesh)))

# The helicopter (helo_parts.py): body and rotor head wear the scan's own textures, the blades a dull black, the disc a blur.
def dust_material():
    # soft cards that face the camera (UZSSealDust): density and shade from our own noise sheet, faded near the lens and into the ground
    g = G("/Game/ZS/Materials/M_ZS_SealDust", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, used_with_instanced_static_meshes=True)
    def own(i):      # (per-instance values reach the pixels only by way of the vertices)
        v = g.n("VertexInterpolator"); g.link(g.n("PerInstanceCustomData", data_index=i, const_default_value=1.0), v, ""); return v
    cell, amount, lit = g.op("Floor1", own(1)) if False else own(1), own(0), own(2)
    row = g.op("Multiply", g.n("Floor"), None, const_b=0.5); g.link(g.op("Multiply", cell, None, const_b=0.5), g.last("Floor"), "")
    col = g.op("Multiply", g.op("Frac", g.op("Multiply", cell, None, const_b=0.5)), None, const_b=1.0)
    uv = g.op("Add", g.op("Multiply", g.n("TextureCoordinate"), None, const_b=0.5), g.op("AppendVector", col, row))
    t = g.tex("Sheet", "mask", uv); near = g.op("Saturate", g.op("Multiply", g.n("PixelDepth"), None, const_b=0.0016))
    a = g.op("Multiply", g.op("Multiply", g.op("Multiply", (t, "G"), amount), near), g.s("Amount", 1.0))
    df = g.n("DepthFade", fade_distance_default=220.0); g.link(g.op("Saturate", a), df, "Opacity")
    g.out(df, "OPACITY"); g.out(g.op("Multiply", g.op("Multiply", g.v("Colour", 0.60, 0.47, 0.33), (t, "R")), g.op("Multiply", lit, g.s("Light", 1.6))), "EMISSIVE_COLOR"); return g.done()


def glass_material():
    # a coated lens: nearly black, a breath of green-violet at a slant, sharp reflections (the rifle scope's two ends)
    g = G("/Game/ZS/Materials/M_ZS_SealGlass", used_with_instanced_static_meshes=True)
    f = g.n("Fresnel", exponent=2.5, base_reflect_fraction=0.0)
    g.out(g.op("LinearInterpolate", g.v("Deep", 0.006, 0.009, 0.012), g.v("Coat", 0.05, 0.07, 0.11), f), "BASE_COLOR")
    g.out(g.s("Roughness", 0.07), "ROUGHNESS"); g.out(g.s("Specular", 0.9), "SPECULAR"); return g.done()


if "glass" in ONLY or not eal.does_asset_exist("/Game/ZS/Materials/M_ZS_SealGlass"): glass_material(); log("scope glass")


def disc_material():
    g = G("/Game/ZS/Materials/M_ZS_SealRotorDisc", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    uv = g.n("TextureCoordinate"); u = g.op("ComponentMask", uv, r=True, g=False, b=False, a=False); v = g.op("ComponentMask", uv, r=False, g=True, b=False, a=False)
    wave = g.n("Sine", period=1.0); g.link(g.op("Multiply", u, None, const_b=4.0), wave, "")
    k = g.op("LinearInterpolate", None, None, g.op("Multiply", wave, wave), const_a=0.45, const_b=1.0)
    edge = g.op("Saturate", g.op("Multiply", g.op("OneMinus", v), None, const_b=2.6)); edge = g.op("Multiply", edge, edge)
    g.out(g.v("Colour", 0.03, 0.03, 0.028), "EMISSIVE_COLOR")
    g.out(g.op("Multiply", g.op("Multiply", k, edge), g.s("Amount", 0.13)), "OPACITY"); return g.done()


if any(need("helo", "/Game/ZS_Imported/Seal/Helo/SM_" + n_, PREP + n_ + ".fbx") for n_ in ("helo_body", "helo_rotor", "helo_tailrotor", "helo_disc")):
    dest = "/Game/ZS_Imported/Seal/Helo"; g_ = GLB + "helo_01"
    t = {"BaseColor": texture(g_ + ".png", dest, "color", cap=8192), "Normal": texture(g_ + "_normal.png", dest, "normal", cap=8192),
         "Roughness": texture(g_ + "_roughness.png", dest, "gray", cap=4096), "Metallic": texture(g_ + "_metallic.png", dest, "gray", cap=2048)}
    scan = instance(dest + "/MI_helo", PROP, t, {"MetalScale": 0.5}); black = instance(dest + "/MI_helo_blade", PROP, {}, {"RoughnessScale": 1.0, "MetalScale": 0.0}, {"Tint": (0.05, 0.05, 0.045)})
    blur = disc_material()
    for n_ in ("helo_body", "helo_rotor", "helo_tailrotor", "helo_disc"):
        objs = zs.import_files([PREP + n_ + ".fbx"], dest + "/tmp", zs.static_mesh_fbx_options()); mesh = eal.load_asset(objs[0]) if objs else None
        if not mesh:
            log("FAILED helo " + n_); continue
        target = dest + "/SM_" + n_
        if eal.does_asset_exist(target):
            eal.delete_asset(target)
        eal.rename_asset(mesh.get_path_name().split(".")[0], target); mesh = eal.load_asset(target)
        for i, sl in enumerate(mesh.get_editor_property("static_materials")):
            nm = str(sl.get_editor_property("imported_material_slot_name")); mesh.set_material(i, {"S": scan, "B": black, "D": blur}[nm[0]])
        solid(mesh, n_ != "helo_disc"); eal.save_loaded_asset(mesh); log("helo %s: %s" % (n_, zs.describe_mesh(mesh)))

def trim_master():
    # the cabin's lining (helo_cabin.py): colour from the corners (roots, squared here), their alpha = how much daylight gets there
    g = G("/Game/ZS/Materials/M_ZS_SealTrim", used_with_nanite=True); v = g.n("VertexColor"); c = g.op("Multiply", (v, ""), (v, "")); a = g.op("Multiply", (v, "A"), (v, "A"))
    uv = g.op("Multiply", g.n("TextureCoordinate"), None, const_b=7.0); t = g.tex("Detail", "color", uv)
    k = g.op("Add", g.op("Multiply", (t, "G"), g.s("Wear", 1.2)), g.s("WearBase", 0.62))
    g.out(g.op("Multiply", g.op("Multiply", c, k), g.s("Bright", 1.0)), "BASE_COLOR"); g.out(g.s("Rough", 0.9), "ROUGHNESS"); g.out(g.s("Metal", 0.0), "METALLIC"); g.out(g.s("Specular", 0.3), "SPECULAR")
    g.out(a, "AMBIENT_OCCLUSION"); g.out(g.op("Multiply", c, g.s("Glow", 0.0)), "EMISSIVE_COLOR"); return g.done()


if need("cabin", "/Game/ZS_Imported/Seal/Helo/SM_helo_cabin", PREP + "helo_cabin.fbx"):
    dest = "/Game/ZS_Imported/Seal/Helo"; TRIM = mat("M_ZS_SealTrim", trim_master)
    if not TRIM.get_editor_property("used_with_nanite"):
        TRIM.set_editor_property("used_with_nanite", True); mel.recompile_material(TRIM); eal.save_loaded_asset(TRIM)
    d_ = {"Detail": unreal.load_asset("/Game/ZS_Imported/Seal/Tiles/gravel_C")}
    looks = {"Cloth": instance(dest + "/MI_cabin_cloth", TRIM, d_, {"Rough": 0.92, "Wear": 0.35, "WearBase": 0.86}), "Paint": instance(dest + "/MI_cabin_paint", TRIM, d_, {"Rough": 0.52, "Metal": 0.15, "Wear": 0.6, "WearBase": 0.75}),
             "Glow": instance(dest + "/MI_cabin_glow", TRIM, d_, {"Rough": 0.2, "Glow": 2.2, "Wear": 0.0, "WearBase": 1.0})}
    objs = zs.import_files([PREP + "helo_cabin.fbx"], dest + "/tmp", zs.static_mesh_fbx_options()); mesh = eal.load_asset(objs[0]) if objs else None
    if mesh:
        target = dest + "/SM_helo_cabin"
        if eal.does_asset_exist(target): eal.delete_asset(target)
        eal.rename_asset(mesh.get_path_name().split(".")[0], target); mesh = eal.load_asset(target)
        for i, sl in enumerate(mesh.get_editor_property("static_materials")): mesh.set_material(i, looks[str(sl.get_editor_property("imported_material_slot_name"))])
        solid(mesh); eal.save_loaded_asset(mesh); log("cabin: " + zs.describe_mesh(mesh))
    else: log("FAILED cabin")

skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")
for name, s in SPEC.get("chars", {}).items():
    dest = "/Game/ZS_Imported/Meshy/" + name; src = CHAR + name + "/"
    if "coats" in ONLY:      # (only the colour of what they wear)
        instance(dest + "/MI_" + name, ROBE, {}, s.get("scalars"), s.get("vectors")); log("coat " + name); continue
    if "ao" in ONLY:         # (only the shading map: Tools/Seal/rebake_ao.py)
        instance(dest + "/MI_" + name, ROBE, {"AO": texture(src + name + "_AO.png", dest, "gray")}); log("shading " + name); continue
    shapes = "shapes" in ONLY      # (only the body again, with the shapes of its face: its pictures stay)
    if shapes and len(ONLY) > 1 and name not in ONLY: continue
    if not shapes and not need(name, dest + "/" + name, src + name + ".fbx"):
        continue
    t = {} if shapes else {"BaseColor": texture(src + name + "_BaseColor.png", dest, "color", cap=s.get("tex", 8192)), "Normal": texture(src + name + "_Normal.png", dest, "normal"),
         "Roughness": texture(src + name + "_Roughness.png", dest, "gray", cap=2048), "Metallic": texture(src + name + "_Metallic.png", dest, "gray", cap=2048), "AO": texture(src + name + "_AO.png", dest, "gray")}
    mi = instance(dest + "/MI_" + name, ROBE, t, s.get("scalars"), s.get("vectors"))
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_materials = False; ui.import_textures = False
    ui.import_animations = False; ui.create_physics_asset = False; ui.skeleton = skel; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    sk = ui.skeletal_mesh_import_data
    faced = os.path.exists(src + name + "_face.fbx")      # (the same body with the three shapes of its face: faces.py)
    sk.set_editor_property("convert_scene", True); sk.set_editor_property("import_morph_targets", faced); sk.set_editor_property("use_t0_as_ref_pose", False)
    if faced:
        import shutil
        os.makedirs(PREP + "faced", exist_ok=True); body_standard.ready(src + name + "_face.fbx", PREP + "faced/" + name + ".fbx")      # (the asset takes the file's name)
    if not faced: body_standard.ready(src + name + ".fbx")
    objs = zs.import_files([PREP + "faced/" + name + ".fbx" if faced else src + name + ".fbx"], dest, ui)
    mesh = next((a for a in (eal.load_asset(o) for o in objs) if isinstance(a, unreal.SkeletalMesh)), None)
    if not mesh:
        log("FAILED char %s %s" % (name, objs)); continue
    wrong = body_standard.refuse(mesh)
    if wrong: log("REFUSED char %s: %s" % (name, wrong)); continue
    mesh.set_editor_property("physics_asset", unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/SK_Mannequin_PhysicsAsset"))
    try:
        unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, 4, False, False)
    except Exception as e:
        log("lod skipped " + str(e))
    new = []
    for m in mesh.get_editor_property("materials"):
        sm = unreal.SkeletalMaterial(); sm.set_editor_property("material_interface", mi)
        sm.set_editor_property("material_slot_name", m.get_editor_property("material_slot_name")); new.append(sm)
    mesh.set_editor_property("materials", new); eal.save_loaded_asset(mesh)
    log("char %s: bounds %s; shapes %s" % (name, str(mesh.get_bounds().box_extent), [str(x) for x in mesh.get_all_morph_target_names()] if hasattr(mesh, "get_all_morph_target_names") else "?"))

# The village's animals (animals.py): each on its own bones, with its moves.
for kind in ("goat", "donkey", "dog", "hen"):
    src = PREP + "animals/"; name = "SK_ZS_Seal_Animal_" + kind; dest = "/Game/ZS_Imported/Seal/Animals"
    if not ("animals" in ONLY or kind in ONLY or need(name, dest + "/" + name, src + name + ".fbx")): continue
    t = {"BaseColor": texture(src + kind + ".png", dest, "color"), "Normal": texture(src + kind + "_normal.png", dest, "normal"), "Roughness": texture(src + kind + "_roughness.png", dest, "gray"), "Metallic": texture(src + kind + "_metallic.png", dest, "gray")}
    mi = instance(dest + "/MI_" + name, PROP, t, {}, {"Tint": {"goat": (1.15, 1.08, 1.0), "hen": (2.1, 1.75, 1.45)}.get(kind, (0.82, 0.82, 0.82))})
    # (Both sides of the coat: a tuft's back is open, and the ground showed through it in pale streaks.)
    o = mi.get_editor_property("base_property_overrides"); o.set_editor_property("override_two_sided", True); o.set_editor_property("two_sided", True); mi.set_editor_property("base_property_overrides", o)
    unreal.MaterialEditingLibrary.update_material_instance(mi); eal.save_loaded_asset(mi)
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_materials = False; ui.import_textures = False
    ui.import_animations = False; ui.create_physics_asset = False; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    old = unreal.load_asset(dest + "/" + name + "_Skeleton") if eal.does_asset_exist(dest + "/" + name + "_Skeleton") else None
    if old: ui.skeleton = old
    sk = ui.skeletal_mesh_import_data; sk.set_editor_property("convert_scene", True); sk.set_editor_property("use_t0_as_ref_pose", False)
    objs = zs.import_files([src + name + ".fbx"], dest, ui); mesh = next((a for a in (eal.load_asset(o) for o in objs) if isinstance(a, unreal.SkeletalMesh)), None)
    if not mesh: log("FAILED animal %s %s" % (kind, objs)); continue
    try: unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, 4, False, False)
    except Exception as e: log("lod skipped " + str(e))
    new = []
    for m in mesh.get_editor_property("materials"):
        sm = unreal.SkeletalMaterial(); sm.set_editor_property("material_interface", mi); sm.set_editor_property("material_slot_name", m.get_editor_property("material_slot_name")); new.append(sm)
    mesh.set_editor_property("materials", new); eal.save_loaded_asset(mesh); bones = mesh.get_editor_property("skeleton"); eal.save_loaded_asset(bones); jobs = []
    log("animal %s: bounds %s" % (kind, mesh.get_bounds().box_extent))
    for f in sorted(os.listdir(src)):
        if not (f.startswith("A_ZS_Seal_%s_" % kind) and f.endswith(".fbx")): continue
        ui = unreal.FbxImportUI(); ui.import_mesh = False; ui.import_as_skeletal = True; ui.import_animations = True; ui.import_materials = False; ui.import_textures = False
        ui.skeleton = bones; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION; ad = ui.anim_sequence_import_data
        ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        for k in ("import_bone_tracks", "convert_scene", "convert_scene_unit"): ad.set_editor_property(k, True)
        ad.set_editor_property("remove_redundant_keys", False)
        k = unreal.AssetImportTask(); k.filename = src + f; k.destination_path = dest; k.destination_name = f[:-4]; k.automated = True; k.replace_existing = True; k.save = True; k.options = ui; jobs.append(k)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(jobs)
    for k in jobs:
        a = unreal.load_asset(dest + "/" + k.destination_name); log("move %s %s" % (k.destination_name, "%.2f s" % a.get_play_length() if a else "MISSING"))

tasks = []
for n in SPEC.get("anims", []):
    if not need(n, "/Game/ZS_Imported/Animations/Seal/" + n, ANIM + n + ".fbx"):
        continue
    ui = unreal.FbxImportUI(); ui.import_mesh = False; ui.import_as_skeletal = True; ui.import_animations = True; ui.import_materials = False; ui.import_textures = False
    ui.skeleton = skel; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
    ad = ui.anim_sequence_import_data
    ad.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    for k in ("import_bone_tracks", "convert_scene", "convert_scene_unit"):
        ad.set_editor_property(k, True)
    ad.set_editor_property("remove_redundant_keys", False)
    t = unreal.AssetImportTask(); t.filename = ANIM + n + ".fbx"; t.destination_path = "/Game/ZS_Imported/Animations/Seal"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True; t.options = ui; tasks.append(t)
if tasks:
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for t in tasks:
        a = unreal.load_asset("/Game/ZS_Imported/Animations/Seal/" + t.destination_name)
        log("anim %s %s" % (t.destination_name, "%.2f s" % a.get_play_length() if a else "MISSING"))
if "dust" in ONLY or not eal.does_asset_exist("/Game/ZS/Materials/MI_ZS_SealDust"):
    instance("/Game/ZS/Materials/MI_ZS_SealDust", mat("M_ZS_SealDust", dust_material), {"Sheet": texture(PREP + "dust.png", "/Game/ZS/Materials", "gray")}); log("dust")

if "sharp" in ONLY:
    # (The walls, floors and grounds are on instanced pieces: the engine misjudges how close they are and streamed the
    # field walls in as blurred blocks. A few dozen textures: always whole.)
    n = 0
    for p in eal.list_assets("/Game/ZS_Imported/Seal/Tiles", recursive=True):
        t = unreal.load_asset(p)
        if isinstance(t, unreal.Texture2D) and not t.get_editor_property("never_stream"):
            t.set_editor_property("never_stream", True); eal.save_loaded_asset(t); n += 1
    log("sharp: %d textures always whole" % n)
if "tints" in ONLY:
    # (Props whose picture came out louder than the valley: straw and awning cloth, toned down.)
    for n_, sat_, v_ in (("SM_hay", 0.5, (0.82, 0.80, 0.78)), ("SM_awning", 0.62, (0.85, 0.86, 0.88))):
        m_ = unreal.load_asset("/Game/ZS_Imported/Seal/Props/" + n_); mi_ = m_.get_material(0) if m_ else None
        if isinstance(mi_, unreal.MaterialInstanceConstant):
            mel.set_material_instance_scalar_parameter_value(mi_, "Saturation", sat_); mel.set_material_instance_vector_parameter_value(mi_, "Tint", unreal.LinearColor(v_[0], v_[1], v_[2], 1))
            eal.save_loaded_asset(mi_); log("tint %s: %s" % (n_, mi_.get_name()))
        else:
            log("FAILED tint " + n_)
if "lighten" in ONLY:
    for p_ in eal.list_assets("/Game/ZS_Imported/Seal", True, False):
        a = p_.split(".")[0]; n_ = a.rsplit("/", 1)[-1]
        if not n_.startswith("SM_") or light(n_) == 1.0:
            continue
        mesh = unreal.load_asset(a); keep = light(n_)
        if not mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
            continue
        was = mesh.get_num_triangles(0)
        if was < 5000 and n_ != "SM_bricks" and was > 0:
            continue
        solid(mesh); eal.save_loaded_asset(mesh); log("lighten %s: %d -> %d" % (n_, was, mesh.get_num_triangles(0)))

log("done")
LOG.close()
