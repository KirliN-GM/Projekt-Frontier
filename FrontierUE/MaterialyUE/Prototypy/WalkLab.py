"""UE 5.9 editor script. Creates the movement preview in an empty staging project."""
from pathlib import Path
import math
import json
import unreal as u

B = u.BlueprintEditorLibrary
S = u.get_engine_subsystem(u.SubobjectDataSubsystem)
D = u.SubobjectDataBlueprintFunctionLibrary
P = u.BlueprintGraphPinLibrary
E = u.EditorAssetLibrary
HOME = '/Game/Frontier/Playtest/'
RIGS = '/Game/Frontier/Pilots/'
ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
DATA = ROOT / 'Content' / 'FrontierData'


def check(ok, label):
    if not ok:
        raise RuntimeError(label)
    return ok


def make_bp(path, parent):
    if E.does_asset_exist(path):
        raise RuntimeError('Expected empty staging directory, found ' + path)
    return check(B.create_blueprint_asset_with_parent(path,parent), 'Cannot create '+path)


def template(bp,h):
    return D.get_object_for_blueprint(D.get_data(h),bp)


def root_handle(bp):
    return next(h for h in S.k2_gather_subobject_data_for_blueprint(bp)
                if D.is_root_component(D.get_data(h)))


def attach(bp, parent, cls, label):
    handle, err = S.add_new_subobject(params=u.AddNewSubobjectParams(
        parent_handle=parent, new_class=cls, blueprint_context=bp))
    obj = check(template(bp,handle), 'Cannot add '+label+' '+str(err))
    check(S.rename_subobject(handle, label), 'Cannot set name '+label)
    return handle


def save(bp):
    check(E.save_loaded_asset(bp,False), 'Cannot save '+bp.get_path_name())


def compile_bp(bp):
    check(B.compile_blueprint(bp),'Compilation failed for '+bp.get_name())
    return B.generated_class(bp)


class Controls:
    def __init__(self,bp):
        self.graph = B.find_event_graph(bp)
        self.tick = self.node('entry self.ReceiveTick',-360,-170)
        self.pc = self.node('GameplayStatics.GetPlayerController',-1870,590)

    def node(self,ref,x,y):
        make = B.create_entry_point if ref.startswith('entry ') else B.create_node_from_reference
        return check(make(self.graph,ref,u.Vector2D(x,y)), 'Missing '+ref)

    @staticmethod
    def connect(a,b,destination='execute',source='then'):
        out_pin = B.find_output_pin(a,source)
        in_pin = B.find_input_pin(b,destination)
        check(P.try_create_connection(out_pin,in_pin),
              'Link '+a.get_name()+'.'+source+' to '+b.get_name()+'.'+destination)

    @staticmethod
    def value(node,pin,value):
        handle = B.find_input_pin(node,pin)
        check(P.set_pin_value(handle,str(value)), 'Cannot set '+pin+' to '+str(value))
        return P.get_pin_value(handle)

    def axis(self,positive,negative,y):
        diff = self.node('KismetMathLibrary.Subtract_DoubleDouble',-570,y)
        for key,pin,offset in [(positive,'A',0),(negative,'B',178)]:
            pressed = self.node('PlayerController.IsInputKeyDown',-1390,y+offset)
            self.connect(self.pc,pressed,'self','ReturnValue')
            readback = self.value(pressed,'Key',key)
            check(str(key) in str(readback), 'Key mismatch '+str(readback))
            num = self.node('KismetMathLibrary.Conv_BoolToDouble',-910,y+offset)
            self.connect(pressed,num,'InBool','ReturnValue')
            self.connect(num,diff,pin,'ReturnValue')
        return diff

    def build(self):
        previous = self.tick
        for i,(positive,negative,direction) in enumerate([('W','S','Forward'), ('D','A','Right')]):
            row = 132 + i*424
            vec = self.node('self.GetActor'+direction+'Vector',-253,row-63)
            movement = self.node('self.AddMovementInput',i*490,-170)
            self.connect(previous,movement)
            self.connect(vec,movement,'WorldDirection','ReturnValue')
            self.connect(self.axis(positive,negative,row),movement,'ScaleValue','ReturnValue')
            previous = movement
        deg = self.node('KismetMathLibrary.Multiply_DoubleDouble',-285,1000)
        self.connect(self.axis('E','Q',1000),deg,'A','ReturnValue')
        self.value(deg,'B','120')
        delta = self.node('KismetMathLibrary.Multiply_DoubleDouble',0,1000)
        self.connect(deg,delta,'A','ReturnValue')
        self.connect(self.tick,delta,'B','DeltaSeconds')
        rot = self.node('KismetMathLibrary.MakeRotator',520,930)
        self.connect(delta,rot,'Yaw','ReturnValue')
        yaw = self.node('self.K2_AddActorLocalRotation',950,-170)
        self.connect(previous,yaw)
        self.connect(rot,yaw,'DeltaRotation','ReturnValue')
        jump = self.node('entry Key|F',-100,-785)
        self.connect(jump,self.node('self.Jump',360,-810),'execute','Pressed')
        self.connect(jump,self.node('self.StopJumping',360,-610),'execute','Released')


