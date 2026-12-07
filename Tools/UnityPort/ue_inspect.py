import unreal, collections
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/TU/Maps/Track_Easter")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
acts = eas.get_all_level_actors()
c = collections.Counter(a.get_class().get_name() for a in acts)
unreal.log("TUINSPECT classes %s" % dict(c))
for a in acts:
    n = a.get_actor_label()
    if n in ("Terrain", "RallyCar", "Forest", "Schranke_ZU", "PreEndTrigger", "Wall_00", "Sun"):
        unreal.log("TUINSPECT %s %s %s %s" % (n, a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d()))
        if isinstance(a, unreal.StaticMeshActor):
            unreal.log("TUINSPECT   mesh %s" % a.static_mesh_component.static_mesh)
sm = unreal.load_asset("/Game/TU/Meshes/SM_Terrain")
bs = sm.get_editor_property("body_setup")
unreal.log("TUINSPECT terrain trace flag %s" % bs.get_editor_property("collision_trace_flag"))
unreal.log("TUINSPECT terrain tris %s" % sm.get_num_triangles(0))
