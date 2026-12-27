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
HOME = '/Game/Scratch/First/'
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

gamemode(create_player({'speed':4.25}))
