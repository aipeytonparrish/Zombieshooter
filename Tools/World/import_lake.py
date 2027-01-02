"""The lake's ground, water, trees and walk-in houses into the game (Tools/World/import_lake.sh [ground|trees|houses|looks|materials]; close the game first).

Meshes come from Saved/Blender/Seal (lake_mesh.py, rooms.py) and go under /Game/ZS_Imported/Seal (git-ignored). The masters are ours:
/Game/ZS/Materials/M_ZS_LakeGround (needles, grass, mud, asphalt, wet by the water), M_ZS_LakeWater, M_ZS_LampGlow.
"""
import os
import sys
_here = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(_here, "..", "Seal", "import_seal.py"), encoding="utf-8").read().split("\nPROP = mat(")[0]      # (its helpers, none of its work)
__file__ = os.path.join(_here, "..", "Seal", "import_seal.py")
exec(compile(_src, __file__, "exec"))
import unreal  # noqa: E402,F811
D = "/Game/ZS_Imported/Seal/Lake"; TL = "/Game/ZS_Imported/Seal/Tiles/"; AR = "/Game/ZS_Imported/Seal/Arch"; WANT = ONLY or ["ground", "trees", "houses", "looks"]
LIGHT = ()      # (our trunks are 200 triangles: a shot is tested against all of them)

GROUND_L = NOISE + """
#undef TG
#define TG(T, k, sh) Texture2DSampleGrad(T, SMP, q * (k) + sh, (k) * DU, (k) * DV)
float2 q = WP.xy * 0.01; float big = n.F(q * 0.043 + 3), mid = n.F(q * 0.31 + 9), fine = n.F(q * 1.9 + 21); float mix2 = smoothstep(0.42, 0.58, n.F(q * 0.17 + 33));
#define TWO(T, k) lerp(TG(T, k, 0), TG(T, (k) * 0.71, 0.37), mix2)
float3 w = VC.rgb; w += (fine - 0.5) * 0.5 * step(0.02, w) * step(w, 0.98); float far = saturate(length(WP - CP) / 9000 - 0.3);
float3 a = TWO(A, 0.45).rgb, o = TWO(AO, 0.45).rgb, nn = UnpackNormalMap(TWO(AN, 0.45)).xyz; a *= lerp(0.8, 1.15, big);
float g = smoothstep(0.35, 0.65, w.g + (o.b - 0.5) * 0.3); if (g > 0.004) { float3 c = TWO(G, 0.5).rgb * lerp(float3(0.86, 0.92, 0.80), float3(1.12, 1.02, 0.80), big); a = lerp(a, c, g); o = lerp(o, TWO(GO, 0.5).rgb, g); nn = lerp(nn, UnpackNormalMap(TWO(GN, 0.5)).xyz, g); }
float m = smoothstep(0.38, 0.62, w.r + (0.5 - o.b) * 0.25); if (m > 0.004) { a = lerp(a, TWO(M, 0.4).rgb * lerp(0.75, 1.1, mid), m); o = lerp(o, TWO(MO, 0.4).rgb, m); nn = lerp(nn, UnpackNormalMap(TWO(MN, 0.4)).xyz, m); }
float s = smoothstep(0.46, 0.54, w.b + (n.F(q * 3.3 + 5) - 0.5) * 0.35 * step(0.02, VC.b)); if (s > 0.004) { float mud = smoothstep(0.52, 0.72, n.F(q * 0.23 + 51)) * 0.7; float3 c = lerp(TWO(S, 0.33).rgb, TWO(M, 0.4).rgb, mud); a = lerp(a, c * lerp(0.8, 1.1, mid), s); o = lerp(o, TWO(SO, 0.33).rgb, s); nn = lerp(nn, UnpackNormalMap(TWO(SN, 0.33)).xyz * float3(0.8, 0.8, 1), s); }
float flat = saturate((VN.z - 0.985) * 90); float pud = smoothstep(0.60, 0.66, n.F(q * 0.36 + 71) + (0.5 - o.b) * 0.12) * max(m, s * 0.9) * flat * Puddles; float shore = Shore * (1 - smoothstep(18, 75, WP.z + (mid - 0.5) * 40)); float damp = saturate(max(shore, max(pud, smoothstep(0.50, 0.62, n.F(q * 0.36 + 71)) * max(m, s) * 0.7)) + Damp);
a *= lerp(1, 0.48, damp); Rough = lerp(saturate(o.g), 0.42, damp * 0.8); Rough = lerp(Rough, 0.06, pud); nn = lerp(nn, float3(0, 0, 1), max(pud, far * 0.6)); Occ = lerp(o.r, 1, pud);
float3 N = normalize(VN); float3 T = normalize(float3(1, 0, 0) - N * N.x), B = cross(N, T); Nrm = normalize(T * nn.x + B * nn.y + N * nn.z); return saturate(a * Tint) * lerp(0.65, 1, Occ);"""

