"""The two cities' houses, street things, cars, stalls and crowd into the game (Tools/City/import_city.sh [name ...|materials|crowd]; close the game first).

Meshes come from Saved/Blender/City (blocks.py, props.py), go under /Game/ZS_Imported/City (git-ignored); the two masters are ours:
/Game/ZS/Materials/M_ZS_City (plaster, concrete, metal, cloth: one tiling set, a palette, dirt) and M_ZS_CityGlass (panes, some lit at dusk).
"""
import os
import sys
_here = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(_here, "..", "Seal", "import_seal.py"), encoding="utf-8").read().split("\nPROP = mat(")[0]      # (its helpers, none of its work)
__file__ = os.path.join(_here, "..", "Seal", "import_seal.py")
exec(compile(_src, __file__, "exec"))
import unreal  # noqa: E402,F811
CITY = ROOT + "/Saved/Blender/City/"; D = "/Game/ZS_Imported/City"; TL = "/Game/ZS_Imported/Seal/Tiles/"
LOG = open(CITY + "import_log.txt", "a")

WALL = NOISE + """float2 uv = lerp(UV, WP.xy * 0.01, Flat); float2 du = lerp(DU, DDXP.xy, Flat), dv = lerp(DV, DDYP.xy, Flat);
#undef TG
#define TG(T, k) Texture2DSampleGrad(T, SMP, uv * (k), (k) * du, (k) * dv)
float3 a = TG(A, Scale).rgb; float3 o = TG(AO, Scale).rgb; float3 nn = UnpackNormalMap(TG(AN, Scale)).xyz;
// (The same spots on every floor: two goes at the tile, one on its side, each where the other is not, and stretches of wall with hardly any.)
float2 qs = Flat > 0.5 ? WP.xy * 0.01 : float2(UV.x + Rnd * 40, UV.y); float2 uw = float2(uv.y, -uv.x) * 0.77 + Rnd * 9; float3 aw = Texture2DSampleGrad(A, SMP, uw * Scale, Scale * 0.77 * float2(du.y, -du.x), Scale * 0.77 * float2(dv.y, -dv.x)).rgb;
a = lerp(a, aw, smoothstep(0.42, 0.58, n.F(qs * 0.37 + 17))); float spot = lerp(0.2, 1, smoothstep(0.40, 0.66, n.F(qs * 0.16 + 23)));
float g = lerp(1, dot(a, float3(0.3, 0.59, 0.11)) / max(Mean, 0.02), spot); g = g < 1 ? max(0.5, 0.3 + 0.7 * g) : min(g, 1.4);
// (Flat up close: the same tile again, six times finer and turned, for the grain and the trowel marks; it is a plain grey by itself from some metres off.)
float2 uf = float2(uv.x * 0.8 - uv.y * 0.6, uv.x * 0.6 + uv.y * 0.8); float2 fx = float2(du.x * 0.8 - du.y * 0.6, du.x * 0.6 + du.y * 0.8), fy = float2(dv.x * 0.8 - dv.y * 0.6, dv.x * 0.6 + dv.y * 0.8); float kf = Scale * 6.3;
float3 fa = Texture2DSampleGrad(A, SMP, uf * kf, kf * fx, kf * fy).rgb; float3 fn = UnpackNormalMap(Texture2DSampleGrad(AN, SMP, uf * kf, kf * fx, kf * fy)).xyz;
g *= lerp(1, clamp(dot(fa, float3(0.3, 0.59, 0.11)) / max(Mean, 0.02), 0.6, 1.4), 0.55 * Fine); nn = float3(nn.xy + float2(fn.x * 0.8 + fn.y * 0.6, fn.y * 0.8 - fn.x * 0.6) * 0.7 * Fine, nn.z); o.r = lerp(0.55, 1, o.r); float pick = frac(Rnd * 7.13 * ByHouse + VC.b * 5.37 * ByPart) * 3.999;
float3 pal = pick < 1 ? C0.rgb : pick < 2 ? C1.rgb : pick < 3 ? C2.rgb : C3.rgb;
float2 q = Flat > 0.5 ? WP.xy * 0.01 : float2(UV.x + Rnd * 40, UV.y); float big = n.F(q * 0.21 + 5), mid = n.F(q * 1.3 + 2);
float3 col = pal * lerp(1, g, Grain) * lerp(0.84, 1.12, big) * lerp(0.94, 1.05, mid); Rough = saturate(lerp(Ro - 0.2, Ro + 0.1, o.g) + (mid - 0.5) * 0.16); Met = Metal;
if (Chip > 0) { // the coat has come off: most at the foot and under the streaks, a hard lip lit from above, the rougher grey under it
 float low = n.F(q * 0.33 + 41) * 0.55 + VC.r * 0.16; float2 qc = q + (float2(n.F(q * 5.1 + 70), n.F(q * 5.1 + 90)) - 0.5) * 0.22; float ragged = n.F(q * 11 + 13) * 0.10 + n.F(q * 31 + 29) * 0.05; float c0 = low + n.F(qc * 1.7 + 3) * 0.33 + ragged, c1 = low + n.F(qc * 1.7 + 3 + float2(0, 0.03)) * 0.33 + ragged; float e = lerp(0.74, 0.645, saturate(Chip)); float m0 = smoothstep(e, e + 0.012, c0), m1 = smoothstep(e, e + 0.012, c1);
 float3 bare = lerp(float3(0.235, 0.215, 0.19), float3(0.30, 0.20, 0.14), step(0.55, frac(Rnd * 5.7))) * lerp(0.7, 1.15, g); col = lerp(col, bare * lerp(0.8, 1.1, mid), m0 * 0.85); col *= 1 + 0.30 * (m1 - m0); nn.y += (m0 - m1) * 0.5; Rough = lerp(Rough, 0.96, m0); nn.xy *= 1 + 0.6 * m0;
 float hair = 1 - smoothstep(0.0, 0.010, abs(n.F(q * 0.75 + n.F(q * 2.1) * 0.35 + 60) - 0.5)); col *= 1 - 0.45 * hair * step(0.52, n.F(q * 0.19 + 77)) * (1 - m0); }
float streak = smoothstep(0.50, 0.85, n.F(float2(q.x * 2.3, q.y * 0.11))) * 0.6 + smoothstep(0.55, 0.9, n.F(float2(q.x * 7, q.y * 0.2))) * 0.3;
float grime = saturate((VC.g * 1.3 + streak * (1 - Flat)) * Dirt); col *= 1 - 0.55 * grime;
float rust = saturate((n.F(q * 3.1 + 9) - 0.62) * 6) * Rust; col = lerp(col, float3(0.20, 0.085, 0.035) * (0.6 + 0.8 * mid), rust); Met *= 1 - rust; Rough = lerp(Rough, 0.9, rust);
float foot = saturate(VC.r * 1.15 + (mid - 0.5) * 0.7 * (VC.r > 0.01)) * (1 - Flat); col = lerp(col, float3(0.20, 0.165, 0.125) * (0.7 + 0.6 * mid), foot * 0.6);
if (Ribs > 0) { float r = frac(UV.y * Ribs); float e = smoothstep(0, 0.35, r) * (1 - smoothstep(0.65, 1, r)); col *= lerp(0.55, 1.06, e); nn.y += (r - 0.5) * 0.9; }
if (Road > 0.5) { float crack = 1 - smoothstep(0.0, 0.03, abs(n.F(q * 0.9 + n.F(q * 3) * 0.5) - 0.5)); col *= 1 - 0.35 * crack * step(0.5, n.F(q * 0.07 + 3)); float dust = smoothstep(0.42, 0.8, n.F(q * 0.12 + 7) * 0.7 + mid * 0.35);
 col = lerp(col, float3(0.21, 0.185, 0.155) * lerp(0.8, 1.1, g), dust * Dust); float patch = step(0.72, n.N(floor(q / float2(3.1, 2.3)) * 1.7)) * 0.35; col *= 1 - patch * (1 - dust); float oil = smoothstep(0.68, 0.8, n.F(q * 0.55 + 31)); col *= 1 - 0.4 * oil; Rough = lerp(Rough, 0.62, oil * 0.7); }
if (Slab > 0) { float2 c = abs(frac(q / Slab) - 0.5) * Slab; float j = smoothstep(Slab * 0.5 - 0.008, Slab * 0.5 - 0.002, max(c.x, c.y)); float id = n.H(floor(q / Slab)); col *= lerp(0.86, 1.1, id) * (1 - 0.5 * j); Rough = saturate(Rough + 0.1 * j); }
Nrm = normalize(float3(nn.xy * Bump, nn.z)); Occ = o.r; return saturate(col) * lerp(1, o.r, 0.5);"""