def animate_preview(parent):
    # This subclass only runs in the standalone preview. C++ drives the original kit directly.
    bp = make_bp(HOME+'BP_TitanStride',parent)
    graph = Controls(bp)
    node,link = graph.node,graph.connect
    pilot = node('self.GetParentActor',-1720,90)
    velocity = node('Actor.GetVelocity',-1380,90)
    speed = node('KismetMathLibrary.VSizeXY',-1100,90)
    normal = node('KismetMathLibrary.Multiply_DoubleDouble',-840,90)
    link(pilot,velocity,'self','ReturnValue')
    link(velocity,speed,'A','ReturnValue')
    link(speed,normal,'A','ReturnValue')
    graph.value(normal,'B',1/425)
    moving = node('KismetMathLibrary.FClamp',-560,90)
    graph.value(moving,'Max',1)
    link(normal,moving,'Value','ReturnValue')
    clock = node('GameplayStatics.GetTimeSeconds',-1080,415)
    phase = node('KismetMathLibrary.Multiply_DoubleDouble',-780,415)
    link(clock,phase,'A','ReturnValue')
    graph.value(phase,'B',10.2)
    sine = node('KismetMathLibrary.Sin',-492,415)
    link(phase,sine,'A','ReturnValue')
    swing = node('KismetMathLibrary.Multiply_DoubleDouble',-205,248)
    link(moving,swing,'A','ReturnValue')
    link(sine,swing,'B','ReturnValue')
    prev = graph.tick
    for i,(piece,amplitude) in enumerate([('legL',26),('legR',-26),('armL',-3.64)]):
        x = i*580+260
        name = 'Armor_'+piece
        options = [str(m.reference) for m in B.find_node_references(graph.graph,piece)]
        u.log('FRONTIER_JOINT '+str(options)[:480])
        ref = next((t for t in options if name.lower() in t.lower() and not t.startswith('set ')),'self.'+name)
        joint = node(ref,x,15)
        gain = node('KismetMathLibrary.Multiply_DoubleDouble',x,221)
        link(swing,gain,'A','ReturnValue')
        graph.value(gain,'B',amplitude)
        turn = node('KismetMathLibrary.MakeRotator',x+262,184)
        link(gain,turn,'Pitch','ReturnValue')
        set_angle = node('SceneComponent.K2_SetRelativeRotation',x+200,-325)
        link(joint,set_angle,'self',name)
        link(turn,set_angle,'NewRotation','ReturnValue')
        link(prev,set_angle)
        prev = set_angle
    cls = compile_bp(bp)
    save(bp)
    return cls


def create_player(kit,model_class=None):
    bp = make_bp(HOME+'BP_Titan', u.Character)
    root = root_handle(bp)
    view = attach(bp,root,u.CameraComponent,'TopView')
    cam = template(bp,view)
    cam.set_editor_property('relative_location',u.Vector(-800,0,1302))
    cam.set_editor_property('relative_rotation',u.Rotator(pitch=-55,roll=0,yaw=0))
    cam.set_editor_property('field_of_view',math.degrees(2*math.atan(math.tan(math.radians(60.3/2))*16/9)))
    cam.set_editor_property('use_pawn_control_rotation',False)
    if model_class:
        child = attach(bp,root,u.ChildActorComponent,'TitanArmor')
        armor = template(bp,child)
        armor.set_editor_property('relative_location',u.Vector(0,0,-98))
        armor.set_editor_property('child_actor_class',model_class)
    Controls(bp).build()
    cls = compile_bp(bp)
    cdo = u.get_default_object(cls)
    cdo.set_editor_property('use_controller_rotation_yaw',False)
    cdo.get_editor_property('capsule_component').set_capsule_size(48,98,False)
    move = cdo.get_editor_property('character_movement')
    move.set_editor_property('orient_rotation_to_movement',False)
    move.set_editor_property('max_walk_speed',kit['speed']*100)
    move.set_editor_property('jump_z_velocity',1200/.7)
    move.set_editor_property('gravity_scale',2400/(980*.7*.7))
    move.set_editor_property('max_acceleration',7200.0)
    move.set_editor_property('braking_deceleration_walking',7800.0)
    save(bp)
    return cls


def gamemode(cls):
    bp = make_bp(HOME+'BP_TestMode', u.GameModeBase)
    mode = compile_bp(bp)
    u.get_default_object(mode).set_editor_property('default_pawn_class',cls)
    save(bp)
    u.log('FRONTIER_MODE '+str(mode))


