"""The operator's swappable bodies, gear and camouflage cloths into the game: /Game/ZS_Imported/Seal/Kit.

  Tools/Seal/import_kit.sh [material] [camo] [textures] [ui] [name ...]      (nothing named: whatever is newer on disk)

Everything wears one material, M_ZS_SealKit: cloth is printed with a camouflage laid on in the rest pose (so the print runs
over seams and is the same size on every piece), skin takes the wearer's own tone, and gloves, boots and hard parts a tint.
"""
import glob
import json
import os
import sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "Body")); import body_standard      # (Docs/BodyStandard.md: every body has its root, or it does not come in)
_src = open(os.path.join(HERE, "import_seal.py"), encoding="utf-8").read()
_ns = {"__name__": "kit", "__file__": os.path.join(HERE, "import_seal.py")}
exec(compile(_src[:_src.index("def prop_master")], "import_seal.py", "exec"), _ns)
exec(compile(_src[_src.index("def texture("):_src.index("# What men walk")], "import_seal.py", "exec"), _ns)
globals().update({k: v for k, v in _ns.items() if not k.startswith("__")})
KIT = "/Game/ZS_Imported/Seal/Kit"; TEX = PREP + "kit/"; MAT = "/Game/ZS/Materials/M_ZS_SealKit"


def material():
    g = G(MAT, used_with_skeletal_mesh=True, used_with_morph_targets=True)
    c = g.tex("BaseColor", "color"); n = g.tex("Normal", "normal"); m = g.tex("Masks", "mask")
    lum = g.op("DotProduct", (c, "RGB"), g.n("Constant3Vector", constant=unreal.LinearColor(0.3, 0.59, 0.11, 1)))
    # where this spot is on the man standing at rest, and which way it faces: the cloth is laid on from three sides
    p = g.n("VertexInterpolator"); g.link(g.n("PreSkinnedPosition"), p, "VS"); nn = g.n("VertexInterpolator"); g.link(g.n("PreSkinnedNormal"), nn, "VS")
    uvw = g.op("Divide", p, g.s("CamoSize", 60.0)); w = g.op("Power", g.op("Abs", nn), None, const_exponent=6.0)
    cloth = g.n("TextureObjectParameter", parameter_name="Camo", sampler_type=ST.SAMPLERTYPE_COLOR, texture=white)
    u = g.n("Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code="float3 W=Wt/max(dot(Wt,1),1e-4);\nfloat2 dx=ddx(P.xz),dy=ddy(P.xz);\n"
            "return W.y*Texture2DSample(Cloth,ClothSampler,float2(P.x,-P.z)).rgb+W.x*Texture2DSample(Cloth,ClothSampler,float2(P.y,-P.z)+0.37).rgb+W.z*Texture2DSample(Cloth,ClothSampler,P.xy+0.71).rgb;")
    ins = []
    for nm in ("P", "Wt", "Cloth"):
        i = unreal.CustomInput(); i.set_editor_property("input_name", nm); ins.append(i)
    u.set_editor_property("inputs", ins); g.link(uvw, u, "P"); g.link(w, u, "Wt"); g.link(cloth, u, "Cloth")
    a = (m, "A"); fab = g.op("Multiply", g.op("Saturate", g.op("Multiply", g.op("Subtract", a, None, const_b=0.72), None, const_b=8.0)), g.s("ClothOn", 1.0))
    skin = g.op("Saturate", g.op("Subtract", None, g.op("Multiply", g.op("Abs", g.op("Subtract", a, None, const_b=0.5)), None, const_b=8.0), const_a=1.6))
    shade = g.op("Clamp", g.op("Power", g.op("Divide", lum, g.s("ClothLum", 0.14)), g.s("ClothContrast", 0.85)), g.n("Constant", r=0.22), g.n("Constant", r=1.7))
    printed = g.op("Multiply", g.op("Multiply", u, g.v("ClothTint", 1, 1, 1)), shade)
    dyed = g.op("Multiply", g.v("Tint", 0.2, 0.17, 0.12), g.op("Clamp", g.op("Divide", lum, g.s("TintLum", 0.1)), g.n("Constant", r=0.05), g.n("Constant", r=2.6)))
    rest = g.op("LinearInterpolate", (c, "RGB"), dyed, g.s("TintOn", 0.0))
    col = g.op("LinearInterpolate", rest, g.op("Multiply", (c, "RGB"), g.v("SkinTint", 1, 1, 1)), skin)
    col = g.op("LinearInterpolate", col, printed, fab)
    ao = g.op("LinearInterpolate", None, (m, "R"), g.s("AOInColour", 0.55), const_a=1.0); col = g.op("Multiply", col, ao)
    # the valley's dust: on what faces up, and rising from the boots
    z = g.op("ComponentMask", p, r=False, g=False, b=True, a=False); up = g.op("Saturate", g.op("ComponentMask", g.n("PixelNormalWS"), r=False, g=False, b=True, a=False))
    low = g.op("Saturate", g.op("Subtract", None, g.op("Divide", z, None, const_b=55.0), const_a=1.0))
    d = g.op("Saturate", g.op("Multiply", g.op("Add", g.op("Multiply", up, None, const_b=0.35), low), g.op("Multiply", g.s("Dust", 0.25), g.op("Add", (m, "G"), None, const_b=0.25))))
    col = g.op("LinearInterpolate", col, g.v("DustColour", 0.36, 0.27, 0.18), d)
    r = g.op("LinearInterpolate", g.op("Saturate", g.op("Multiply", (m, "G"), g.s("RoughnessScale", 1.0))), g.op("Max", (m, "G"), None, const_b=0.80), fab)
    r = g.op("LinearInterpolate", r, None, d, const_b=0.95)
    g.out(col, "BASE_COLOR"); g.out((n, "RGB"), "NORMAL"); g.out((m, "R"), "AMBIENT_OCCLUSION"); g.out(r, "ROUGHNESS"); g.out(g.op("Multiply", (m, "B"), g.op("OneMinus", d)), "METALLIC"); g.out(g.s("Specular", 0.4), "SPECULAR")
    g.out(air(g, 0.0, 96.0, 14.0), "WORLD_POSITION_OFFSET")      # (nothing moves until ZSSealKit says this piece hangs loose)
    return g.done()


