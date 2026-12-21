"""Generate and validate the five-deck scout ship. Run only on Saved/StageOne."""
from pathlib import Path
from collections import defaultdict
import hashlib
import json
import sys
import unreal as u

sys.path.insert(0,str(Path(__file__).parent))
from VerifyMap import xyz, axes, near, rotation_matches, collision

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
FOLDER = '/Game/Frontier/MapOne'
LEVEL = '/Game/Maps/MapOne'
STAMP = 'FrontierShipSource'
A = u.EditorAssetLibrary
ML = u.MaterialEditingLibrary
T = u.AssetToolsHelpers.get_asset_tools()
EDIT = u.EditorLoadingAndSavingUtils
ACTORS = u.get_editor_subsystem(u.EditorActorSubsystem)
SUB = u.get_engine_subsystem(u.SubobjectDataSubsystem)


def check(test, why):
    if not test:
        raise RuntimeError(why)
    return test


def new_asset(name, cls=u.Material):
    path = FOLDER+'/'+name
    if A.does_asset_exist(path):
        result = A.load_asset(path)
        check(isinstance(result,cls) and A.get_metadata_tag(result,STAMP)=='1',path)
        return result, False
    factory = u.MaterialFactoryNew() if cls==u.Material else u.MaterialInstanceConstantFactoryNew()
    return check(T.create_asset(name,FOLDER,cls,factory),path), True


def save(asset):
    A.set_metadata_tag(asset,STAMP,'1')
    check(A.save_loaded_asset(asset,False),'Save '+asset.get_name())


