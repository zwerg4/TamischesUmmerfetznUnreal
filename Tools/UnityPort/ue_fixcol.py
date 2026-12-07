import unreal
L = unreal.EditorStaticMeshLibrary
for path in ["/Game/TU/Meshes/SM_Terrain"]:
    sm = unreal.load_asset(path)
    try:
        unreal.log("TUFIX before section collision %s" % L.is_section_collision_enabled(sm, 0, 0))
    except Exception as e:
        unreal.log("TUFIX err %s" % e)
    L.set_allow_cpu_access(sm, True)
    try:
        L.enable_section_collision(sm, True, 0, 0)
    except Exception as e:
        unreal.log("TUFIX err2 %s" % e)
    L.remove_collisions(sm)
    bs = sm.get_editor_property("body_setup")
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    sm.modify()
    unreal.log("TUFIX after section collision %s" % L.is_section_collision_enabled(sm, 0, 0))
    unreal.EditorAssetLibrary.save_loaded_asset(sm, False)
