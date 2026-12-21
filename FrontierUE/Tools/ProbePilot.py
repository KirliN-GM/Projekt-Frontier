"""Instrument only a disposable copy of RedArsenal for a headless input test."""
from pathlib import Path
import sys
import unreal as u
sys.path.insert(0, str(Path(__file__).resolve().parent))
from BakePilots import Controls, B, E, ROOT, DATA, check, compile_bp, save, make_bp, template, S
import json


def verify_rigs():
    pilots = json.loads((DATA/'Pilots.json').read_text(encoding='utf-8'))['pilots']
    count = 0
    for p in pilots:
        bp = E.load_asset('/Game/Frontier/Pilots/BP_Operator'+str(p['id']))
        groups = {}
        for h in S.k2_gather_subobject_data_for_blueprint(bp):
            o = template(bp,h)
            if not isinstance(o,u.StaticMeshComponent):
                continue
            tags = o.get_editor_property('component_tags')
            group = str(tags[0])
            mesh = o.get_editor_property('static_mesh')
            check(mesh and mesh.get_num_triangles(0) > 0, 'Empty geometry '+group)
            check(mesh.get_material(0).get_name() == 'M_Armor', 'Missing surface '+group)
            check(o.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION, 'Visual collision '+group)
            loc = o.get_editor_property('relative_location')
            x,y,z = p['pivots'][group]
            check(max(abs(loc.x-z*100),abs(loc.y-x*100),abs(loc.z-y*100)) < .02,'Pivot moved '+group)
            groups[group]=mesh.get_num_triangles(0)
            count += 1
        check(set(groups)==set(p['pivots']), 'Incomplete rig '+str(p['id']))
    pawn = E.load_asset('/Game/Frontier/Playtest/BP_Titan')
    sub = [template(pawn,h) for h in S.k2_gather_subobject_data_for_blueprint(pawn)]
    child = next(o for o in sub if isinstance(o,u.ChildActorComponent))
    check(child.get_editor_property('child_actor_class').get_name()=='BP_TitanStride_C','Missing Titan')
    camera = next(o for o in sub if isinstance(o,u.CameraComponent))
    check(abs(camera.get_editor_property('relative_rotation').pitch+55)<.01,'Camera pitch')
    u.log('FRONTIER_RIGS '+str(count)+' joints verified')


def record_stride():
    # Instrument the last pose node in the test copy, after all three limbs have moved.
    bp = E.load_asset('/Game/Frontier/Playtest/BP_TitanStride')
    graph = Controls(bp,add_inputs=False)
    node,link = graph.node,graph.connect
    poses = [n for n in u.ObjectIterator(u.EdGraphNode) if n.get_outer() == graph.graph
             and B.get_node_reference(n).endswith('K2_SetRelativeRotation')]
    check(len(poses)==3,'Expected three animated components, found '+str(len(poses)))
    last = next(n for n in poses if not u.BlueprintGraphPinLibrary.list_connected_pins(B.find_output_pin(n,'then')))
    for i,part in enumerate(['legL','legR']):
        name = 'Armor_'+part
        joint = node('self.'+name,1910,360*i)
        direction = node('SceneComponent.GetForwardVector',2200,360*i)
        link(joint,direction,'self',name)
        msg = node('KismetStringLibrary.BuildString_Vector',2580,360*i)
        graph.value(msg,'Prefix','FRTEST_'+part+' ')
        link(direction,msg,'InVector','ReturnValue')
        output = node('KismetSystemLibrary.PrintString',2980+540*i,-360)
        graph.value(output,'bPrintToScreen','false')
        link(msg,output,'InString','ReturnValue')
        link(last,output)
        last = output
    compile_bp(bp)
    save(bp)


def add_recorder():
    check(ROOT.parent.name=='Saved' and ROOT.name.startswith('Preview'), 'Use a disposable preview')
    level = ROOT/'Content/Maps/RedArsenal.umap'
    world = u.EditorLoadingAndSavingUtils.load_map(str(level))
    path = '/Game/FrontierQA/BP_Recorder'
    bp = E.load_asset(path) if E.does_asset_exist(path) else None
    if not bp:
        bp = make_bp(path,u.Actor)
        graph = Controls(bp)
        link = graph.connect
        node = graph.node
        pilot = node('GameplayStatics.GetPlayerCharacter',-970,540)
        camera = node('GameplayStatics.GetPlayerCameraManager',-970,1380)
        prev = graph.tick
        for i,(tag,subject,method) in enumerate([
              ('LOC',pilot,'Actor.K2_GetActorLocation'),
              ('DIR',pilot,'Actor.GetActorForwardVector'),
              ('CAM',camera,'PlayerCameraManager.GetCameraLocation')]):
            row = i*420
            reading = node(method,-480,row+140)
            link(subject,reading,'self','ReturnValue')
            msg = node('KismetStringLibrary.BuildString_Vector',-55,row+150)
            graph.value(msg,'Prefix','FRTEST_'+tag+' ')
            link(reading,msg,'InVector','ReturnValue')
            output = node('KismetSystemLibrary.PrintString',420+i*530,row-150)
            graph.value(output,'bPrintToScreen','false')
            link(msg,output,'InString','ReturnValue')
            link(prev,output)
            prev = output
        compile_bp(bp)
        save(bp)
    api = u.get_editor_subsystem(u.EditorActorSubsystem)
    check(api.spawn_actor_from_class(B.generated_class(bp),u.Vector(0,0,500)), 'Missing recorder')
    check(u.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/TestRun'),'No test world')
    u.log('FRONTIER_RECORDER ready')


check(ROOT.parent.name=='Saved' and ROOT.name.startswith('Preview'), 'Use a disposable preview')
verify_rigs()
record_stride()
add_recorder()