def city_master():
    g = G("/Game/ZS/Materials/M_ZS_City", used_with_nanite=True, used_with_instanced_static_meshes=True)
    c = g.n("Custom", code=WALL, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="city"); outs = []
    for nm, ty in (("Nrm", "FLOAT3"), ("Rough", "FLOAT1"), ("Occ", "FLOAT1"), ("Met", "FLOAT1")):
        o = unreal.CustomOutput(); o.set_editor_property("output_name", nm); o.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, "CMOT_" + ty)); outs.append(o)
    wp = g.op("TruncateLWC", g.n("WorldPosition")); m = g.op("Multiply", wp, None, const_b=0.01); rnd = g.n("VertexInterpolator"); g.link(g.n("PerInstanceRandom"), rnd, ""); uv = g.n("TextureCoordinate")
    S = lambda nm, v: (nm, g.s(nm, v))
    custom(g, c, outs, [("A", "color"), ("AN", "normal"), ("AO", "mask")],
           [("UV", uv), ("DU", g.op("DDX", uv)), ("DV", g.op("DDY", uv)), ("WP", wp), ("DDXP", g.op("DDX", m)), ("DDYP", g.op("DDY", m)), ("VC", g.n("VertexColor")), ("Rnd", rnd), ("C0", g.v("C0", .6, .55, .46)), ("C1", g.v("C1", .6, .55, .46)),
            ("C2", g.v("C2", .6, .55, .46)), ("C3", g.v("C3", .6, .55, .46)), S("Scale", .4), S("Mean", .5), S("Grain", .8), S("Ro", .85), S("Metal", 0), S("Dirt", .8), S("Rust", 0), S("Ribs", 0), S("Road", 0), S("Dust", .8), S("Slab", 0), S("Flat", 0), S("Bump", 1), S("ByHouse", 1), S("ByPart", 0), S("Fine", 1), S("Chip", 0)])
    g.out(c, "BASE_COLOR"); g.out((c, "Nrm"), "NORMAL"); g.out((c, "Rough"), "ROUGHNESS"); g.out((c, "Occ"), "AMBIENT_OCCLUSION"); g.out((c, "Met"), "METALLIC"); g.out(g.s("Specular", 0.35), "SPECULAR"); return g.done()


