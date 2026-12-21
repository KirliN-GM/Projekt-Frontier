"""Build the Red Arsenal level in the editor. Only replaces the tagged generated level."""
from pathlib import Path
from collections import defaultdict
import json
import unreal as ue

ROOT = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
CONTENT = ROOT / "Content"
LEVEL = '/Game/Maps/RedArsenal'
MATERIALS = '/Game/Frontier/Surfaces'
STAMP = 'FrontierGeneratedArsenal'
LIB = ue.EditorAssetLibrary
ML = ue.MaterialEditingLibrary
EDIT = ue.EditorLoadingAndSavingUtils
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
SUB = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
BASE = ue.load_asset('/Engine/BasicShapes/BasicShapeMaterial')
SHAPES = {name: ue.load_asset('/Engine/BasicShapes/'+name) for name in ('Cube','Cylinder')}


def cm(xyz):
    x, y, z = xyz
    return ue.Vector(z * 100, x * 100, y * 100)


def pose(item):
    w, h, d = item['s']
    rotation = ue.Rotator(roll=0, pitch=item['pitch'], yaw=item['yaw'])
    return ue.Transform(location=cm(item['p']), rotation=rotation, scale=ue.Vector(d,w,h))


def channel(n):
    v = n / 255
    return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4


def finish(code, luminous):
    name = 'MI_' + ('Light_' if luminous else 'Metal_') + code
    path = MATERIALS + '/' + name
    if LIB.does_asset_exist(path):
        material = LIB.load_asset(path)
        if not isinstance(material,ue.MaterialInstanceConstant) or LIB.get_metadata_tag(material, STAMP) != '1':
            raise RuntimeError(f'Protected existing asset {path}')
        return material
    material = TOOLS.create_asset(name, MATERIALS, ue.MaterialInstanceConstant,
                                  ue.MaterialInstanceConstantFactoryNew())
    ML.set_material_instance_parent(material, BASE if not luminous else light_base())
    color = ue.LinearColor(*(channel(n) for n in bytes.fromhex(code)), 1.0)
    if not ML.set_material_instance_vector_parameter_value(material, 'Color', color):
        raise RuntimeError('No material parameter Color')
    ML.update_material_instance(material)
    LIB.set_metadata_tag(material, STAMP, '1')
    if not LIB.save_loaded_asset(material, False):
        raise RuntimeError(f'Failed to save {path}')
    return material


def light_base():
    name = 'M_Signal'
    path = MATERIALS + '/' + name
    if LIB.does_asset_exist(path):
        mat = LIB.load_asset(path)
        if not isinstance(mat,ue.Material) or LIB.get_metadata_tag(mat, STAMP) != '1':
            raise RuntimeError('Unrecognized signal material')
        return mat
    mat = TOOLS.create_asset(name, MATERIALS, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    mat.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
    tint = ML.create_material_expression(mat, ue.MaterialExpressionVectorParameter, -480, 0)
    tint.set_editor_property('parameter_name', 'Color')
    gain = ML.create_material_expression(mat, ue.MaterialExpressionMultiply, -240, 0)
    gain.set_editor_property('const_b', 3.0)
    assert ML.connect_material_expressions(tint, '', gain, 'A')
    assert ML.connect_material_property(gain, '', ue.MaterialProperty.MP_EMISSIVE_COLOR)
    # Save the graph. The renderer compiles it on first use.
    LIB.set_metadata_tag(mat, STAMP, '1')
    assert LIB.save_loaded_asset(mat,False)
    return mat


def spawn(cls, label, position=ue.Vector(), rotation=ue.Rotator()):
    actor = ACTORS.spawn_actor_from_class(cls, position, rotation)
    if not actor:
        raise RuntimeError(f'Failed to spawn {label}')
    actor.set_actor_label(label)
    return actor


def make_group(index, key, transforms):
    sector, shape, code, solid, style = key
    label = f'S{sector:02d}_{style}_{shape}_{code}_{index}'
    actor = spawn(ue.Actor, label)
    handles = SUB.k2_gather_subobject_data_for_instance(actor)
    params = ue.AddNewSubobjectParams(parent_handle=handles[0],new_class=ue.InstancedStaticMeshComponent)
    handle, fail = SUB.add_new_subobject(params=params)
    component = actor.get_component_by_class(ue.InstancedStaticMeshComponent)
    if not component:
        raise RuntimeError(f'Failed to add ISM {fail}')
    component.set_mobility(ue.ComponentMobility.STATIC)
    component.set_static_mesh(SHAPES[shape])
    component.set_collision_profile_name('BlockAll' if solid else 'NoCollision')
    component.set_editor_property('generate_overlap_events', False)
    component.set_cast_shadow(style not in ('hull','lamp','paint'))
    if style == 'hull':
        component.set_hidden_in_game(True)
        component.set_visibility(False)
    else:
        component.set_material(0,finish(code,style == 'lamp'))
    component.add_instances(transforms, False, True, False)
    if component.get_instance_count() != len(transforms):
        raise RuntimeError(f'Incorrect instance count in {label}')
    actor.set_folder_path(f'Arsenal/S{sector:02d}')


def main():
    data = json.loads((CONTENT / 'FrontierData/Arsenal.json').read_text(encoding='utf-8'))
    if (CONTENT / 'Maps/RedArsenal.umap').exists():
        EDIT.load_map(str(CONTENT / 'Maps/RedArsenal.umap'))
        if not any(STAMP in map(str, a.get_editor_property('tags')) for a in ACTORS.get_all_level_actors()):
            raise RuntimeError('Not a generated level. Refusing replacement.')
        if '-FrontierRebuild' not in ue.SystemLibrary.get_command_line():
            raise RuntimeError('Level exists. Use -FrontierRebuild to replace generated map.')
    world = EDIT.new_blank_map(False)
    player = spawn(ue.PlayerStart, 'Frontier_Landing', cm(data['spawn']) + ue.Vector(0,0,100))
    player.set_editor_property('tags',[STAMP])
    groups = defaultdict(list)
    for item in data['boxes']:
        style = item['kind'] if item['kind'] in ('lamp','hull','paint') else 'structure'
        sector = max(1,min(12,int(item['p'][2]//50)+1))
        shape = 'Cylinder' if item.get('shape') == 'cylinder' else 'Cube'
        groups[sector,shape,item['color'],item['solid'],style].append(pose(item))
    for index,(key,transforms) in enumerate(sorted(groups.items())):
        make_group(index,key,transforms)
    # A cold key and a softer warm fill keep both walkways readable without baked light.
    for name,pitch,yaw,power,tint,shadows in [
        ('Arsenal_Key',-63,-31,1.68,(209,229,255),True),
        ('Arsenal_Fill',-28,148,.88,(255,208,162),False)
    ]:
        sun = spawn(ue.DirectionalLight, name, ue.Vector(500,0,1200),
                    ue.Rotator(roll=0,pitch=pitch,yaw=yaw))
        light = sun.get_component_by_class(ue.DirectionalLightComponent)
        light.set_mobility(ue.ComponentMobility.MOVABLE)
        light.set_intensity(power)
        light.set_editor_property('forward_shading_priority', 1 if name == 'Arsenal_Key' else 0)
        light.set_light_color(ue.LinearColor(*(channel(n) for n in tint),1.0))
        light.set_editor_property('cast_shadows', shadows)
    if not EDIT.save_map(world,LEVEL):
        raise RuntimeError('Could not save generated world')
    ue.log(f"FRONTIER_MAP {len(data['boxes'])} meshes / {len(groups)} groups saved")


main()
