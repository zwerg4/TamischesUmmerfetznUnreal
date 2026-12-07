import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/TU/Maps/Track_Easter")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for complex_ in (False, True):
    for (s, e) in (((22404, 44996, 5000), (22404, 44996, -5000)), ((50000, 50000, 9000), (50000, 50000, -5000))):
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(*s), unreal.Vector(*e), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, complex_, [], unreal.DrawDebugTrace.NONE, True)
        unreal.log("TUINSPECT complex=%s from z=%d hit=%s" % (complex_, s[2], hit.to_tuple()[:9] if hit else None))
sm = unreal.load_asset("/Game/TU/Meshes/SM_Terrain")
unreal.log("TUINSPECT nanite %s" % sm.get_editor_property("nanite_settings").get_editor_property("enabled"))
