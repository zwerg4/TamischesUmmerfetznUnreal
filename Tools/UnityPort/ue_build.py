"""
Runs INSIDE Unreal (UnrealEditor-Cmd ... -run=pythonscript -script=ue_build.py).
Imports the extracted Unity assets and builds /Game/TU/Maps/StartScene + /Game/TU/Maps/Track_Easter.
Re-runnable: assets are replaced, maps are rebuilt.
"""
import json, os, sys, math
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
UNITY = r"C:\Users\fabio\Documents\Unity\tamischesummfetznALL-master\tamischesummfetznALL-master\Assets"
ROOT = "/Game/TU"
STEPS = sys.argv[1:] if len(sys.argv) > 1 else ["assets", "maps"]

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
LOG = []

def log(*a):
    s = " ".join(str(x) for x in a)
    LOG.append(s)
    unreal.log("TUBUILD " + s)

import time
PROJECT_CONTENT = os.path.normpath(os.path.join(HERE, "..", "..", "Content"))

def save(asset):
    """Save with retries: package saves fail intermittently on this machine (tmp file 'could not open')."""
    path = asset.get_path_name().split(".")[0]
    disk = os.path.join(PROJECT_CONTENT, path[len("/Game/"):].replace("/", os.sep) + ".uasset")
    for i in range(12):
        before = os.path.getmtime(disk) if os.path.exists(disk) else 0
        ok = EAL.save_loaded_asset(asset, False)
        if ok and os.path.exists(disk) and os.path.getmtime(disk) != before:
            return True
        time.sleep(0.25 + 0.25 * i)
    log("SAVE FAILED", path)
    return False

def load_json(name):
    with open(os.path.join(OUT, name)) as f:
        return json.load(f)

# ------------------------------------------------------------------------------------------------ import helpers
def import_file(path, dest, name=None, options=None):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = dest
    if name:
        t.destination_name = name
    t.automated = True
    t.replace_existing = True
    t.save = False
    if options:
        t.options = options
    AT.import_asset_tasks([t])
    paths = list(t.imported_object_paths)
    if not paths:
        log("IMPORT FAILED", path)
    for p in paths:
        a = unreal.load_asset(p)
        if a:
            save(a)
    return paths

def import_texture(rel_or_abs, dest, name=None, srgb=True, ui=False, normal=False):
    p = rel_or_abs if os.path.isabs(rel_or_abs) else os.path.join(UNITY, rel_or_abs)
    if name is None:
        name = "T_" + "".join(c if c.isalnum() else "_" for c in os.path.splitext(os.path.basename(p))[0])
    full = dest + "/" + name
    if EAL.does_asset_exist(full):
        return unreal.load_asset(full)
    paths = import_file(p, dest, name)
    if not paths:
        return None
    tex = unreal.load_asset(paths[0])
    tex.set_editor_property("srgb", srgb)
    if ui:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    if not srgb and not normal:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    if normal:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    save(tex)
    return tex

def mesh_options(combine=True, absolute=True, collision=False):
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = False
    o.import_materials = False
    o.import_textures = False
    o.import_animations = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = o.static_mesh_import_data
    d.combine_meshes = combine
    d.set_editor_property("transform_vertex_to_absolute", absolute)
    d.set_editor_property("generate_lightmap_u_vs", False)
    d.set_editor_property("auto_generate_collision", collision)
    d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return o

# ------------------------------------------------------------------------------------------------ materials
def new_material(path, name):
    full = path + "/" + name
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    return AT.create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())

def expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e

