import unreal as u
B=u.BlueprintEditorLibrary
S=u.get_engine_subsystem(u.SubobjectDataSubsystem)
D=u.SubobjectDataBlueprintFunctionLibrary
P=u.BlueprintGraphPinLibrary
def out(*x):
    u.log('FRONTIER_BP '+' '.join(str(s) for s in x))
bp=B.create_blueprint_asset_with_parent('/Game/Scratch/BP_PlayProbe',u.Character)
out('new BP',bp)
g=B.find_event_graph(bp)
out('graph',g)
out('tools',','.join(n for n in dir(D) if 'data' in n))
hs=S.k2_gather_subobject_data_for_blueprint(bp)
for h in hs:
    d=S.k2_find_subobject_data_from_handle(h)
    out('part',D.get_object(d),D.is_root_component(d),D.get_object_for_blueprint(d,bp))
def node(r,i):
    x=u.Vector2D(i*300,0)
    n=B.create_entry_point(g,r,x) if r.startswith('entry') else B.create_node_from_reference(g,r,x)
    if n: out(r,','.join(str(P.get_pin_name(p)) for p in B.list_input_pins(n)),' -> ',','.join(str(P.get_pin_name(p)) for p in B.list_output_pins(n)))
    else: out('failed',r)
    return n
for i,r in enumerate(['entry self.ReceiveTick','GameplayStatics.GetPlayerController','PlayerController.IsInputKeyDown','KismetMathLibrary.Conv_BoolToDouble','KismetMathLibrary.Subtract_DoubleDouble','self.AddMovementInput','self.GetActorForwardVector','self.GetActorRightVector','self.K2_AddActorLocalRotation','KismetMathLibrary.MakeRotator','KismetMathLibrary.Multiply_DoubleDouble','entry Key|F','self.Jump','self.StopJumping','self.LaunchCharacter','self.GetVelocity','KismetMathLibrary.Multiply_VectorFloat','self.GetControlRotation','get self.CharacterMovement','self.K2_GetActorRotation']):
    try: node(r,i)
    except Exception as ex: out(r,str(ex)[:200])
out('geometry',','.join(n for n in dir(u) if n.startswith('GeometryScript') and 'Library' in n)[:300])
out('close')