def gun_material():
    """The guns: M_ZS_SealProp's picture, and over it, if asked, a coat of paint: one colour or a printed pattern laid on from the
    side and from above, worn back to the metal on the edges, thin where the hands go."""
    g = G("/Game/ZS/Materials/M_ZS_SealGun", used_with_nanite=True, used_with_static_lighting=False)
    c = g.tex("BaseColor", "color"); n = g.tex("Normal", "normal"); r = g.tex("Roughness", "gray"); m = g.tex("Metallic", "gray"); ao = g.tex("AO", "gray")
    wg = "/Game/ZS/Materials/T_ZS_WhiteGray"
    if not eal.does_asset_exist(wg): zs.import_texture(PREP + "T_ZS_WhiteGray.png", "/Game/ZS/Materials", "gray")
    for x in (r, m, ao): x.set_editor_property("texture", unreal.load_asset(wg))      # (a white of the right kind: the compiler refuses the engine's coloured one)
    lum = g.op("DotProduct", (c, "RGB"), g.n("Constant3Vector", constant=unreal.LinearColor(0.3, 0.59, 0.11, 1)))
    aol = g.op("LinearInterpolate", None, (ao, "R"), g.s("AOInColour", 0.45), const_a=1.0)
    bare = g.op("Multiply", g.op("Multiply", g.op("Power", g.op("Max", (c, "RGB"), None, const_b=0.0), g.s("Contrast", 1.05)), g.v("Tint", 1, 1, 1)), aol)
    p = g.n("LocalPosition"); nl = g.n("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL); g.link(g.n("VertexNormalWS"), nl, "")
    cloth = g.n("TextureObjectParameter", parameter_name="Camo", sampler_type=ST.SAMPLERTYPE_COLOR, texture=white)
    u = g.n("Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code="float3 W=pow(abs(Nl),4); W/=max(dot(W,1),1e-4); float3 Q=P/Size;\n"
            "return W.x*Texture2DSample(Cloth,ClothSampler,float2(Q.y,-Q.z)).rgb+W.y*Texture2DSample(Cloth,ClothSampler,float2(Q.x,-Q.z)+0.37).rgb+W.z*Texture2DSample(Cloth,ClothSampler,Q.yx+0.71).rgb;")
    # (where the paint has gone: the scan's own edges, which its normal picture bends round, and a cloudy hand-rub)
    k = g.n("Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, code="float e=length(Nm.xy); float3 q=P*0.55; float3 i=floor(q),f=frac(q); f=f*f*(3-2*f); float a=0,w=0;\n"
            "for(int x=0;x<2;x++)for(int y=0;y<2;y++)for(int z=0;z<2;z++){float3 o=float3(x,y,z); float h=frac(sin(dot(i+o,float3(12.9898,78.233,37.719)))*43758.5453); float3 b=lerp(1-f,f,o); a+=h*b.x*b.y*b.z;}\n"
            "return saturate((e*(0.55+a*0.9)-lerp(0.80,0.10,Wear))*5.0)+saturate((a-lerp(1.05,0.66,Wear))*4.0)*0.6;")
    def ins(node, *names):
        L_ = []
        for nm in names:
            i = unreal.CustomInput(); i.set_editor_property("input_name", nm); L_.append(i)
        node.set_editor_property("inputs", L_)
    ins(u, "P", "Nl", "Size", "Cloth"); g.link(p, u, "P"); g.link(nl, u, "Nl"); g.link(g.s("CamoSize", 34.0), u, "Size"); g.link(cloth, u, "Cloth")
    ins(k, "P", "Nm", "Wear"); g.link(p, k, "P"); g.link((n, "RGB"), k, "Nm"); g.link(g.s("PaintWear", 0.45), k, "Wear")
    coat = g.op("LinearInterpolate", g.v("PaintColour", 0.3, 0.2, 0.11), u, g.s("PaintCamoOn", 0.0))
    detail = g.op("Clamp", g.op("Power", g.op("Divide", g.op("Add", lum, None, const_b=0.02), None, const_b=0.07), None, const_exponent=0.34), g.n("Constant", r=0.6), g.n("Constant", r=1.3))
    coat = g.op("Multiply", g.op("Multiply", coat, detail), g.op("LinearInterpolate", None, (ao, "R"), None, const_a=1.0, const_alpha=0.8))
    on = g.op("Multiply", g.s("Paint", 0.0), g.op("OneMinus", g.op("Saturate", k)))
    g.out(g.op("LinearInterpolate", bare, coat, on), "BASE_COLOR"); g.out((n, "RGB"), "NORMAL"); g.out((ao, "R"), "AMBIENT_OCCLUSION")
    rr = g.op("Saturate", g.op("Multiply", (r, "R"), g.s("RoughnessScale", 1.0)))
    g.out(g.op("LinearInterpolate", rr, g.s("PaintRough", 0.68), on), "ROUGHNESS"); g.out(g.op("LinearInterpolate", (m, "R"), g.s("PaintMetal", 0.0), on), "METALLIC"); g.out(g.s("Specular", 0.45), "SPECULAR")
    return g.done()


def sleeve_material():
    """His own sleeve in first person: the same cloth as on the body, laid on where the arm was modelled (straight), a ripstop
    grid over it, the arm model's own creases kept and its thick stitching held back."""
    g = G("/Game/ZS/Materials/M_ZS_SealSleeve", used_with_skeletal_mesh=True)
    c = g.tex("BC", "color"); n = g.tex("NM", "normal")
    p = g.n("VertexInterpolator"); g.link(g.n("PreSkinnedPosition"), p, "VS"); nn = g.n("VertexInterpolator"); g.link(g.n("PreSkinnedNormal"), nn, "VS")
    cloth = g.n("TextureObjectParameter", parameter_name="Camo", sampler_type=ST.SAMPLERTYPE_COLOR, texture=white)
    def custom(t, code, *names):
        e = g.n("Custom", output_type=getattr(unreal.CustomMaterialOutputType, t), code=code); L_ = []
        for nm in names:
            i = unreal.CustomInput(); i.set_editor_property("input_name", nm); L_.append(i)
        e.set_editor_property("inputs", L_); return e
    u = custom("CMOT_FLOAT3", "float3 W=pow(abs(Nl),5); W/=max(dot(W,1),1e-4); float3 Q=P/Size;\n"
               "return W.x*Texture2DSample(Cloth,ClothSampler,float2(Q.y,-Q.z)).rgb+W.y*Texture2DSample(Cloth,ClothSampler,float2(Q.x,-Q.z)+0.37).rgb+W.z*Texture2DSample(Cloth,ClothSampler,Q.yx+0.71).rgb;", "P", "Nl", "Size", "Cloth")
    g.link(p, u, "P"); g.link(nn, u, "Nl"); g.link(g.s("CamoSize", 45.0), u, "Size"); g.link(cloth, u, "Cloth")
    uv = g.n("TextureCoordinate")
    # the weave: a raised thread every half centimetre both ways, fine threads between, gone where it would shimmer
    w = custom("CMOT_FLOAT3", "float2 a=T*Cells; float2 fw=max(fwidth(a),1e-4); float keep=saturate(1-max(fw.x,fw.y)*1.6); float2 f=abs(frac(a)-0.5); float2 l=smoothstep(0.40,0.47,f);\n"
               "float fine=(sin(a.x*50.27)*sin(a.y*50.27))*saturate(1-max(fw.x,fw.y)*14); float2 s=sign(frac(a)-0.5)*l*(1-l)*4; return float3(s*0.16*keep, 1+(max(l.x,l.y)*0.16-0.04)*keep+fine*0.05);", "T", "Cells")
    g.link(uv, w, "T"); g.link(g.s("Cells", 130.0), w, "Cells")
    fold = g.op("Clamp", g.op("LinearInterpolate", None, g.op("Multiply", (c, "R"), None, const_b=4.63), g.s("Folds", 0.7), const_a=1.0), g.n("Constant", r=0.55), g.n("Constant", r=1.3))
    col = g.op("Multiply", g.op("Multiply", g.op("Multiply", u, g.v("ClothTint", 1, 1, 1)), fold), g.op("ComponentMask", w, r=False, g=False, b=True, a=False))
    nx = custom("CMOT_FLOAT3", "return normalize(float3(N0.xy*Str+W.xy,1));", "N0", "W", "Str"); g.link((n, "RGB"), nx, "N0"); g.link(w, nx, "W"); g.link(g.s("Creases", 0.7), nx, "Str")
    g.out(col, "BASE_COLOR"); g.out(nx, "NORMAL"); g.out(g.n("Constant", r=0.86), "ROUGHNESS"); g.out(g.n("Constant", r=0.25), "SPECULAR")
    return g.done()


def lin(x): return [((v + 0.055) / 1.055) ** 2.4 if v > 0.04045 else v / 12.92 for v in x]


info = json.load(open(TEX + "kit.json")); SETS = [o for o in ONLY if o in ("material", "camo", "textures", "ui", "guns", "sleeve", "nvg")]; NAMES = [o for o in ONLY if o not in SETS]
master = material() if "material" in SETS or not eal.does_asset_exist(MAT) else unreal.load_asset(MAT)
for f in sorted(glob.glob(PREP + "camo/T_ZS_Camo_*.png")):
    nm = os.path.basename(f)[:-4]
    if "camo" in SETS or not eal.does_asset_exist(KIT + "/Camo/" + nm):
        texture(f, KIT + "/Camo", "color"); log("cloth " + nm)
if "nvg" in SETS: exec(compile(open(os.path.join(HERE, "nvg_material.py")).read(), "nvg_material.py", "exec"), {}); NAMES = NAMES or ["(none)"]
if "sleeve" in SETS: sleeve_material(); log("sleeve"); NAMES = NAMES or ["(none)"]
if "guns" in SETS:      # (every gun and part on M_ZS_SealGun, so any of them can be painted)
    gm = gun_material(); rt = unreal.load_asset("/Game/ZS_Imported/Materials/M_ZS_Reticle"); rt.set_editor_property("used_with_nanite", True); mel.recompile_material(rt); eal.save_loaded_asset(rt, False)
    ring = unreal.load_asset("/Game/ZS_Imported/Weapons/Collection/SFHolo/SM_SFHolo_Reticle"); ns = ring.get_editor_property("nanite_settings"); ns.set_editor_property("enabled", False); ring.set_editor_property("nanite_settings", ns); eal.save_loaded_asset(ring, False)      # (a ring as thin as a hair: Nanite threw most of it away)
    for mesh_, gun_ in SPEC["guns"].items():
        q_ = "/Game/ZS_Imported/Weapons/Collection/%s/MI_%s" % (gun_, mesh_)
        if not eal.does_asset_exist(q_): log("no " + q_); continue
        mi_ = unreal.load_asset(q_); mel.set_material_instance_parent(mi_, gm); mel.update_material_instance(mi_); eal.save_loaded_asset(mi_, False); log("paintable " + gun_)
    NAMES = NAMES or ["(none)"]
if "ui" in SETS:      # (the menus' pictures: pack_ui.py)
    UI = "/Game/ZS_Imported/Seal/UI"
    for f in sorted(glob.glob(PREP + "ui/T_Seal*.png")):
        nm = os.path.basename(f)[:-4]; u_ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + "ZS_Imported/Seal/UI/" + nm + ".uasset"
        if os.path.exists(u_) and os.path.getmtime(u_) > os.path.getmtime(f): continue
        t = texture(f, UI, "color"); t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON if "UI_" in nm else unreal.TextureCompressionSettings.TC_BC7); t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP); t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP); t.set_editor_property("never_stream", True); eal.save_loaded_asset(t); log("menu picture " + nm)
    NAMES = NAMES or ["(none)"]