def build_master_materials():
    p = ROOT + "/Materials"
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")

    # --- lit opaque / masked / translucent master
    for name, blend, two_sided in (("M_TU_Lit", unreal.BlendMode.BLEND_OPAQUE, False),
                                   ("M_TU_Masked", unreal.BlendMode.BLEND_MASKED, True),
                                   ("M_TU_Glass", unreal.BlendMode.BLEND_TRANSLUCENT, True)):
        m = new_material(p, name)
        m.set_editor_property("blend_mode", blend)
        m.set_editor_property("two_sided", two_sided)
        tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, 0, parameter_name="BaseTex", texture=white)
        tint = expr(m, unreal.MaterialExpressionVectorParameter, -800, 300, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
        mul = expr(m, unreal.MaterialExpressionMultiply, -400, 100)
        MEL.connect_material_expressions(tex, "RGB", mul, "A")
        MEL.connect_material_expressions(tint, "", mul, "B")
        MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
        met = expr(m, unreal.MaterialExpressionScalarParameter, -400, 300, parameter_name="Metallic", default_value=0.0)
        rough = expr(m, unreal.MaterialExpressionScalarParameter, -400, 400, parameter_name="Roughness", default_value=0.6)
        emis = expr(m, unreal.MaterialExpressionVectorParameter, -400, 500, parameter_name="Emissive", default_value=unreal.LinearColor(0, 0, 0, 1))
        MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
        MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
        MEL.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        if blend == unreal.BlendMode.BLEND_MASKED:
            MEL.connect_material_property(tex, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
            m.set_editor_property("opacity_mask_clip_value", 0.4)
        if blend == unreal.BlendMode.BLEND_TRANSLUCENT:
            op = expr(m, unreal.MaterialExpressionScalarParameter, -400, 600, parameter_name="Opacity", default_value=0.35)
            MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
        MEL.recompile_material(m)
        save(m)

    # --- terrain: 4 splat layers with world aligned tiling (Unity TerrainLayer tile sizes)
    tinfo = load_json("terrain.json")
    m = new_material(p, "M_TU_Terrain")
    splat_tex = import_texture(os.path.join(OUT, "T_TerrainSplat.png"), ROOT + "/Textures/Terrain", "T_TerrainSplat", srgb=False)
    splat_tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    splat_tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    save(splat_tex)
    splat = expr(m, unreal.MaterialExpressionTextureSample, -1400, 0, texture=splat_tex,
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    wp = expr(m, unreal.MaterialExpressionWorldPosition, -2000, 400)
    mx = expr(m, unreal.MaterialExpressionComponentMask, -1800, 400, r=True, g=False, b=False, a=False)
    my = expr(m, unreal.MaterialExpressionComponentMask, -1800, 500, r=False, g=True, b=False, a=False)
    MEL.connect_material_expressions(wp, "", mx, "")
    MEL.connect_material_expressions(wp, "", my, "")
    uvw = expr(m, unreal.MaterialExpressionAppendVector, -1650, 450)
    MEL.connect_material_expressions(my, "", uvw, "A")   # Unity x -> UE Y
    MEL.connect_material_expressions(mx, "", uvw, "B")   # Unity z -> UE X
    acc = None
    for i, layer in enumerate(tinfo["layers"]):
        lt = import_texture(layer["diffuse"], ROOT + "/Textures/Terrain")
        div = expr(m, unreal.MaterialExpressionDivide, -1400, 300 + i * 250)
        c2 = expr(m, unreal.MaterialExpressionConstant2Vector, -1600, 650 + i * 250, r=layer["tile"][0] * 100.0, g=layer["tile"][1] * 100.0)
        MEL.connect_material_expressions(uvw, "", div, "A")
        MEL.connect_material_expressions(c2, "", div, "B")
        s = expr(m, unreal.MaterialExpressionTextureSample, -1100, 300 + i * 250, texture=lt)
        MEL.connect_material_expressions(div, "", s, "UVs")
        w = expr(m, unreal.MaterialExpressionMultiply, -800, 300 + i * 250)
        MEL.connect_material_expressions(s, "RGB", w, "A")
        MEL.connect_material_expressions(splat, "RGBA"[i], w, "B")
        if acc is None:
            acc = w
        else:
            add = expr(m, unreal.MaterialExpressionAdd, -600, 300 + i * 250)
            MEL.connect_material_expressions(acc, "", add, "A")
            MEL.connect_material_expressions(w, "", add, "B")
            acc = add
    MEL.connect_material_property(acc, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(m, unreal.MaterialExpressionConstant, -400, 700, r=0.92)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    save(m)

def make_mi(name, parent, tex=None, tint=(1, 1, 1, 1), metallic=0.0, roughness=0.6, emissive=None, opacity=None):
    p = ROOT + "/Materials"
    full = p + "/" + name
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    mi = AT.create_asset(name, p, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, unreal.load_asset(ROOT + "/Materials/" + parent))
    if tex:
        MEL.set_material_instance_texture_parameter_value(mi, "BaseTex", tex)
    MEL.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(*tint))
    MEL.set_material_instance_scalar_parameter_value(mi, "Metallic", metallic)
    MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", roughness)
    if emissive:
        MEL.set_material_instance_vector_parameter_value(mi, "Emissive", unreal.LinearColor(*emissive))
    if opacity is not None:
        MEL.set_material_instance_scalar_parameter_value(mi, "Opacity", opacity)
    save(mi)
    return mi

def unity_mi(name, mats, override_parent=None):
    d = mats[name]
    tex = import_texture(d["tex"], ROOT + "/Textures") if d["tex"] else None
    c = d["color"]
    parent = override_parent or ("M_TU_Glass" if d["transparent"] else "M_TU_Lit")
    return make_mi("MI_" + "".join(ch if ch.isalnum() else "_" for ch in name), parent, tex, (c[0], c[1], c[2], 1.0),
                   d["metallic"], max(0.08, 1.0 - d["smoothness"]), opacity=c[3] if d["transparent"] else None)

# ------------------------------------------------------------------------------------------------ assets
def build_assets():
    mats = load_json("materials.json")
    build_master_materials()

    # ---- sounds
    for f in sorted(os.listdir(os.path.join(OUT, "Audio"))):
        name = os.path.splitext(f)[0]
        paths = import_file(os.path.join(OUT, "Audio", f), ROOT + "/Audio", name)
        if paths:
            s = unreal.load_asset(paths[0])
            if name.startswith("Engine_") or name in ("Nitro", "Brake", "BrakeGrass") or name.startswith("Music_"):
                s.set_editor_property("looping", True)
            save(s)

    # ---- UI textures
    for n in ("logo200x201Easter", "speaker_mute", "speaker_unmute"):
        import_texture(os.path.join(UNITY, "Images", n + ".png"), ROOT + "/UI", n, ui=True)

    # ---- car
    car_paths = import_file(os.path.join(UNITY, r"RCK 2.3\Models\Vahicles\RallyCar\RallyCar.FBX"), ROOT + "/Meshes/Car", None,
                            mesh_options(combine=False, absolute=True))
    car_mis = {n: unity_mi(n, mats) for n in ("Body", "BottomCar", "Glass", "Inside", "Ref", "Wheel", "Default Materia")}
    # body is a lacquered car body -> a bit more saturated/brighter than URP's 0.5 grey tint
    for p in car_paths:
        sm = unreal.load_asset(p)
        if not isinstance(sm, unreal.StaticMesh):
            continue
        slots = sm.get_editor_property("static_materials")
        names = []
        for i, s in enumerate(slots):
            sn = str(s.get_editor_property("material_slot_name"))
            names.append(sn)
            match = None
            for k in car_mis:
                if k.lower().replace(" ", "") in sn.lower().replace(" ", "").replace("_", ""):
                    match = car_mis[k]
            if match is None:
                match = car_mis["Body"]
            sm.set_material(i, match)
        log("car mesh", p, "slots", names)
        save(sm)

    # ---- trees (YAML meshes -> OBJ)
    tree_tex = import_texture(os.path.join(UNITY, r"Asset\Tree9\Tree9_1_Textures\diffuse.png"), ROOT + "/Textures", "T_Tree9_Atlas")
    mi_bark = make_mi("MI_TreeBark", "M_TU_Masked", tree_tex, (0.85, 0.85, 0.85, 1), 0.0, 0.9)
    mi_leaf = make_mi("MI_TreeLeaves", "M_TU_Masked", tree_tex, (0.9, 1.0, 0.9, 1), 0.0, 0.8)
    for n in ("SM_Tree9_2", "SM_Tree9_4"):
        paths = import_file(os.path.join(OUT, n + ".obj"), ROOT + "/Meshes", n, mesh_options())
        sm = unreal.load_asset(paths[0])
        for i, s in enumerate(sm.get_editor_property("static_materials")):
            sn = str(s.get_editor_property("material_slot_name")).lower()
            sm.set_material(i, mi_leaf if "lea" in sn else mi_bark)
        save(sm)

    build_terrain()
    build_props()

def build_terrain():
    paths = import_file(os.path.join(OUT, "SM_Terrain.obj"), ROOT + "/Meshes", "SM_Terrain", mesh_options(collision=True))
    sm = unreal.load_asset(paths[0])
    sm.set_material(0, unreal.load_asset(ROOT + "/Materials/M_TU_Terrain"))
    bs = sm.get_editor_property("body_setup")
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.EditorStaticMeshLibrary.remove_collisions(sm)   # drop the auto box, keep complex
    bs = sm.get_editor_property("body_setup")
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.EditorStaticMeshLibrary.set_allow_cpu_access(sm, True)   # TUTerrain builds collision from LOD0
    save(sm)
    b = sm.get_bounding_box()
    log("terrain bounds", b.min, b.max)

def build_props():
    mats = load_json("materials.json")

    # ---- simple prop materials
    wall_tex = import_texture(mats["Wall"]["tex"], ROOT + "/Textures")
    make_mi("MI_Wall", "M_TU_Masked", wall_tex, tuple(mats["Wall"]["color"][:3]) + (1,), 0.0, 0.8)
    oc = mats["OrangeLight"]["color"]
    make_mi("MI_OrangeLight", "M_TU_Lit", None, (oc[0], oc[1], oc[2], 1), 0.0, 0.4, emissive=(oc[0] * 3, oc[1] * 3, oc[2] * 3, 1))
    water_tex = import_texture(mats["Stylize Water"]["tex"], ROOT + "/Textures")
    make_mi("MI_Water", "M_TU_Lit", water_tex, (0.7, 0.9, 1.0, 1), 0.0, 0.05)
    make_mi("MI_Invisible", "M_TU_Glass", None, (1, 1, 1, 1), 0.0, 0.5, opacity=0.0)

# ------------------------------------------------------------------------------------------------ maps
def V(p): return unreal.Vector(p[0], p[1], p[2])
def Q(q): return unreal.Quat(q[0], q[1], q[2], q[3])

def xform(d, scale_mul=(1, 1, 1), absolute_scale=False):
    s = d["scale"]
    if absolute_scale:
        s = [abs(x) for x in s]
    return unreal.Transform(V(d["pos"]), Q(d["quat"]).rotator(), unreal.Vector(s[0] * scale_mul[0], s[1] * scale_mul[1], s[2] * scale_mul[2]))

EAS = None
def spawn(cls, d=None, label=None, transform=None):
    t = transform or (xform(d) if d else unreal.Transform())
    a = EAS.spawn_actor_from_class(cls, t.translation, t.rotation.rotator())
    a.set_actor_scale3d(t.scale3d)
    if label:
        a.set_actor_label(label)
    return a

def mesh_actor(mesh_path, d, label, material=None, collision=True, hidden=False, tags=()):
    a = spawn(unreal.StaticMeshActor, d, label)
    a.set_actor_scale3d(xform(d, absolute_scale=True).scale3d)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(mesh_path))
    if material:
        c.set_material(0, unreal.load_asset(material))
    if not collision:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if hidden:
        a.set_actor_hidden_in_game(True)
        c.set_editor_property("cast_shadow", False)
    if tags:
        a.set_editor_property("tags", [unreal.Name(t) for t in tags])
    return a

def new_map(path):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if EAL.does_asset_exist(path):
        # re-use the existing map: load it and clear all placed actors
        les.load_level(path)
        eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for a in eas.get_all_level_actors():
            if not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
                eas.destroy_actor(a)
        log("cleared level", path)
    else:
        ok = les.new_level(path)
        log("new level", path, ok)
    return les

def save_level(les, path):
    disk = os.path.join(PROJECT_CONTENT, path[len("/Game/"):].replace("/", os.sep) + ".umap")
    for i in range(12):
        before = os.path.getmtime(disk) if os.path.exists(disk) else 0
        les.save_current_level()
        if os.path.exists(disk) and os.path.getmtime(disk) != before:
            return True
        time.sleep(0.5 + 0.25 * i)
    log("LEVEL SAVE FAILED", path)
    return False

def set_game_mode(cls):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ws = world.get_world_settings()
    ws.set_editor_property("default_game_mode", cls)

def add_sky(sun_rot):
    sun = EAS.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), sun_rot)
    sun.set_actor_label("Sun")
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", 10.0)
    lc.set_editor_property("atmosphere_sun_light", True)
    lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    EAS.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = EAS.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 60000))
    sky.set_actor_label("SkyLight")
    sc = sky.get_component_by_class(unreal.SkyLightComponent)
    sc.set_editor_property("real_time_capture", True)
    sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    fog = EAS.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
    fog.set_actor_label("HeightFog")
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", 0.004)
    EAS.spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0)).set_actor_label("Clouds")
    pp = EAS.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("GlobalPostProcess")
    pp.set_editor_property("unbound", True)