def base(name, atlas=None, illuminated=False):
    m, fresh = new_asset(name)
    if not fresh:
        return m
    m.set_editor_property('used_with_instanced_static_meshes',True)

    def node(cls,x,y,**kwargs):
        o = ML.create_material_expression(m,cls,x,y)
        for k,v in kwargs.items():
            o.set_editor_property(k,v)
        return o

    def link(a,b,pin='A',src=''):
        check(ML.connect_material_expressions(a,src,b,pin),pin)

    def output(n,p):
        check(ML.connect_material_property(n,'',p),str(p))

    if atlas:
        tex = check(A.load_asset('/Game/Frontier/Textures/'+atlas),atlas)
        image = node(u.MaterialExpressionTextureSample,-990,-180,texture=tex)
        vertex = node(u.MaterialExpressionVertexColor,-990,160)
        tint = node(u.MaterialExpressionMultiply,-710,160,const_b=2.)
        link(vertex,tint)
        color = node(u.MaterialExpressionMultiply,-425,-70)
        link(image,color,src='RGB')
        link(tint,color,'B')
        glow = node(u.MaterialExpressionMultiply,-458,412)
        link(tint,glow)
        link(vertex,glow,'B','A')
    else:
        color = node(u.MaterialExpressionVectorParameter,-595,-20,parameter_name='Color',
                     default_value=u.LinearColor(.12,.2,.3,1))
    output(color,u.MaterialProperty.MP_BASE_COLOR)
    fill = node(u.MaterialExpressionMultiply,-200,180,const_b=2.1 if illuminated else .18)
    link(color,fill)
    emission = fill
    if atlas:
        emission = node(u.MaterialExpressionAdd,25,220)
        link(fill,emission)
        link(glow,emission,'B')
    output(emission,u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = node(u.MaterialExpressionConstant,-210,54,r=.58)
    output(rough,u.MaterialProperty.MP_ROUGHNESS)
    save(m)
    return m


def original(name, info):
    glb = ROOT/'Exchange'/(name+'.glb')
    check(hashlib.sha256(glb.read_bytes()).hexdigest()==info['hash'],name)
    path = FOLDER+'/'+name
    if A.does_asset_exist(path):
        mesh = A.load_asset(path)
        check(A.get_metadata_tag(mesh,STAMP)==info['hash'],'Outdated '+name)
        return mesh
    task = u.AssetImportTask()
    task.set_editor_properties(dict(filename=glb.as_posix(),destination_path='/Game/Exchange',
                                    automated=True,replace_existing=False,save=False))
    T.import_asset_tasks([task])
    objs = task.get_objects()
    check(len(objs)==1 and isinstance(objs[0],u.StaticMesh),str(objs))
    mesh = check(A.duplicate_loaded_asset(objs[0],path),path)
    settings=mesh.get_editor_property('nanite_settings')
    settings.set_editor_property('enabled',False)
    mesh.set_editor_property('nanite_settings',settings)
    mesh.set_material(0,base('M_DockFloor','FlightDeck') if name=='SM_Dock_Deck' else base('M_Dock','Fittings'))
    A.set_metadata_tag(mesh,STAMP,info['hash'])
    check(A.save_loaded_asset(mesh,False),'Save '+name)
    u.log(f'FRONTIER_TRIANGLES {name} {mesh.get_num_triangles(0)}')
    return mesh


def finish(code, lamp):
    m, fresh = new_asset(('MI_LED_' if lamp else 'MI_Metal_')+code,u.MaterialInstanceConstant)
    if fresh:
        ML.set_material_instance_parent(m,base('M_LED' if lamp else 'M_Ship',illuminated=lamp))
        rgb = (k/255 for k in bytes.fromhex(code))
        col = u.LinearColor(*(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4 for v in rgb),1.)
        check(ML.set_material_instance_vector_parameter_value(m,'Color',col),code)
        ML.update_material_instance(m)
        save(m)
    return m

def spawn(cls,name,pos=u.Vector(),rot=u.Rotator()):
    actor = check(ACTORS.spawn_actor_from_class(cls,pos,rot),name)
    actor.set_actor_label(name)
    return actor


def transform(b):
    return u.Transform(location=u.Vector(*axes(b['p'],100)),scale=u.Vector(*axes(b['s'])),
                       rotation=u.Rotator(pitch=b['pitch'],roll=0,yaw=b['yaw']))


def generate(data,groups):
    meshes = {name:original(name,d) for name,d in data['models'].items()}
    for shape in ('Cube','Cylinder'):
        meshes[shape]=A.load_asset('/Engine/BasicShapes/'+shape)
    world = EDIT.new_blank_map(False)
    spawn(u.PlayerStart,'Frontier_Dock',u.Vector(*axes(data['spawn'],100)))
    for label,boxes in groups.items():
        b = boxes[0]
        actor = spawn(u.Actor,label)
        handles = SUB.k2_gather_subobject_data_for_instance(actor)
        args = u.AddNewSubobjectParams(parent_handle=handles[0],new_class=u.InstancedStaticMeshComponent)
        _,err = SUB.add_new_subobject(params=args)
        part = check(actor.get_component_by_class(u.InstancedStaticMeshComponent),str(err))
        part.set_mobility(u.ComponentMobility.STATIC)
        part.set_static_mesh(meshes[b['mesh']])
        part.set_collision_profile_name('BlockAll' if b['solid'] else 'NoCollision')
        part.set_editor_property('generate_overlap_events',False)
        part.set_cast_shadow(b['kind'] not in ('hull','lamp','paint'))
        if b['kind']=='hull':
            part.set_hidden_in_game(True)
            part.set_visibility(False)
        elif b['kind']!='original':
            part.set_material(0,finish(b['color'],b['kind']=='lamp'))
        part.add_instances([transform(row) for row in boxes],False,True,False)
        actor.set_folder_path('Frontier/Section'+str(b['room']))
    for name,pitch,yaw,power,tint,shadows in [
        ('Frontier_Cold',-65,-23,2.38,(.66,.84,1),True),
        ('Frontier_Fill',-33,164,1.10,(1,.79,.60),False)
    ]:
        sun=spawn(u.DirectionalLight,name,u.Vector(1100,0,1200),u.Rotator(yaw=yaw,pitch=pitch,roll=0))
        light=sun.get_component_by_class(u.DirectionalLightComponent)
        light.set_mobility(u.ComponentMobility.MOVABLE)
        light.set_intensity(power)
        light.set_editor_property('forward_shading_priority', 1 if name == 'Frontier_Cold' else 0)
        light.set_light_color(u.LinearColor(*tint,1.))
        light.set_editor_property('cast_shadows',shadows)
    check(EDIT.save_map(world,LEVEL),'Save level')


def main():
    check(ROOT.name=='StageOne' and ROOT.parent.name=='Saved','Use an isolated stage')
    data=json.loads((ROOT/'Content/FrontierData/MapOne.json').read_text(encoding='utf-8'))
    groups=defaultdict(list)
    for b in data['boxes']:
        b.setdefault('mesh','Cylinder' if b.get('shape')=='cylinder' else 'Cube')
        label='D{room}_{kind}_{mesh}_{color}_{solid}'.format(**b)
        groups[label].append(b)
    file=ROOT/'Content/Maps/MapOne.umap'
    if '-ShipBake' in u.SystemLibrary.get_command_line():
        generate(data,groups)
    check(file.is_file(),'Missing map')
    world=EDIT.load_map(str(file))
    check(world and world.get_path_name()==LEVEL+'.MapOne','Map load')
    priorities = {a.get_actor_label(): a.get_component_by_class(u.DirectionalLightComponent).get_editor_property('forward_shading_priority')
                  for a in u.GameplayStatics.get_all_actors_of_class(world, u.DirectionalLight)}
    check(priorities == {'Frontier_Cold': 1, 'Frontier_Fill': 0}, 'Directional light priorities')
    starts=u.GameplayStatics.get_all_actors_of_class(world,u.PlayerStart)
    check(len(starts)==1 and xyz(starts[0].get_actor_location())==(1100,0,100),'PlayerStart')
    count=solid=0
    for actor in u.GameplayStatics.get_all_actors_of_class(world,u.Actor):
        for part in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            label=actor.get_actor_label()
            rows=groups.pop(label)
            shape=part.get_editor_property('static_mesh')
            first=rows[0]
            check(shape and shape.get_name()==first['mesh'],label+' mesh')
            if first['kind']=='original':
                check(shape.get_num_triangles(0)==data['models'][first['mesh']]['triangles'],label+' triangles')
            hidden=part.get_editor_property('hidden_in_game')
            check(hidden==(first['kind']=='hull'),label+' hidden')
            if not hidden:
                mat=part.get_material(0)
                check(mat,label+' material')
                if isinstance(mat,u.MaterialInstanceConstant):
                    mat=mat.get_editor_property('parent')
                check(mat.get_editor_property('used_with_instanced_static_meshes'),label+' ISM usage')
            check(collision(part)==first['solid'],label+' collision')
            check(part.get_instance_count()==len(rows),label+' count')
            for i,b in enumerate(rows):
                tr=part.get_instance_transform(i,True)
                check(near(xyz(tr.translation),axes(b['p'],100),.02),label+' position')
                check(near(xyz(tr.scale3d),axes(b['s']),.00002),label+' scale')
                check(rotation_matches(tr.rotation,b),label+' orientation')
                count+=1
                solid+=int(b['solid'])
    check(not groups and count==len(data['boxes']),'Incomplete map '+str(list(groups)[:3]))
    u.log(f'FRONTIER_SHIP_VERIFIED instances={count} collisions={solid} models={len(data["models"])}')


main()