if "textures" in SETS:      # (only pictures that are newer on disk: the meshes stay as they are)
    for t in sorted(info):
        for s_, k in (("C", "color"), ("N", "normal"), ("M", "mask")):
            f = TEX + "T_%s_%s.png" % (t, s_); u_ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + (KIT + "/T/T_%s_%s.uasset" % (t, s_))[len("/Game/"):]
            if os.path.exists(f) and os.path.exists(u_) and os.path.getmtime(f) > os.path.getmtime(u_): texture(f, KIT + "/T", k); log("picture %s %s" % (t, s_))
    NAMES = NAMES or ["(none)"]
skel = unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton")
todo = []
for f in sorted(glob.glob(PREP + "gear/g_*.fbx")): n_ = os.path.basename(f)[:-4]; t_ = n_[:-2] if n_.endswith("_l") else n_; todo.append((n_, f, "g_belt_war" if t_ in ("g_belt_slick", "g_belt_hip") else "g_belt_patrol" if t_ == "g_belt_sapper" else "g_strap" if t_.startswith("g_strap_") else t_, None))      # (_l: the size over a jacket, same pictures)
for d in sorted(glob.glob(CHAR + "SK_ZS_Op?")):
    b = os.path.basename(d)
    for part in ("Head", "HeadCap", "HeadLow", "HeadMask", "HeadGait", "HeadGaitCap", "HeadGaitLow", "HeadTube", "HeadTubeCap", "HeadTubeLow", "HeadHood", "Top", "Legs", "LegsLong", "Hands", "Feet", "FeetIn"): todo.append(("%s_%s" % (b, part), "%s/%s_%s.fbx" % (d, b, part), b, part))