PANE = NOISE + """float id = frac(VC.b * 9.7 + Rnd * 3.3); float d = n.F(UV * float2(1.7, 2.3) + id * 30); float3 dark = lerp(float3(0.012, 0.015, 0.018), float3(0.05, 0.052, 0.05), step(0.6, id));
float cur = step(0.45, frac(id * 5.1)) * smoothstep(0.18, 0.22, abs(frac(UV.x * 0.9 + id) - 0.5)); float3 cloth = lerp(float3(0.30, 0.26, 0.20), float3(0.16, 0.20, 0.22), frac(id * 13)) * (0.7 + 0.3 * sin(UV.x * 55));
float dust = saturate(d * 0.7 + 0.1); Rough = lerp(0.06, 0.34, dust); float on = step(1 - Lit, frac(id * 17.3)); float3 warm = lerp(float3(1.0, 0.56, 0.22), float3(0.75, 0.85, 1.0), step(0.78, frac(id * 23.1)));
Glow = on * warm * Power * (0.55 + 0.45 * frac(id * 31)) * lerp(0.35, 1, 1 - cur * 0.6) * (0.75 + 0.25 * n.N(UV * 1.4 + id * 9)); return lerp(lerp(dark, cloth * 0.45, cur), float3(0.22, 0.19, 0.15), dust * 0.16);"""


def glass_master():
    g = G("/Game/ZS/Materials/M_ZS_CityGlass", used_with_nanite=True, used_with_instanced_static_meshes=True)
    c = g.n("Custom", code=PANE, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="panes"); outs = []
    for nm, ty in (("Rough", "FLOAT1"), ("Glow", "FLOAT3")):
        o = unreal.CustomOutput(); o.set_editor_property("output_name", nm); o.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, "CMOT_" + ty)); outs.append(o)
    rnd = g.n("VertexInterpolator"); g.link(g.n("PerInstanceRandom"), rnd, "")
    custom(g, c, outs, [], [("UV", g.n("TextureCoordinate")), ("VC", g.n("VertexColor")), ("Rnd", rnd), ("Lit", g.s("Lit", 0)), ("Power", g.s("Power", 0))])
    g.out(c, "BASE_COLOR"); g.out((c, "Rough"), "ROUGHNESS"); g.out((c, "Glow"), "EMISSIVE_COLOR"); g.out(g.s("Specular", 0.7), "SPECULAR"); return g.done()