def build_track():
    global EAS
    EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    scene = load_json("scene_easter.json")
    trees = load_json("trees.json")
    les = new_map(ROOT + "/Maps/Track_Easter")
    set_game_mode(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TURaceGameMode"))

    sun_rot = unreal.Rotator(roll=0, pitch=-50, yaw=30)
    # terrain
    t = spawn(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUTerrain"), None, "Terrain")
    t.set_editor_property("terrain_mesh", unreal.load_asset(ROOT + "/Meshes/SM_Terrain"))
    t.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(unreal.load_asset(ROOT + "/Meshes/SM_Terrain"))

    # forest
    forest = spawn(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUForest"), None, "Forest")
    def tlist(proto):
        return [xform(x) for x in scene["trees"] if x["proto"] == proto]
    def trunk(proto):
        return xform(trees[proto], scale_mul=(1, 1, 2))      # Unity cylinder is 2m tall, UE cylinder 1m
    forest.set_editor_property("tree_mesh_a", unreal.load_asset(ROOT + "/Meshes/SM_Tree9_2"))
    forest.set_editor_property("tree_mesh_b", unreal.load_asset(ROOT + "/Meshes/SM_Tree9_4"))
    forest.set_editor_property("trunk_a", trunk("Tree_2"))
    forest.set_editor_property("trunk_b", trunk("Tree_4"))
    forest.set_editor_property("trees_a", tlist("Tree_2"))
    forest.set_editor_property("trees_b", tlist("Tree_4"))
    forest.call_method("Rebuild")

    # walls (Unity cube prefab with Fence texture)
    for i, w in enumerate(scene["walls"]):
        mesh_actor("/Engine/BasicShapes/Cube", w, "Wall_%02d" % i, ROOT + "/Materials/MI_Wall")

    for o in scene["objects"]:
        name, path = o["name"], o["path"]
        if path == "Start/Cube (2)":
            mesh_actor("/Engine/BasicShapes/Cube", o, "Schranke_ZU", ROOT + "/Materials/MI_OrangeLight", tags=("SchrankeZU",))
        elif path == "Start/Cube (3)":
            mesh_actor("/Engine/BasicShapes/Cube", o, "Schranke_OFFEN", ROOT + "/Materials/MI_OrangeLight", tags=("SchrankeOFFEN",))
        elif path == "Start/Cube (1)":
            mesh_actor("/Engine/BasicShapes/Cube", o, "Start_Pillar", ROOT + "/Materials/MI_OrangeLight")
        elif name.startswith("Cube") and o.get("mesh") == "Cube" and not o.get("render", True):
            mesh_actor("/Engine/BasicShapes/Cube", o, "InvisibleWall_" + name.replace(" ", "").replace("(", "").replace(")", ""),
                       ROOT + "/Materials/MI_Invisible", hidden=True)
        elif name == "Ziel":
            mesh_actor("/Engine/BasicShapes/Sphere", o, "Ziel_Water", ROOT + "/Materials/MI_Water", collision=False)
        elif name in ("PreEndTrigger", "EndTrigger"):
            trg = spawn(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TURaceTrigger"), o, name)
            trg.set_actor_scale3d(xform(o, absolute_scale=True).scale3d)
            trg.set_editor_property("trigger_type", unreal.TUTriggerType.PRE_END if name == "PreEndTrigger" else unreal.TUTriggerType.END)
            trg.set_editor_property("start_active", bool(o["active"]))
        elif name == "Directional Light" and "light" in o:
            sun_rot = Q(o["quat"]).rotator()

    add_sky(sun_rot)

    # car: Unity prefab root + physics box centre offset (see TUVehiclePawn.cpp BoxCenter)
    car = scene["car"]
    q = Q(car["quat"])
    loc = V(car["pos"]) + q.rotate_vector(unreal.Vector(20, 0, 110)) + unreal.Vector(0, 0, 30)
    pawn = EAS.spawn_actor_from_class(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUVehiclePawn"), loc, q.rotator())
    pawn.set_actor_label("RallyCar")

    save_level(les, ROOT + "/Maps/Track_Easter")
    log("track saved")

def build_menu():
    global EAS
    EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    les = new_map(ROOT + "/Maps/StartScene")
    set_game_mode(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUMenuGameMode"))
    add_sky(unreal.Rotator(roll=0, pitch=-35, yaw=40))
    save_level(les, ROOT + "/Maps/StartScene")
    log("menu saved")

# ------------------------------------------------------------------------------------------------
try:
    if "assets" in STEPS:
        build_assets()
    if "terrain" in STEPS:
        build_terrain()
    if "maps" in STEPS:
        build_track()
        build_menu()
finally:
    with open(os.path.join(HERE, "ue_build.log"), "w") as f:
        f.write("\n".join(LOG))