def point(v):
    x,y,z = v
    return u.Vector(z*100,x*100,y*100)


def plating():
    path = RIGS+'M_Armor'
    check(not E.does_asset_exist(path),'Expected an empty staging directory')
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset('M_Armor',RIGS.rstrip('/'),u.Material,u.MaterialFactoryNew())
    edit = u.MaterialEditingLibrary
    color = edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-530,20)
    check(edit.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR),'Armor vertex color')
    # A little indirect fill keeps class markings readable under bridges.
    fill = edit.create_material_expression(mat,u.MaterialExpressionMultiply,-265,224)
    fill.set_editor_property('const_b',.16)
    check(edit.connect_material_expressions(color,'',fill,'A'),'Armor fill')
    check(edit.connect_material_property(fill,'',u.MaterialProperty.MP_EMISSIVE_COLOR),'Armor shade')
    for prop,value,y in [(u.MaterialProperty.MP_ROUGHNESS,.46,100),(u.MaterialProperty.MP_METALLIC,.34,164)]:
        constant = edit.create_material_expression(mat,u.MaterialExpressionConstant,-255,y)
        constant.set_editor_property('r',value)
        check(edit.connect_material_property(constant,'',prop),'Armor surface')
    save(mat)
    return mat


def grouped_mesh(parts,pivot,asset_name,material):
    result = u.DynamicMesh()
    origin = u.GeometryScriptPrimitiveOriginMode.CENTER
    opt = u.GeometryScriptPrimitiveOptions()
    for part in parts:
        geo = u.DynamicMesh()
        if part['shape'] == 'Cube':
            geo.append_box(opt,u.Transform(),origin=origin)
        elif part['shape'] == 'Cylinder':
            geo.append_cylinder(opt,u.Transform(),radial_steps=12,origin=origin)
        elif part['shape'] == 'Sphere':
            geo.append_sphere_lat_long(opt,u.Transform(),steps_phi=8,steps_theta=12,origin=origin)
        else:
            raise ValueError(part['shape'])
        rgb = (n/255 for n in bytes.fromhex(part['color']))
        color = u.LinearColor(*(v/12.92 if v <= .04045 else ((v+.055)/1.055)**2.4 for v in rgb),1.)
        geo.set_mesh_constant_vertex_color(color,u.GeometryScriptColorFlags(),True)
        x,y,z = part['s']
        pose = u.Transform(location=point(part['p'])-point(pivot),scale=u.Vector(z,x,y),
                           rotation=u.Rotator(pitch=part['pitch'],yaw=part['yaw'],roll=part['roll']))
        result.append_mesh(geo,pose)
    check(result.get_triangle_count() > 0 and result.get_has_vertex_colors(), 'Missing geometry or colors in '+asset_name)
    opts = u.GeometryScriptCreateNewStaticMeshAssetOptions(enable_collision=False,enable_nanite=False)
    mesh,outcome = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(result,asset_name,opts)
    check(mesh, 'Failed to build '+asset_name+' '+str(outcome))
    mesh.set_material(0,material)
    save(mesh)
    return mesh, result.get_triangle_count()


def pilot(p,material):
    i = p['id']
    bp = make_bp(RIGS+'BP_Operator'+str(i),u.Actor)
    root = root_handle(bp)
    groups = []
    total = 0
    for group,pivot in p['pivots'].items():
        parts = [part for part in p['parts'] if part['kind']==group]
        if not parts:
            continue
        mesh,num = grouped_mesh(parts,pivot,RIGS+'SM_'+str(i)+'_'+group,material)
        total += num
        h = attach(bp,root,u.StaticMeshComponent,'Armor_'+group)
        groups.append((h,group,pivot,mesh))
    for h,group,pivot,mesh in groups:
        comp = template(bp,h)
        comp.set_editor_property('static_mesh',mesh)
        comp.set_collision_profile_name('NoCollision')
        comp.set_editor_property('generate_overlap_events',False)
        comp.set_editor_property('component_tags',[group])
        comp.set_editor_property('relative_location',point(pivot))
        comp.set_mobility(u.ComponentMobility.MOVABLE)
    cls = compile_bp(bp)
    save(bp)
    u.log(f"FRONTIER_PILOT id={i} joints={len(groups)} triangles={total}")
    return cls


def main():
    campaign = json.loads((DATA/'Campaign.json').read_text(encoding='utf-8'))
    pilots = json.loads((DATA/'Pilots.json').read_text(encoding='utf-8'))['pilots']
    classes = [None]*4 + [B.generated_class(E.load_asset(RIGS+'BP_Operator4'))]
    gamemode(create_player(campaign['classes'][4],animate_preview(classes[4])))


if __name__ == '__main__':
    main()