PROP = unreal.load_asset("/Game/ZS/Materials/M_ZS_SealProp"); MASTER = mat("M_ZS_City", city_master); PANES = mat("M_ZS_CityGlass", glass_master)


def tiles(n_):
    return {"T_A": unreal.load_asset(TL + n_ + "_C"), "T_AN": unreal.load_asset(TL + n_ + "_N"), "T_AO": unreal.load_asset(TL + n_ + "_ORH")}


# name: (tiling set, how light its picture is, palette, numbers). Cold sand and concrete for the first city, warmer ochres for the second (the *_r ones).
SAND = [(.50, .44, .35), (.42, .40, .36), (.56, .52, .44), (.36, .35, .33)]; WARM = [(.50, .38, .26), (.44, .36, .29), (.54, .46, .35), (.38, .27, .20)]
PAINT = [(.11, .20, .23), (.20, .10, .06), (.16, .17, .16), (.10, .16, .11)]; CLOTH = [(.26, .07, .05), (.07, .13, .24), (.34, .29, .20), (.08, .19, .13)]; BOARD = [(.05, .16, .30), (.36, .25, .05), (.28, .05, .05), (.06, .22, .13)]
GREY = [(.30, .29, .27)] * 4
LOOKS = {
    "Wall": ("plasterpaint", .45, SAND, dict(Scale=.35, Grain=.9, Ro=.9, Dirt=.95, Bump=1.6, Chip=.7)), "Wall_r": ("plasterpaint", .45, WARM, dict(Scale=.35, Grain=.9, Ro=.9, Dirt=.95, Bump=1.6, Chip=.7)),
    "Trim": ("plasterwhite", .6, [(.38, .365, .33), (.33, .32, .30), (.42, .39, .34), (.30, .29, .28)], dict(Scale=.5, Grain=1, Ro=.9, Dirt=1.1, Bump=1.5, Chip=.35)),
    "Frame": ("planks", .3, [(.16, .11, .07), (.34, .33, .31), (.10, .14, .16), (.22, .20, .17)], dict(Scale=.8, Grain=.35, Ro=.6, ByPart=1, Dirt=.5)),
    "Shutter": ("plasterwhite", .6, PAINT, dict(Scale=.6, Grain=.3, Ro=.5, Metal=.5, Rust=.5, Ribs=10, ByPart=1, Dirt=.7)),
    "Cloth": ("blanket", .3, CLOTH, dict(Scale=1.2, Grain=.35, Ro=.95, ByPart=1, Dirt=.5)),
    "Roof": ("roofmud", .3, [(.27, .25, .22), (.23, .22, .20), (.31, .28, .24), (.20, .19, .18)], dict(Scale=.3, Grain=.8, Ro=.92, Dirt=.6, Flat=1)),
    "Dark": ("plasterwhite", .6, [(.012, .012, .013)] * 4, dict(Grain=.2, Ro=.8, Dirt=0)),
    "Metal": ("plasterwhite", .6, [(.38, .38, .37), (.30, .31, .32), (.44, .43, .40), (.22, .22, .22)], dict(Scale=.7, Grain=.3, Ro=.45, Metal=.7, Rust=.45, ByPart=1, Dirt=.7)),
    "Sign": ("plasterwhite", .6, BOARD, dict(Scale=.8, Grain=.25, Ro=.5, ByPart=1, Dirt=.6)),
    "Road": ("gravel", .32, [(.105, .103, .10)] * 4, dict(Scale=.9, Grain=.55, Ro=.88, Flat=1, Road=1, Dirt=0, Bump=.9, Dust=.34)),
    # (the desert city, AMBER WARD: sun-bleached render, pale concrete, sand on the pavements)
    "Wall_h": ("plasterpaint", .45, [(.60, .52, .40), (.54, .49, .41), (.66, .61, .52), (.50, .42, .32)], dict(Scale=.35, Grain=.8, Ro=.92, Dirt=.8, Bump=1.5, Chip=.45)),
    "Trim_h": ("plasterwhite", .6, [(.52, .47, .39), (.46, .43, .37), (.58, .53, .45), (.42, .38, .32)], dict(Scale=.5, Grain=1, Ro=.9, Dirt=.9, Bump=1.4, Chip=.25)),
    "Roof_h": ("roofmud", .3, [(.40, .35, .27), (.36, .32, .26), (.44, .39, .31), (.33, .29, .23)], dict(Scale=.3, Grain=.7, Ro=.94, Dirt=.4, Flat=1)),
    "Pave_h": ("plasterwhite", .6, [(.42, .37, .29)] * 4, dict(Scale=.5, Grain=.9, Ro=.92, Flat=1, Slab=.5, Dirt=.35, Bump=1.1)),
    "Road_h": ("gravel", .32, [(.150, .138, .120)] * 4, dict(Scale=.9, Grain=.5, Ro=.9, Flat=1, Road=1, Dirt=0, Bump=.8, Dust=.85)),
    "Line_h": ("gravel", .32, [(.47, .44, .37)] * 4, dict(Scale=.9, Grain=.6, Ro=.85, Flat=1, Road=1, Dirt=0, Bump=.7, Dust=.95)),
    "Pave": ("plasterwhite", .6, GREY, dict(Scale=.5, Grain=.9, Ro=.9, Flat=1, Slab=.5, Dirt=.5, Bump=1.1))}