WATER_L = NOISE + """// (long low swell, short ripples the wind moves over it, smoother and duller with distance so the far lake does not sparkle)
float2 q = WP.xy * 0.01; float d = length(WP - CP) * 0.01; float t = Tm; float2 g = 0;
for (int i = 0; i < 9; ++i) { float an = 0.9 + i * 1.87; float2 dir = float2(cos(an), sin(an)) * float2(1, 0.8); float k = 0.55 * pow(1.55, i); float am = 0.020 * pow(0.80, i) * (1 - smoothstep(70 / (i + 1), 260 / (i + 1), d)); g += dir * am * cos(dot(dir, q) * k + t * sqrt(9.8 * k) * 0.55 + i * 2.1 + n.N(q * 0.11 + i) * 5); }
float wind = smoothstep(0.35, 0.7, n.F(q * 0.021 + t * 0.012)); g *= lerp(0.35, 1.35, wind); float e = 0.07; float2 r = q * 2.3 + t * float2(0.31, 0.17); float h = n.F(r), hx = n.F(r + float2(e, 0)), hy = n.F(r + float2(0, e)); g += float2(hx - h, hy - h) / e * 0.075 * (1 - smoothstep(12, 60, d)) * lerp(0.4, 1.2, wind);
Nrm = normalize(float3(-g * Chop, 1)); Rough = lerp(0.045, 0.20, smoothstep(20, 400, d)) + 0.05 * wind; return Deep;"""


def outs(*a):
    L = []
    for nm, ty in a:
        o = unreal.CustomOutput(); o.set_editor_property("output_name", nm); o.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, "CMOT_" + ty)); L.append(o)
    return L


def lake_ground():
    g = G("/Game/ZS/Materials/M_ZS_LakeGround", used_with_nanite=True, tangent_space_normal=False); c = g.n("Custom", code=GROUND_L, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="lake ground")
    wp = g.op("TruncateLWC", g.n("WorldPosition")); m = g.op("Multiply", wp, None, const_b=0.01); xy = lambda e: g.op("ComponentMask", e, r=True, g=True, b=False, a=False)
    custom(g, c, outs(("Nrm", "FLOAT3"), ("Rough", "FLOAT1"), ("Occ", "FLOAT1")), [(a + b, k) for a in "AGMS" for b, k in (("", "color"), ("N", "normal"), ("O", "mask"))],
           [("WP", wp), ("DU", xy(g.op("DDX", m))), ("DV", xy(g.op("DDY", m))), ("VN", g.n("VertexNormalWS")), ("VC", vc4(g)), ("CP", g.op("TruncateLWC", g.n("CameraPositionWS"))), ("Tint", g.v("Tint", 1, 1, 1)), ("Puddles", g.s("Puddles", 1)), ("Shore", g.s("Shore", 1)), ("Damp", g.s("Damp", 0.15))])
    g.out(c, "BASE_COLOR"); g.out((c, "Nrm"), "NORMAL"); g.out((c, "Rough"), "ROUGHNESS"); g.out((c, "Occ"), "AMBIENT_OCCLUSION"); g.out(g.s("Specular", 0.3), "SPECULAR"); return g.done()


def lake_water():
    g = G("/Game/ZS/Materials/M_ZS_LakeWater", tangent_space_normal=False); c = g.n("Custom", code=WATER_L.replace("#define SMP GetMaterialSharedSampler(ASampler, View.MaterialTextureBilinearWrapedSampler)", ""), output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="lake water")
    custom(g, c, outs(("Nrm", "FLOAT3"), ("Rough", "FLOAT1")), [], [("WP", g.op("TruncateLWC", g.n("WorldPosition"))), ("CP", g.op("TruncateLWC", g.n("CameraPositionWS"))), ("Tm", g.n("Time")), ("Chop", g.s("Chop", 1)), ("Deep", g.v("Deep", 0.0012, 0.0022, 0.0026))])
    g.out(c, "BASE_COLOR"); g.out((c, "Nrm"), "NORMAL"); g.out((c, "Rough"), "ROUGHNESS"); g.out(g.s("Specular", 0.5), "SPECULAR"); return g.done()


