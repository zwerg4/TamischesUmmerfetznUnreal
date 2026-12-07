import unreal
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
sm = unreal.load_asset("/Game/TU/Meshes/SM_Terrain")
try:
    unreal.log("TUINSPECT section collision %s" % sms.is_section_collision_enabled(sm, 0, 0))
except Exception as e:
    unreal.log("TUINSPECT err %s" % e)
unreal.log("TUINSPECT num sections %s" % sm.get_num_sections(0))
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/TU/Maps/Track_Easter")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ("Terrain", "Wall_00"):
        c = a.static_mesh_component
        unreal.log("TUINSPECT %s profile=%s enabled=%s mobility=%s" % (a.get_actor_label(), c.get_collision_profile_name(), c.get_collision_enabled(), c.mobility))
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(16743, 46792, 5000), unreal.Vector(16743, 46792, -5000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
unreal.log("TUINSPECT wall trace %s" % (hit.to_tuple()[4] if hit else None))