for nm, (t, mean, pal, num) in LOOKS.items():
    num = dict(num, Mean=mean)
    if num.get("ByPart"): num["ByHouse"] = 1
    if need("materials", D + "/Mats/MI_" + nm, CITY + "slab.fbx") or not eal.does_asset_exist(D + "/Mats/MI_" + nm):
        instance(D + "/Mats/MI_" + nm, MASTER, tiles(t), num, {"C%d" % i: c for i, c in enumerate(pal)}); log("look " + nm)
for nm, lit in (("Glass", dict(Lit=.05, Power=.5)), ("Glass_r", dict(Lit=.34, Power=2.2))):
    if "materials" in ONLY or not eal.does_asset_exist(D + "/Mats/MI_" + nm): instance(D + "/Mats/MI_" + nm, PANES, {}, lit); log("look " + nm)

SMALL = ("slab", "street", "phone", "lamp", "pole", "wires", "barrier", "bomb")
for f in sorted(os.listdir(CITY)):
    name = f[:-4]
    if not f.endswith(".fbx"): continue
    car, prop = name.startswith("car_"), name.startswith(("stall_", "backpack")); dest = D + ("/Cars" if car else "/Props" if prop or name in ("phone", "lamp", "pole", "wires", "barrier", "bomb") else "/Blocks")
    if not need(name, dest + "/SM_" + name, CITY + f): continue
    objs = zs.import_files([CITY + f], dest + "/tmp", zs.static_mesh_fbx_options()); mesh = eal.load_asset(objs[0]) if objs else None
    if not mesh: log("FAILED " + name); continue
    targets = [name] + (["car_corolla_w"] if name == "car_corolla" else [])
    for tn in targets:
        target = dest + "/SM_" + tn
        if eal.does_asset_exist(target): eal.delete_asset(target)
        if tn != name: eal.duplicate_asset(dest + "/SM_" + name, target)
        else: eal.rename_asset(objs[0].split(".")[0], target)
        mesh = eal.load_asset(target); slots = []
        if car or prop:
            g_ = GLB + "city/" + name; td = dest + "/T"
            t = {"BaseColor": texture(g_ + ".png", td, "color"), "Normal": texture(g_ + "_normal.png", td, "normal"), "Roughness": texture(g_ + "_roughness.png", td, "gray"), "Metallic": texture(g_ + "_metallic.png", td, "gray")}
            tint = (.62, .55, .43) if tn == "car_corolla_w" else (1, 1, 1)
            mesh.set_material(0, instance(dest + "/MI_" + tn, PROP, t, {"Dust": .18 if car else .05, "RoughnessScale": 1.0, "Specular": .5}, {"Tint": tint, "DustColour": (.33, .28, .22)}))
        else:
            for i, sl in enumerate(mesh.get_editor_property("static_materials")):
                nm = str(sl.get_editor_property("imported_material_slot_name")).split(".")[0]
                nm = {"street": "Road", "slab": "Pave"}.get(name, nm + ("_r" if name[0] == "g" and nm in ("Wall", "Glass") else "")); mi = D + "/Mats/MI_" + nm
                if eal.does_asset_exist(mi): mesh.set_material(i, unreal.load_asset(mi))
                else: slots.append("NO " + nm)
        solid(mesh, name not in ("street", "phone", "backpack")); eal.save_loaded_asset(mesh); log("%s: %s %s" % (tn, zs.describe_mesh(mesh), slots))