SMOKE_L = NOISE + """// (h: up the sheet, s: across it; a column that leans and widens, rolling upward; fire at its foot)
float h = 1 - UVs.x, s = (UVs.y - 0.5) * 2; float lean = 0.55 * pow(h, 1.6) + 0.05 * sin(h * 7 + Seed); float w = 0.035 + 0.40 * pow(h, 0.85); float d = (s - lean * 0.8 + 0.12) / w;
float2 q = float2(d * (1.2 + h * 2.2), h * 9 - Tm * 0.035) + Seed * 7; float r = n.F(q) * 0.62 + n.F(q * 2.3 + float2(0, -Tm * 0.03)) * 0.38; float edge = abs(d) + (r - 0.5) * 1.5; float a = (1 - smoothstep(0.55, 1.05, edge)) * (1 - smoothstep(0.62, 1.0, h + (r - 0.5) * 0.35)) * smoothstep(0.0, 0.012, h);
Opa = saturate(a) * lerp(0.97, 0.55, h); float fire = (1 - smoothstep(0.0, 0.05, h + (r - 0.5) * 0.05)) * (1 - smoothstep(0.3, 1.0, abs(d))); float lit = smoothstep(0.35, 0.75, r) * saturate(0.55 - d * 0.5);
return lerp(float3(0.010, 0.009, 0.009), float3(0.105, 0.088, 0.072), lit) * Bright + fire * float3(9.0, 2.6, 0.45) * Fire;"""


def oil_smoke():
    g = G("/Game/ZS/Materials/M_ZS_OilSmoke", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True); c = g.n("Custom", code=SMOKE_L.replace("#define SMP GetMaterialSharedSampler(ASampler, View.MaterialTextureBilinearWrapedSampler)", ""), output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="oil smoke")
    custom(g, c, outs(("Opa", "FLOAT1"),), [], [("UVs", g.n("TextureCoordinate")), ("Tm", g.n("Time")), ("Seed", g.s("Seed", 0)), ("Bright", g.s("Bright", 1)), ("Fire", g.s("Fire", 1))]); g.out(c, "EMISSIVE_COLOR"); g.out((c, "Opa"), "OPACITY"); return g.done()


def wire():
    g = G("/Game/ZS/Materials/M_ZS_Wire", used_with_instanced_static_meshes=True); col = g.v("Colour", .5, .5, .5); g.out(col, "BASE_COLOR"); g.out(g.s("Rough", .38), "ROUGHNESS"); g.out(g.op("Multiply", col, g.s("Glow", 0)), "EMISSIVE_COLOR"); return g.done()


def lamp_glow():
    g = G("/Game/ZS/Materials/M_ZS_LampGlow", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, used_with_instanced_static_meshes=True); g.out(g.op("Multiply", g.v("Colour", 1, .62, .30), g.s("Glow", 30)), "EMISSIVE_COLOR"); return g.done()


PROP = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealProp"); TILE = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealTile"); LEAFM = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealLeaf")
GM, WM, LM = mat("M_ZS_LakeGround", lake_ground), mat("M_ZS_LakeWater", lake_water), mat("M_ZS_LampGlow", lamp_glow); mat("M_ZS_OilSmoke", oil_smoke); mat("M_ZS_Wire", wire)
tt = lambda n_, k: unreal.load_asset(TL + n_ + k)


def bring(path, target, mats, nanite=True):
    objs = zs.import_files([path], target.rsplit("/", 1)[0] + "/tmp", zs.static_mesh_fbx_options())
    if not objs: log("FAILED lake " + path); return
    if eal.does_asset_exist(target): eal.delete_asset(target)
    eal.rename_asset(objs[0].split(".")[0], target); mesh = eal.load_asset(target); gone = []
    for i, sl in enumerate(mesh.get_editor_property("static_materials")):
        nm = str(sl.get_editor_property("imported_material_slot_name")).split(".")[0]; p = mats.get(nm, mats.get("*")); mi = unreal.load_asset(p) if p and eal.does_asset_exist(p) else None
        if mi: mesh.set_material(i, mi)
        else: gone.append(nm)
    solid(mesh, nanite); eal.save_loaded_asset(mesh); log("lake %s: %s%s" % (target.rsplit("/", 1)[1], zs.describe_mesh(mesh), " MISSING " + str(gone) if gone else ""))


