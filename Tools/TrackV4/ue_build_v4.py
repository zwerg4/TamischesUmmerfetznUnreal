"""
Builds the version 4 track "Alpine Ring" inside Unreal from Tools/TrackV4/out (run gen_track.py first):
  UnrealEditor-Cmd.exe TamischesUmmerfetzn.uproject -run=pythonscript "-script=<abs>/ue_build_v4.py assets map"
      -userdir=C:/Users/<you>/AppData/Local/TUUserDir/
Steps: "assets" (textures, materials, grass, water) and "map" (/Game/TU/Maps/Track_Alpine).
"""
import json, os, sys, time, math
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
UNITY = r"C:\Users\fabio\Documents\Unity\tamischesummfetznALL-master\tamischesummfetznALL-master\Assets"
PROJECT_CONTENT = os.path.normpath(os.path.join(HERE, "..", "..", "Content"))
ROOT = "/Game/TU"
V4 = ROOT + "/V4"
STEPS = sys.argv[1:] if len(sys.argv) > 1 else ["assets", "map"]

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
LOG = []

def log(*a):
    s = " ".join(str(x) for x in a)
    LOG.append(s)
    unreal.log("TUV4 " + s)

def save(asset):
    path = asset.get_path_name().split(".")[0]
    disk = os.path.join(PROJECT_CONTENT, path[len("/Game/"):].replace("/", os.sep) + ".uasset")
    for i in range(10):
        before = os.path.getmtime(disk) if os.path.exists(disk) else 0
        if EAL.save_loaded_asset(asset, False) and os.path.exists(disk) and os.path.getmtime(disk) != before:
            return True
        time.sleep(0.3 + 0.3 * i)
    log("SAVE FAILED", path)
    return False

def import_file(path, dest, name, options=None):
    t = unreal.AssetImportTask()
    t.filename = path; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = False
    if options: t.options = options
    AT.import_asset_tasks([t])
    paths = list(t.imported_object_paths)
    if not paths: log("IMPORT FAILED", path)
    for p in paths:
        a = unreal.load_asset(p)
        if a: save(a)
    return paths

def tex(path, name, srgb=True, normal=False, linear_mask=False):
    full = V4 + "/Textures/" + name
    if EAL.does_asset_exist(full):
        return unreal.load_asset(full)
    p = path if os.path.isabs(path) else os.path.join(UNITY, path)
    paths = import_file(p, V4 + "/Textures", name)
    t = unreal.load_asset(paths[0])
    if normal:
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        t.set_editor_property("srgb", False)
    elif linear_mask:
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
        t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    else:
        t.set_editor_property("srgb", srgb)
    save(t)
    return t

def mesh_options(collision=False):
    o = unreal.FbxImportUI()
    o.import_mesh = True; o.import_as_skeletal = False; o.import_materials = False; o.import_textures = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = o.static_mesh_import_data
    d.combine_meshes = True
    d.set_editor_property("generate_lightmap_u_vs", False)
    d.set_editor_property("auto_generate_collision", collision)
    return o

# ------------------------------------------------------------------------------------------- material helpers
def new_material(name):
    full = V4 + "/Materials/" + name
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    return AT.create_asset(name, V4 + "/Materials", unreal.Material, unreal.MaterialFactoryNew())