# ---- The crowd: five bodies, each with every clip it can play, baked for the graphics card (UInstancedSkinnedMeshComponent) ----
if "crowd" in ONLY or not ONLY:
    AN, MV = "/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_", "/Game/MovementAnimsetPro/Animations/InPlace/"
    CLIPS = [MV + "Idle", MV + "Idle2", MV + "WalkFwdLoop", MV + "RunFwdLoop", AN + "CivFlee", AN + "CivCower", AN + "CivTalk", AN + "CivStall", AN + "CivTea", AN + "CivElder"]
    lines = lambda f_: [l for l in open(ROOT + "/Tools/City/" + f_).read().split() if l.startswith("/Game/")]
    BODIES = [("Civ", i, l) for i, l in enumerate(lines("crowd.txt"))] * ("gulf" not in ONLY) + [("Gulf", i, l) for i, l in enumerate(lines("crowd_gulf.txt"))]      # (crowd gulf: those of the desert city alone)
    if "women" in ONLY: BODIES = [x for x in BODIES if "Woman" in x[2]]      # (crowd women: theirs alone)
    for who, i, b in BODIES:
        p = D + "/Crowd/TP_%s_%d" % (who, i); mesh = unreal.load_asset(b); sk = mesh.get_editor_property("skeleton"); SE = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        for l in range(SE.get_lod_count(mesh)):      # (bones packed for many at once, and their detail chosen on the card)
            bs = SE.get_lod_build_settings(mesh, l)
            if not bs.get_editor_property("optimize_for_instancing"): bs.set_editor_property("optimize_for_instancing", True); SE.set_lod_build_settings(mesh, l, bs); log("packed for a crowd: %s %d" % (mesh.get_name(), l))
        eal.save_loaded_asset(mesh)
        for m in mesh.get_editor_property("materials"):
            mi = m.get_editor_property("material_interface"); base = mi.get_base_material()
            if not base.get_editor_property("used_with_instanced_skinned_mesh"): base.set_editor_property("used_with_instanced_skinned_mesh", True); mel.recompile_material(base); eal.save_loaded_asset(base); log("crowd flag on " + base.get_name())
        fac = unreal.TransformProviderDataFactory(); fac.set_editor_property("provider_data_class", unreal.AnimSequenceTransformProviderData)
        a = unreal.load_asset(p) if eal.does_asset_exist(p) else zs.asset_tools.create_asset("TP_%s_%d" % (who, i), D + "/Crowd", None, fac)
        seq = []
        for k, c in enumerate(CLIPS):
            src = unreal.load_asset(c); bp = D + "/Crowd/A_%s%d_%d" % (who, i, k)
            if eal.does_asset_exist(bp): eal.delete_asset(bp)
            af = unreal.AnimSequenceFactory(); af.set_editor_property("target_skeleton", sk); an = zs.asset_tools.create_asset("A_%s%d_%d" % (who, i, k), D + "/Crowd", unreal.AnimSequence, af)
            if not (src and an and unreal.ZSCrowdBake.bake_clip(mesh, src, an, 30, 9.0 if "Woman" in b and k < 3 else 0.0)): log      # (women's arms hang by their sides, not as the broad man's who was filmed)("NOT BAKED " + c)
            else: eal.save_loaded_asset(an)
            q = unreal.AnimSequenceTransformProviderSequence(); q.set_editor_property("sequence", an); seq.append(q)
        a.set_editor_property("skinned_asset", mesh); a.set_editor_property("sequences", seq)
        eal.save_loaded_asset(a); log("crowd %d: %s on %s, %d clips, layers %s" % (i, mesh.get_name(), sk.get_path_name(), len(seq), a.get_editor_property("layers")))
log("done")