if "looks" in WANT or "ground" in WANT:
    t = {}
    for k, n_ in (("A", "lk_needles"), ("G", "lk_grass"), ("M", "lk_mud"), ("S", "lk_asphalt")): t["T_" + k] = tt(n_, "_C"); t["T_" + k + "N"] = tt(n_, "_N"); t["T_" + k + "O"] = tt(n_, "_ORH")
    instance(D + "/MI_LakeGround", GM, t)
    # our own surfaces at the sizes the houses want: the two-band paint once a storey, boards and sheets at life size
    for n_, src, tile_, tint, foot in (("WallPaint", "lk_paintwall", .3125, (1, 1, 1), .0), ("Brick", "lk_brick", .42, (1, 1, 1), .5), ("Panel", "lk_panel", .333, (1, 1, 1), .5), ("Boards", "lk_floorboards", .5, (1, 1, 1), 0), ("Roof", "lk_sheetroof", .4, (1, 1, 1), 0), ("Logs", "lk_logwall", .42, (1, 1, 1), .4)):
        instance(D + "/MI_lk_" + n_, TILE, {"BaseColor": tt(src, "_C"), "Normal": tt(src, "_N"), "ORH": tt(src, "_ORH"), "ORHMacro": tt(src, "_ORH")}, {"Tiling": tile_, "Foot": foot, "MacroDark": .8, "MacroLight": 1.12}, {"Tint": tint, "FootColour": (.10, .085, .06)})
    white_ = tt("plasterwhite", "_C"), tt("plasterwhite", "_N"), tt("plasterwhite", "_ORH")
    for n_, tint in (("Ceil", (.72, .71, .66)), ("Trim", (.34, .35, .33)), ("Frame", (.30, .33, .30)), ("DoorPaint", (.20, .25, .21))): instance(D + "/MI_lk_" + n_, TILE, {"BaseColor": white_[0], "Normal": white_[1], "ORH": white_[2], "ORHMacro": white_[2]}, {"Tiling": .5, "Foot": 0, "Bump": .5, "RoughnessScale": .7}, {"Tint": tint})
    for n_, src in (("sprucebark", "lk_sprucebark"), ("birchbark", "lk_birchbark")): instance(D + "/MI_" + n_, TILE, {"BaseColor": tt(src, "_C"), "Normal": tt(src, "_N"), "ORH": tt(src, "_ORH"), "ORHMacro": tt(src, "_ORH")}, {"Tiling": 1.0, "Foot": 0, "Bump": 1.3}, {"Tint": (.8, .8, .8)})
    f = PREP + "leaf_lake_C.png"
    t = texture(f, D, "color", cap=4096); t.set_editor_property("do_scale_mips_for_alpha_coverage", True); t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4)); eal.save_loaded_asset(t)
    instance(D + "/MI_leaf_lake", LEAFM, {"Leaf": t}, {"Tone": .25, "Bright": .9, "Air": 1.6}, {"ToneA": (.80, .96, .74), "ToneB": (1.05, 1.02, .74), "Through": (.34, .40, .16)})
    rp = "/Game/ZS_Imported/Seal/Props/MI_rock_01"
    if eal.does_asset_exist(rp): mi = instance(D + "/MI_lake_rock", unreal.load_asset(rp), {}, {"Saturation": .25, "Dust": .55}, {"Tint": (.62, .66, .68), "DustColour": (.055, .07, .03)})
    log("lake looks")
if "ground" in WANT:
    for f in sorted(os.listdir(PREP + "lake")): bring(PREP + "lake/" + f, D + "/SM_" + f[:-4], {"*": D + "/MI_LakeGround"})
if "trees" in WANT:
    TREE = {"leaf_lake": D + "/MI_leaf_lake", "lk_sprucebark": D + "/MI_sprucebark", "lk_birchbark": D + "/MI_birchbark"}
    for n_ in [a + b for a in ("tr_spruce_a", "tr_spruce_b", "tr_spruce_c", "tr_spruce_d", "tr_birch_a", "tr_birch_b") for b in ("", "_l")] + ["pl_fern_a", "pl_fern_b", "pl_sedge"]: bring(PREP + n_ + ".fbx", AR + "/SM_" + n_, TREE)
