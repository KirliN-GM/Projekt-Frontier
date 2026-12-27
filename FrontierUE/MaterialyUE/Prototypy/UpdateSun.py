from pathlib import Path
import unreal as u
edit=u.EditorLoadingAndSavingUtils
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))
for name, main, fill in [('RedArsenal','Arsenal_Key','Arsenal_Fill'),('MapOne','Frontier_Cold','Frontier_Fill')]:
    world=edit.load_map(str(root/'Maps'/(name+'.umap')))
    assert world
    suns={a.get_actor_label(): a.get_component_by_class(u.DirectionalLightComponent) for a in u.GameplayStatics.get_all_actors_of_class(world, u.DirectionalLight)}
    assert set(suns)=={main,fill}
    if suns[main].get_editor_property('forward_shading_priority')!=1:
        assert not u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'CheckOnly')
        suns[main].set_editor_property('forward_shading_priority',1)
        assert edit.save_map(world,'/Game/Maps/'+name)
    assert suns[main].get_editor_property('forward_shading_priority') > suns[fill].get_editor_property('forward_shading_priority')
    u.log('FRONTIER_PRIORITY OK '+name)