def E(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e

def link(a, aout, b, bin_):
    if not MEL.connect_material_expressions(a, aout, b, bin_):
        log("LINK FAILED", a.get_name(), aout, "->", b.get_name(), bin_)

def wp_uv(m, wp_xy, tile_cm, x, y):
    d = E(m, unreal.MaterialExpressionDivide, x, y, const_b=tile_cm)
    link(wp_xy, "", d, "A")
    return d

def tsample(m, texture, uv, x, y, normal=False):
    s = E(m, unreal.MaterialExpressionTextureSample, x, y, texture=texture)
    if normal:
        s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    if uv is not None:
        link(uv, "", s, "UVs")
    return s

def lerp(m, a, aout, b, bout, alpha, alpha_out, x, y):
    l = E(m, unreal.MaterialExpressionLinearInterpolate, x, y)
    link(a, aout, l, "A"); link(b, bout, l, "B"); link(alpha, alpha_out, l, "Alpha")
    return l

def build_lit_normal_master():
    """Opaque PBR master with base/normal textures and UV tiling (road, shoulders, banner, rails)."""
    m = new_material("M_TU_LitNormal")
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    flat = unreal.load_asset("/Engine/EngineMaterials/DefaultNormal")
    uv = E(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    tiling = E(m, unreal.MaterialExpressionScalarParameter, -1200, 120, parameter_name="Tiling", default_value=1.0)
    uvm = E(m, unreal.MaterialExpressionMultiply, -1000, 40)
    link(uv, "", uvm, "A"); link(tiling, "", uvm, "B")
    base = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, -100, parameter_name="BaseTex", texture=white)
    link(uvm, "", base, "UVs")
    nrm = E(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, 250, parameter_name="NormalTex", texture=flat,
            sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(uvm, "", nrm, "UVs")
    tint = E(m, unreal.MaterialExpressionVectorParameter, -800, 100, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    mul = E(m, unreal.MaterialExpressionMultiply, -500, 0)
    link(base, "RGB", mul, "A"); link(tint, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    for i, (n, v, prop) in enumerate((("Roughness", 0.7, unreal.MaterialProperty.MP_ROUGHNESS), ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC))):
        s = E(m, unreal.MaterialExpressionScalarParameter, -500, 300 + i * 100, parameter_name=n, default_value=v)
        MEL.connect_material_property(s, "", prop)
    em = E(m, unreal.MaterialExpressionVectorParameter, -500, 520, parameter_name="Emissive", default_value=unreal.LinearColor(0, 0, 0, 1))
    MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m); save(m)
    return m

def mi(name, parent, base=None, normal=None, tint=(1, 1, 1, 1), rough=0.7, metal=0.0, tiling=1.0, emissive=None):
    full = V4 + "/Materials/" + name
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    inst = AT.create_asset(name, V4 + "/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(inst, parent)
    if base: MEL.set_material_instance_texture_parameter_value(inst, "BaseTex", base)
    if normal: MEL.set_material_instance_texture_parameter_value(inst, "NormalTex", normal)
    MEL.set_material_instance_vector_parameter_value(inst, "Tint", unreal.LinearColor(*tint))
    MEL.set_material_instance_scalar_parameter_value(inst, "Roughness", rough)
    MEL.set_material_instance_scalar_parameter_value(inst, "Metallic", metal)
    MEL.set_material_instance_scalar_parameter_value(inst, "Tiling", tiling)
    if emissive: MEL.set_material_instance_vector_parameter_value(inst, "Emissive", unreal.LinearColor(*emissive))
    save(inst)
    return inst

def build_landscape_material(info, grass_type):
    m = new_material("M_TU_AlpineLandscape")
    size_cm = (info["landscape"]["size_verts"] - 1) * info["landscape"]["scale_xy"]
    T = dict(
        grassA=tex(r"Textures\Grass001.jpg", "T_GrassA"),
        grassB=tex(r"Textures\Ground textures pack\Grass 05\diffuse.tga", "T_GrassB"),
        dirt=tex(r"Textures\Ground textures pack\Ground 01\diffuse.tga", "T_Dirt"),
        rock=tex(r"Textures\Rock001.jpg", "T_Rock"),
        rockN=tex(r"Textures\Rock0_n.jpg", "T_Rock_N", normal=True),
        sand=tex(r"Textures\Ground textures pack\Dry ground\diffuse.tga", "T_Sand"),
        masks=tex(os.path.join(OUT, "T_TerrainMasks.png"), "T_TerrainMasks", linear_mask=True),
    )
    wp = E(m, unreal.MaterialExpressionWorldPosition, -3000, 0)
    xy = E(m, unreal.MaterialExpressionComponentMask, -2800, 0, r=True, g=True, b=False, a=False)
    z = E(m, unreal.MaterialExpressionComponentMask, -2800, 600, r=False, g=False, b=True, a=False)
    link(wp, "", xy, ""); link(wp, "", z, "")
    nws = E(m, unreal.MaterialExpressionVertexNormalWS, -3000, 800)
    nz = E(m, unreal.MaterialExpressionComponentMask, -2800, 800, r=False, g=False, b=True, a=False)
    link(nws, "", nz, "")

    masks = tsample(m, T["masks"], wp_uv(m, xy, size_cm, -2500, -400), -2200, -400)
    masks.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    gA = tsample(m, T["grassA"], wp_uv(m, xy, 350.0, -2500, 0), -2200, 0)
    gB = tsample(m, T["grassB"], wp_uv(m, xy, 700.0, -2500, 200), -2200, 200)
    dirt = tsample(m, T["dirt"], wp_uv(m, xy, 450.0, -2500, 400), -2200, 400)
    rock_uv = wp_uv(m, xy, 1400.0, -2500, 600)
    rock_top = tsample(m, T["rock"], rock_uv, -2200, 600)
    rockN = tsample(m, T["rockN"], rock_uv, -2200, 800, normal=True)
    # triplanar rock for steep faces (no stretching on cliffs / embankments)
    wx = E(m, unreal.MaterialExpressionComponentMask, -2800, 2000, r=True, g=False, b=False, a=False)
    wy = E(m, unreal.MaterialExpressionComponentMask, -2800, 2100, r=False, g=True, b=False, a=False)
    link(wp, "", wx, ""); link(wp, "", wy, "")
    xz = E(m, unreal.MaterialExpressionAppendVector, -2650, 2000); link(wx, "", xz, "A"); link(z, "", xz, "B")
    yz = E(m, unreal.MaterialExpressionAppendVector, -2650, 2100); link(wy, "", yz, "A"); link(z, "", yz, "B")
    r_xz = tsample(m, T["rock"], wp_uv(m, xz, 1400.0, -2500, 2000), -2200, 2000)
    r_yz = tsample(m, T["rock"], wp_uv(m, yz, 1400.0, -2500, 2100), -2200, 2100)
    nx = E(m, unreal.MaterialExpressionComponentMask, -2800, 2200, r=True, g=False, b=False, a=False)
    ny = E(m, unreal.MaterialExpressionComponentMask, -2800, 2300, r=False, g=True, b=False, a=False)
    link(nws, "", nx, ""); link(nws, "", ny, "")
    ax = E(m, unreal.MaterialExpressionAbs, -2650, 2200); link(nx, "", ax, "")
    ay = E(m, unreal.MaterialExpressionAbs, -2650, 2300); link(ny, "", ay, "")
    sxy = E(m, unreal.MaterialExpressionAdd, -2500, 2250, const_b=0.0001); link(ax, "", sxy, "A")
    sxy2 = E(m, unreal.MaterialExpressionAdd, -2400, 2250); link(sxy, "", sxy2, "A"); link(ay, "", sxy2, "B")
    side_a = E(m, unreal.MaterialExpressionDivide, -2300, 2250); link(ay, "", side_a, "A"); link(sxy2, "", side_a, "B")
    side = lerp(m, r_yz, "RGB", r_xz, "RGB", side_a, "", -1900, 2100)
    top_w = E(m, unreal.MaterialExpressionSubtract, -2650, 2400, const_b=0.55); link(nz, "", top_w, "A")
    top_m = E(m, unreal.MaterialExpressionMultiply, -2500, 2400, const_b=3.0); link(top_w, "", top_m, "A")
    top_s = E(m, unreal.MaterialExpressionSaturate, -2350, 2400); link(top_m, "", top_s, "")
    rock = lerp(m, side, "", rock_top, "RGB", top_s, "", -1700, 2100)
    sand = tsample(m, T["sand"], wp_uv(m, xy, 600.0, -2500, 1000), -2200, 1000)

    # macro variation so the grass does not tile visibly
    macro = tsample(m, T["grassB"], wp_uv(m, xy, 9000.0, -2500, -700), -2200, -700)
    macro_m = E(m, unreal.MaterialExpressionMultiply, -1900, -700, const_b=1.6)
    link(macro, "G", macro_m, "A")

    grass = lerp(m, gA, "RGB", gB, "RGB", masks, "G", -1800, 0)
    grass_v = E(m, unreal.MaterialExpressionMultiply, -1600, 0)
    link(grass, "", grass_v, "A"); link(macro_m, "", grass_v, "B")

    # slope -> rock, altitude -> snow
    rock_w = E(m, unreal.MaterialExpressionMultiply, -2500, 1300, const_b=-7.0)
    nz_off = E(m, unreal.MaterialExpressionSubtract, -2650, 1300, const_b=0.86)
    link(nz, "", nz_off, "A"); link(nz_off, "", rock_w, "A")
    rock_ws = E(m, unreal.MaterialExpressionSaturate, -2350, 1300)
    link(rock_w, "", rock_ws, "")
    snow_h = E(m, unreal.MaterialExpressionSubtract, -2650, 1500, const_b=13000.0)
    link(z, "", snow_h, "A")
    snow_hm = E(m, unreal.MaterialExpressionMultiply, -2500, 1500, const_b=1.0 / 3500.0)
    link(snow_h, "", snow_hm, "A")
    snow_hs = E(m, unreal.MaterialExpressionSaturate, -2350, 1500)
    link(snow_hm, "", snow_hs, "")
    snow_flat = E(m, unreal.MaterialExpressionSubtract, -2650, 1700, const_b=0.6)
    link(nz, "", snow_flat, "A")
    snow_fm = E(m, unreal.MaterialExpressionMultiply, -2500, 1700, const_b=4.0)
    link(snow_flat, "", snow_fm, "A")
    snow_fs = E(m, unreal.MaterialExpressionSaturate, -2350, 1700)
    link(snow_fm, "", snow_fs, "")
    snow_w = E(m, unreal.MaterialExpressionMultiply, -2200, 1600)
    link(snow_hs, "", snow_w, "A"); link(snow_fs, "", snow_w, "B")

    forest_floor = E(m, unreal.MaterialExpressionMultiply, -1600, 250, const_b=0.45)
    link(masks, "B", forest_floor, "A")
    c1 = lerp(m, grass_v, "", dirt, "RGB", forest_floor, "", -1400, 0)
    c2 = lerp(m, c1, "", dirt, "RGB", masks, "R", -1200, 0)
    c3 = lerp(m, c2, "", sand, "RGB", masks, "A", -1000, 0)
    c4 = lerp(m, c3, "", rock, "", rock_ws, "", -800, 0)
    snow_col = E(m, unreal.MaterialExpressionConstant3Vector, -1000, 300, constant=unreal.LinearColor(0.86, 0.9, 0.95, 1))
    c5 = lerp(m, c4, "", snow_col, "", snow_w, "", -600, 0)
    MEL.connect_material_property(c5, "", unreal.MaterialProperty.MP_BASE_COLOR)

    flat_n = E(m, unreal.MaterialExpressionConstant3Vector, -1000, 500, constant=unreal.LinearColor(0, 0, 1, 1))
    nrm = lerp(m, flat_n, "", rockN, "RGB", rock_ws, "", -600, 500)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    rough_snow = E(m, unreal.MaterialExpressionConstant, -800, 700, r=0.92)
    MEL.connect_material_property(rough_snow, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # grass foliage only on meadows (not on road dirt, sand, rock or snow)
    if grass_type:
        inv = []
        for i, (src, out) in enumerate(((masks, "R"), (masks, "A"), (rock_ws, ""), (snow_w, ""))):
            om = E(m, unreal.MaterialExpressionOneMinus, -1200, 1100 + i * 100)
            link(src, out, om, "")
            inv.append(om)
        w = inv[0]
        for i, o in enumerate(inv[1:]):
            mm = E(m, unreal.MaterialExpressionMultiply, -1000, 1100 + i * 100)
            link(w, "", mm, "A"); link(o, "", mm, "B")
            w = mm
        go = E(m, unreal.MaterialExpressionLandscapeGrassOutput, -700, 1200)
        gi = unreal.GrassInput()
        gi.set_editor_property("name", "Meadow")
        gi.set_editor_property("grass_type", grass_type)
        go.set_editor_property("grass_types", [gi])
        link(w, "", go, "Meadow")
    MEL.recompile_material(m); save(m)
    return m

def build_grass():
    # Unity "Stylized Grass" clump mesh + opacity texture as a landscape grass type
    col = tex(r"Textures\Stylized Grass\Textures\GrassDetail.TGA", "T_GrassBlade")
    opa = tex(r"Textures\Stylized Grass\Textures\GrassOpacity.TGA", "T_GrassBladeOpacity", srgb=False)
    m = new_material("M_TU_GrassBlade")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)
    # Unity's GrassDetail is a channel mask, so colour the blades with a root->tip gradient instead
    o = E(m, unreal.MaterialExpressionTextureSample, -600, 300, texture=opa)
    uv = E(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    v = E(m, unreal.MaterialExpressionComponentMask, -750, 0, r=False, g=True, b=False, a=False)
    link(uv, "", v, "")
    tip = E(m, unreal.MaterialExpressionConstant3Vector, -600, -150, constant=unreal.LinearColor(0.30, 0.42, 0.10, 1))
    root = E(m, unreal.MaterialExpressionConstant3Vector, -600, -50, constant=unreal.LinearColor(0.05, 0.11, 0.025, 1))
    mul = lerp(m, tip, "", root, "", v, "", -300, 0)
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(o, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    r = E(m, unreal.MaterialExpressionConstant, -300, 300, r=0.8)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m); save(m)

    paths = import_file(os.path.join(UNITY, r"Textures\Stylized Grass\Mesh\Grass.FBX"), V4 + "/Meshes", "SM_GrassClump", mesh_options())
    sm = unreal.load_asset(paths[0])
    for i in range(len(sm.get_editor_property("static_materials"))):
        sm.set_material(i, m)
    save(sm)
    b = sm.get_bounding_box()
    height = b.max.z - b.min.z
    log("grass clump bounds", b.min, b.max)
    width = max(b.max.x - b.min.x, b.max.y - b.min.y, 1.0)
    sxy = 90.0 / width                  # ~0.9 m wide tufts
    sz = 40.0 / max(height, 1.0)        # ~40 cm tall (must stay below the road surface, which is 70 cm above the terrain)

    full = V4 + "/LGT_Meadow"
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    factory = unreal.LandscapeGrassTypeFactory() if hasattr(unreal, "LandscapeGrassTypeFactory") else None
    lgt = AT.create_asset("LGT_Meadow", V4, unreal.LandscapeGrassType, factory)
    if lgt is None:
        log("could not create LandscapeGrassType")
        return None
    v = unreal.GrassVariety()
    v.set_editor_property("grass_mesh", sm)
    v.set_editor_property("grass_density", unreal.PerPlatformFloat(default=160.0))
    v.set_editor_property("start_cull_distance", unreal.PerPlatformInt(default=4500))
    v.set_editor_property("end_cull_distance", unreal.PerPlatformInt(default=7000))
    v.set_editor_property("scaling", unreal.GrassScaling.FREE)
    v.set_editor_property("scale_x", unreal.FloatInterval(sxy * 0.7, sxy * 1.2))
    v.set_editor_property("scale_y", unreal.FloatInterval(sxy * 0.7, sxy * 1.2))
    v.set_editor_property("scale_z", unreal.FloatInterval(sz * 0.75, sz * 1.25))
    v.set_editor_property("random_rotation", True)
    v.set_editor_property("align_to_surface", True)
    v.set_editor_property("cast_dynamic_shadow", False)
    lgt.set_editor_property("grass_varieties", [v])
    save(lgt)
    return lgt

def build_water():
    m = new_material("M_TU_Water")
    n = tex(r"Stylize Water Texture\Textures\Vol_36_5_Normal.png", "T_WaterNormal", normal=True)
    uv = E(m, unreal.MaterialExpressionTextureCoordinate, -1000, 0, u_tiling=30.0, v_tiling=30.0)
    p1 = E(m, unreal.MaterialExpressionPanner, -800, 0, speed_x=0.012, speed_y=0.006)
    p2 = E(m, unreal.MaterialExpressionPanner, -800, 200, speed_x=-0.008, speed_y=0.01)
    link(uv, "", p1, "Coordinate"); link(uv, "", p2, "Coordinate")
    s1 = tsample(m, n, p1, -600, 0, normal=True)
    s2 = tsample(m, n, p2, -600, 200, normal=True)
    add = E(m, unreal.MaterialExpressionAdd, -350, 100)
    link(s1, "RGB", add, "A"); link(s2, "RGB", add, "B")
    flat = E(m, unreal.MaterialExpressionConstant3Vector, -350, 300, constant=unreal.LinearColor(0, 0, 1, 1))
    soft = E(m, unreal.MaterialExpressionLinearInterpolate, -200, 150, const_alpha=0.4)
    link(flat, "", soft, "A"); link(add, "", soft, "B")
    MEL.connect_material_property(soft, "", unreal.MaterialProperty.MP_NORMAL)
    base = E(m, unreal.MaterialExpressionConstant3Vector, -350, -150, constant=unreal.LinearColor(0.015, 0.06, 0.07, 1))
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = E(m, unreal.MaterialExpressionConstant, -200, 400, r=0.04)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m); save(m)
    return m

def build_assets():
    info = json.load(open(os.path.join(OUT, "track.json")))
    master = build_lit_normal_master()
    road = tex(os.path.join(OUT, "T_Road.png"), "T_Road")
    road_n = tex(os.path.join(OUT, "T_Road_N.png"), "T_Road_N", normal=True)
    mi("MI_Road", master, road, road_n, (0.95, 0.95, 0.95, 1), rough=0.75)
    mi("MI_Kerb", master, tex(os.path.join(OUT, "T_Kerb.png"), "T_Kerb"), None, (1, 1, 1, 1), rough=0.55)
    gravel = tex(r"Textures\Ground textures pack\Ground & rocks 01\diffuse.tga", "T_Gravel")
    gravel_n = tex(r"Textures\Ground textures pack\Ground & rocks 01\normal.tga", "T_Gravel_N", normal=True)
    mi("MI_Shoulder", master, gravel, gravel_n, (0.85, 0.82, 0.78, 1), rough=0.95)
    mi("MI_Rail", master, None, None, (0.62, 0.64, 0.68, 1), rough=0.3, metal=0.9)
    mi("MI_StartLine", master, tex(os.path.join(OUT, "T_StartLine.png"), "T_StartLine"), None, (1, 1, 1, 1), rough=0.6)
    mi("MI_Banner", master, tex(os.path.join(OUT, "T_Banner.png"), "T_Banner"), None, (1, 1, 1, 1), rough=0.5, emissive=(0.05, 0.05, 0.08, 1))
    mi("MI_Gantry", master, None, None, (0.08, 0.09, 0.12, 1), rough=0.4, metal=0.6)
    mi("MI_Barrier", master, None, None, (0.75, 0.2, 0.06, 1), rough=0.4, emissive=(1.5, 0.35, 0.1, 1))
    build_water()
    lgt = build_grass()
    build_landscape_material(info, lgt)
    # trees are drawn as hierarchical instances -> their materials need the ISM usage flag
    for n in ("SM_Tree9_2", "SM_Tree9_4"):
        sm = unreal.load_asset(ROOT + "/Meshes/" + n)
        ns = sm.get_editor_property("nanite_settings")
        if ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            sm.set_editor_property("nanite_settings", ns)
            save(sm)
    for p in (ROOT + "/Materials/M_TU_Masked", ROOT + "/Materials/M_TU_Lit", V4 + "/Materials/M_TU_GrassBlade"):
        m = unreal.load_asset(p)
        m.set_editor_property("used_with_instanced_static_meshes", True)
        MEL.recompile_material(m)
        save(m)
    log("assets done")

# ------------------------------------------------------------------------------------------- map
def save_level(les, path):
    disk = os.path.join(PROJECT_CONTENT, path[len("/Game/"):].replace("/", os.sep) + ".umap")
    for i in range(10):
        before = os.path.getmtime(disk) if os.path.exists(disk) else 0
        les.save_current_level()
        if os.path.exists(disk) and os.path.getmtime(disk) != before:
            return True
        time.sleep(0.5 + 0.3 * i)
    log("LEVEL SAVE FAILED", path)

def build_map():
    info = json.load(open(os.path.join(OUT, "track.json")))
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = ROOT + "/Maps/Track_Alpine"
    if EAL.does_asset_exist(path):
        les.load_level(path)
        for a in eas.get_all_level_actors():
            if not isinstance(a, (unreal.WorldSettings, unreal.Brush)):
                eas.destroy_actor(a)
    else:
        les.new_level(path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.load_class(None, "/Script/TamischesUmmerfetzn.TURaceGameMode"))

    def L(n): return unreal.load_asset(V4 + "/Materials/" + n)

    # ---- landscape (native)
    ls = info["landscape"]
    land = unreal.TUEditorTools.create_landscape_from_raw(world, os.path.join(OUT, "heightmap.r16"), ls["components"], ls["sections"], ls["quads"],
                                                          unreal.Vector(0, 0, 0), unreal.Vector(ls["scale_xy"], ls["scale_xy"], ls["scale_z"]),
                                                          L("M_TU_AlpineLandscape"))
    log("landscape", land)

    # ---- road
    road = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TURoadSpline"), unreal.Vector(0, 0, 0))
    road.set_actor_label("AlpineRing_Road")
    road.set_editor_property("track_points", [unreal.Vector(*p) for p in info["points"]])
    road.set_editor_property("road_material", L("MI_Road"))
    road.set_editor_property("kerb_material", L("MI_Kerb"))
    road.set_editor_property("shoulder_material", L("MI_Shoulder"))
    road.set_editor_property("rail_material", L("MI_Rail"))
    road.set_editor_property("start_line_material", L("MI_StartLine"))
    road.set_editor_property("laps", 2)
    road.set_editor_property("track_key", "trackAlpine")
    road.call_method("ResetSplineFromTrackPoints")

    # ---- start gantry + barrier at the start/finish line
    p0, p1 = info["points"][0], info["points"][1]
    yaw = math.degrees(math.atan2(p1[1] - p0[1], p1[0] - p0[0]))
    fwd = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
    right = unreal.Vector(-fwd.y, fwd.x, 0)
    base = unreal.Vector(*p0)
    def box(label, center, scale, mat, tags=(), collision=True):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, center, unreal.Rotator(roll=0, pitch=0, yaw=yaw))
        a.set_actor_label(label)
        a.set_actor_scale3d(unreal.Vector(*scale))
        c = a.static_mesh_component
        c.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        c.set_material(0, mat)
        if not collision: c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if tags: a.set_editor_property("tags", [unreal.Name(t) for t in tags])
        return a
    half = 1300 / 2 + 110 + 380 + 60
    for side in (-1, 1):
        box("Gantry_Pillar", base + right * (side * half) + unreal.Vector(0, 0, 400), (0.6, 0.6, 8.0), L("MI_Gantry"))
    box("Gantry_Banner", base + unreal.Vector(0, 0, 760), (0.4, half * 2 / 100.0, 1.5), L("MI_Banner"), collision=False)
    # Unity "Schranke": closed barrier pole that opens on GO
    box("Schranke_ZU", base + fwd * 600 + unreal.Vector(0, 0, 70), (0.35, 13.0, 0.35), L("MI_Barrier"), tags=("SchrankeZU",))
    box("Schranke_OFFEN", base + fwd * 600 + right * (-650) + unreal.Vector(0, 0, 700), (0.35, 0.35, 13.0), L("MI_Barrier"), tags=("SchrankeOFFEN",))

    # ---- lake
    lake = info["lake"]
    water = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(lake["x"] * 100, lake["y"] * 100, lake["z"] * 100))
    water.set_actor_label("Lake")
    water.set_actor_scale3d(unreal.Vector(lake["rx"] * 2.6, lake["ry"] * 2.6, 1))
    water.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    water.static_mesh_component.set_material(0, L("M_TU_Water"))
    water.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

    # ---- forest
    forest = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUForest"), unreal.Vector(0, 0, 0))
    forest.set_actor_label("Forest")
    def tr(t):
        return unreal.Transform(unreal.Vector(t["x"], t["y"], t["z"]), unreal.Rotator(roll=0, pitch=0, yaw=t["yaw"]), unreal.Vector(t["s"], t["s"], t["s"]))
    forest.set_editor_property("tree_mesh_a", unreal.load_asset(ROOT + "/Meshes/SM_Tree9_2"))
    forest.set_editor_property("tree_mesh_b", unreal.load_asset(ROOT + "/Meshes/SM_Tree9_4"))
    trunk = unreal.Transform(unreal.Vector(-60, -40, 570), unreal.Rotator(0, 0, 0), unreal.Vector(1.3, 1.3, 12.0))
    forest.set_editor_property("trunk_a", trunk)
    forest.set_editor_property("trunk_b", trunk)
    forest.set_editor_property("trees_a", [tr(t) for t in info["trees"] if t["t"] == 0])
    forest.set_editor_property("trees_b", [tr(t) for t in info["trees"] if t["t"] == 1])
    forest.call_method("Rebuild")

    # ---- sky & light: late afternoon sun
    sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 60000), unreal.Rotator(roll=0, pitch=-24, yaw=125))
    sun.set_actor_label("Sun")
    lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
    lc.set_editor_property("intensity", 9.0)
    lc.set_editor_property("atmosphere_sun_light", True)
    lc.set_editor_property("light_color", unreal.Color(255, 236, 214, 255))
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 60000))
    sky.set_actor_label("SkyLight")
    sky.get_component_by_class(unreal.SkyLightComponent).set_editor_property("real_time_capture", True)
    fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(100000, 100000, 0))
    fog.set_actor_label("HeightFog")
    fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    fc.set_editor_property("fog_density", 0.0035)
    fc.set_editor_property("fog_height_falloff", 0.08)
    eas.spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0)).set_actor_label("Clouds")
    pp = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    pp.set_actor_label("GlobalPostProcess")
    pp.set_editor_property("unbound", True)
    s = pp.get_editor_property("settings")
    s.set_editor_property("override_motion_blur_amount", True); s.set_editor_property("motion_blur_amount", 0.25)
    s.set_editor_property("override_vignette_intensity", True); s.set_editor_property("vignette_intensity", 0.3)
    pp.set_editor_property("settings", s)

    # ---- player car (v4 sports car) on the grid
    st = info["start"]
    car = eas.spawn_actor_from_class(unreal.load_class(None, "/Script/TamischesUmmerfetzn.TUSportsCar"),
                                     unreal.Vector(st["x"], st["y"], st["z"] + 80), unreal.Rotator(roll=0, pitch=0, yaw=st["yaw"]))
    car.set_actor_label("PlayerCar")

    save_level(les, path)
    log("map saved", path)

try:
    if "assets" in STEPS:
        build_assets()
    if "map" in STEPS:
        build_map()
finally:
    open(os.path.join(HERE, "ue_build_v4.log"), "w").write("\n".join(LOG))
