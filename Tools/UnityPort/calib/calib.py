import unreal, json
out = {}
def imp(path, dest, name, combine=True, absolute=True):
    t = unreal.AssetImportTask()
    t.filename = path; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = False
    o = unreal.FbxImportUI()
    o.import_mesh = True; o.import_as_skeletal = False; o.import_materials = False; o.import_textures = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    o.static_mesh_import_data.combine_meshes = combine
    o.static_mesh_import_data.set_editor_property("transform_vertex_to_absolute", absolute)
    t.options = o
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    return t.imported_object_paths
r = imp(r"C:\Users\fabio\Documents\Unreal Projects\TamischesUmmerfetzn\Tools\UnityPort\calib\axis.obj", "/Game/Calib", "axis")
for p in r:
    m = unreal.load_asset(p); b = m.get_bounding_box(); out[p] = [b.min.to_tuple(), b.max.to_tuple()]
r = imp(r"C:\Users\fabio\Documents\Unity\tamischesummfetznALL-master\tamischesummfetznALL-master\Assets\RCK 2.3\Models\Vahicles\RallyCar\RallyCar.FBX", "/Game/Calib/Car", "", combine=False)
for p in r:
    m = unreal.load_asset(p)
    if isinstance(m, unreal.StaticMesh):
        b = m.get_bounding_box(); out[p] = [b.min.to_tuple(), b.max.to_tuple()]
open(r"C:\Users\fabio\Documents\Unreal Projects\TamischesUmmerfetzn\Tools\UnityPort\calib\result.json","w").write(json.dumps(out, indent=1))