done_tex = set()
for name, fbx, t, part in todo:
    asset = KIT + "/" + (name if part else "SK_ZS_" + name)
    pkg = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + asset[len("/Game/"):] + ".uasset"
    if NAMES and name not in NAMES and t not in NAMES or not os.path.exists(fbx) or t not in info: continue
    if not NAMES and (SETS or os.path.exists(pkg) and os.path.getmtime(pkg) > os.path.getmtime(fbx)): continue
    td = KIT + "/T"; have = lambda s: unreal.load_asset(td + "/T_%s_%s" % (t, s)) if eal.does_asset_exist(td + "/T_%s_%s" % (t, s)) else None
    if t not in done_tex:
        new_ = lambda s: not have(s) or os.path.getmtime(TEX + "T_%s_%s.png" % (t, s)) > os.path.getmtime(pkg.rsplit("/", 1)[0] + "/T/T_%s_%s.uasset" % (t, s))
        for s, k in (("C", "color"), ("N", "normal"), ("M", "mask")):
            if new_(s): texture(TEX + "T_%s_%s.png" % (t, s), td, k)
        done_tex.add(t)
    inf = info[t]; kj = json.load(open(CHAR + t + "/kit.json")) if part else {}; L = lambda v: lin([v])[0]
    sc = {"ClothOn": 0.0 if part and part.startswith(("Head", "Hands", "Feet")) or inf["share"] < 0.02 else 1.0, "ClothLum": max(0.03, L(inf["cloth"])), "TintLum": max(0.012, L(kj.get("lum" + part.replace("In", ""), inf["other"]) if part else inf["other"])), "TintOn": 0.0,
          "Dust": 0.0 if part and part.startswith("Head") else 0.3, "AOInColour": 0.35 if part and part.startswith("Head") else 0.6}
    mi = instance(KIT + "/MI_" + name, master, {"BaseColor": have("C"), "Normal": have("N"), "Masks": have("M")}, sc)
    ui = unreal.FbxImportUI(); ui.import_mesh = True; ui.import_as_skeletal = True; ui.import_materials = False; ui.import_textures = False
    ui.import_animations = False; ui.create_physics_asset = False; ui.skeleton = skel; ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    sk = ui.skeletal_mesh_import_data; sk.set_editor_property("convert_scene", True); sk.set_editor_property("import_morph_targets", False); sk.set_editor_property("use_t0_as_ref_pose", False)
    import shutil
    os.makedirs(PREP + "kit/fbx", exist_ok=True); put = PREP + "kit/fbx/" + asset.rsplit("/", 1)[1] + ".fbx"; body_standard.ready(fbx, put)      # (the asset takes the file's name)
    objs = zs.import_files([put], KIT, ui); mesh = next((a for a in (eal.load_asset(o) for o in objs) if isinstance(a, unreal.SkeletalMesh)), None)
    if not mesh: log("FAILED kit %s %s" % (name, objs)); continue
    wrong = body_standard.refuse(mesh)
    if wrong: log("REFUSED kit %s: %s" % (name, wrong)); continue
    if part == "Top": mesh.set_editor_property("physics_asset", unreal.load_asset("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/SK_Mannequin_PhysicsAsset"))
    try: unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(mesh, 4, False, False)
    except Exception as e: log("lod skipped " + str(e))
    new = []
    for q in mesh.get_editor_property("materials"):
        sm = unreal.SkeletalMaterial(); sm.set_editor_property("material_interface", mi); sm.set_editor_property("material_slot_name", q.get_editor_property("material_slot_name")); new.append(sm)
    mesh.set_editor_property("materials", new); eal.save_loaded_asset(mesh); log("kit %s: %s" % (name, str(mesh.get_bounds().box_extent)))
log("kit done")
LOG.close()