if "houses" in WANT:
    IN = {"In": "WallPaint", "Dado": "WallPaint", "Floor": "Boards", "Ceil": "Ceil", "Roof": "Roof", "Frame": "Frame", "Door": "DoorPaint", "Trim": "Trim"}
    for n_, out in (("lk_hq", "Brick"), ("lk_barrack", "Panel"), ("lk_radio", "Logs")):
        m = {k: D + "/MI_lk_" + v for k, v in dict(IN, Out=out).items()}; m["Glass"] = "/Game/ZS/Materials/M_ZS_CityGlass"; bring(PREP + n_ + ".fbx", AR + "/SM_" + n_, m)
if "hosp" in WANT:
    # The hospital (Tools/World/hosp.py): its ground is the lake's material with sand, oil and street on it; its rooms are paint, tile and terrazzo.
    HD = "/Game/ZS_Imported/Seal/Hosp"; t = {}
    for k, n_ in (("A", "hp_sand"), ("G", "hp_sand"), ("M", "hp_oilsand"), ("S", "hp_street")): t["T_" + k] = tt(n_, "_C"); t["T_" + k + "N"] = tt(n_, "_N"); t["T_" + k + "O"] = tt(n_, "_ORH")
    instance(HD + "/MI_HospGround", GM, t, {"Puddles": 0, "Damp": 0, "Shore": 0, "Specular": .22}, {"Tint": (1, 1, 1)})
    for n_, src, tile_, tint, foot in (("Facade", "hp_facade", .27, (1, 1, 1), .5), ("WallPaint", "hp_wallpaint", .294, (1, 1, 1), .0), ("Floor", "hp_floortile", .5, (1, 1, 1), 0), ("Ceil", "hp_ceiltile", .4, (1, 1, 1), 0), ("Roof", "hp_sand", .3, (.9, .86, .8), 0)):
        instance(HD + "/MI_hp_" + n_, TILE, {"BaseColor": tt(src, "_C"), "Normal": tt(src, "_N"), "ORH": tt(src, "_ORH"), "ORHMacro": tt(src, "_ORH")}, {"Tiling": tile_, "Foot": foot, "Bump": .55 if n_ == "Facade" else 1.0, "MacroDark": .82, "MacroLight": 1.1}, {"Tint": tint, "FootColour": (.20, .15, .10)})
    w_ = tt("plasterwhite", "_C"), tt("plasterwhite", "_N"), tt("plasterwhite", "_ORH")
    for n_, tint in (("Trim", (.66, .63, .56)), ("Frame", (.44, .47, .46)), ("DoorPaint", (.50, .60, .58))): instance(HD + "/MI_hp_" + n_, TILE, {"BaseColor": w_[0], "Normal": w_[1], "ORH": w_[2], "ORHMacro": w_[2]}, {"Tiling": .5, "Foot": 0, "Bump": .5, "RoughnessScale": .7}, {"Tint": tint})
    lf = unreal.load_asset(D + "/T_leaf_lake_C") or unreal.load_asset(D + "/MI_leaf_lake").get_editor_property("texture_parameter_values")[0].get_editor_property("parameter_value")
    instance(HD + "/MI_dryscrub", LEAFM, {"Leaf": lf}, {"Tone": .25, "Bright": 1.0, "Air": 1.0}, {"ToneA": (1.25, 1.02, .62), "ToneB": (1.05, .86, .58), "Through": (.30, .24, .12)})
    for f in sorted(os.listdir(PREP + "hosp")): bring(PREP + "hosp/" + f, HD + "/SM_" + f[:-4], {"*": HD + "/MI_HospGround"})
    m = {k: HD + "/MI_hp_" + v for k, v in dict(Out="Facade", In="WallPaint", Dado="WallPaint", Floor="Floor", Ceil="Ceil", Roof="Roof", Frame="Frame", Door="DoorPaint", Trim="Trim").items()}; m["Glass"] = "/Game/ZS/Materials/M_ZS_CityGlass"; bring(PREP + "hp_main.fbx", AR + "/SM_hp_main", m)
log("lake done")
