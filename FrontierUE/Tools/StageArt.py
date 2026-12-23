"""UE asset import and material graph construction. Run via the PythonScript commandlet."""
from pathlib import Path
import unreal as ue

lib=ue.EditorAssetLibrary
tool=ue.AssetToolsHelpers.get_asset_tools()
ml=ue.MaterialEditingLibrary
tex='/Game/Frontier/Textures/'
mat='/Game/Frontier/Surfaces/'
root=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))

def load(name):
    x=lib.load_asset(name)
    if not x: raise RuntimeError(name)
    return x

def art(key):
    if not lib.does_asset_exist(tex+key):
        t=ue.AssetImportTask()
        t.filename=str(root/(key+'.png'))
        t.destination_path=tex[:-1]
        t.automated=True
        t.save=True
        tool.import_asset_tasks([t])
    return load(tex+key)

atlas=art('RoleHangars')
stone=art('ColonyStone')
wear=load(tex+'DuneMetalWear')
def node(kind,x,y,**settings):
    n=ml.create_material_expression(m,kind,x,y)
    for k,v in settings.items(): n.set_editor_property(k,v)
    return n

def wire(src,channel,target,label):
    if not ml.connect_material_expressions(src,channel,target,label): raise RuntimeError(label)
def out(src,prop,channel=''):
    if not ml.connect_material_property(src,channel,prop): raise RuntimeError(str(prop))
def blend(kind,a,b,x,y,mask='',mask2=''):
    n=node(kind,x,y)
    wire(a,mask,n,'A')
    wire(b,mask2,n,'B')
    return n
def scale(a,f,x,y,mask=''):
    n=node(ue.MaterialExpressionMultiply,x,y,const_b=f)
    wire(a,mask,n,'A')
    return n
def bias(a,f,x,y,mask=''):
    n=node(ue.MaterialExpressionAdd,x,y,const_b=f)
    wire(a,mask,n,'A')
    return n

prop=ue.MaterialProperty
for key in ('M_Roster','M_ColonyDetail','M_DeckDetail'):
    if lib.does_asset_exist(mat+key):
        m=load(mat+key)
        if lib.get_metadata_tag(m,'FrontierStage')!='8': raise RuntimeError(key)
        ml.delete_all_material_expressions(m)
    else:
        m=tool.create_asset(key,mat[:-1],ue.Material,ue.MaterialFactoryNew())
    if key=='M_Roster':
        m.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property('two_sided',True)
        view=node(ue.MaterialExpressionTextureSampleParameter2D,-1010,0,parameter_name='Operator',texture=wear,
            sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        inv=node(ue.MaterialExpressionOneMinus,-380,220)
        wire(view,'A',inv,'Input')
        out(inv,prop.MP_OPACITY)
        # Filmic shoulder for the linear scene capture under studio lights.
        bright=scale(view,2.1,-745,-130,'RGB')
        white=bias(bright,0.82,-502,0)
        rgb=blend(ue.MaterialExpressionDivide,bright,white,-230,-125)
        gamma=node(ue.MaterialExpressionPower,32,-125,const_exponent=.56)
        wire(rgb,'',gamma,'Base')
        out(gamma,prop.MP_EMISSIVE_COLOR)
    else:
        # World-space projection keeps texel density constant on merged meshes.
        metal=key=='M_DeckDetail'
        if metal: m.set_editor_property('used_with_instanced_static_meshes',True)
        position=node(ue.MaterialExpressionWorldPosition,-1700,-340)
        uv=node(ue.MaterialExpressionComponentMask,-1440,-340,r=True,g=True,b=False,a=False)
        wire(position,'',uv,'Input')
        h=node(ue.MaterialExpressionComponentMask,-1440,-55,r=False,g=False,b=True,a=False)
        wire(position,'',h,'Input')
        skew=node(ue.MaterialExpressionConstant2Vector,-1440,100,r=.46,g=.88)
        a=blend(ue.MaterialExpressionMultiply,h,skew,-1190,-70)
        st=blend(ue.MaterialExpressionAdd,uv,a,-980,-280)
        base=node(ue.MaterialExpressionVertexColor,-595,-485)
        rough=node(ue.MaterialExpressionTextureSample,-620,-140,texture=wear if metal else stone)
        if metal: rough.set_editor_property('sampler_type',ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        wire(scale(st,1./(155 if metal else 235),-820,-140),'',rough,'UVs')
        factor=bias(scale(rough,.99 if metal else 1.65,-410,-90,'R'),.54 if metal else .65,-240,-60)
        out(blend(ue.MaterialExpressionMultiply,base,factor,-50,-300),prop.MP_BASE_COLOR)
        out(bias(scale(rough,.55,-378,261,'R'),.26 if metal else .59,-82,259),prop.MP_ROUGHNESS)
        out(node(ue.MaterialExpressionConstant,-152,475,r=.42 if metal else .045),prop.MP_METALLIC)
    lib.set_metadata_tag(m,'FrontierStage','8')
    if not lib.save_loaded_asset(m,False): raise RuntimeError(key)
    ue.log('FRONTIER_STAGE '+key)
# Preserve the warehouse's existing painted tints, light bake and emissive spill.
# Modulate only the base layer and roughness. Its children keep their parameters.
m=load(mat+'M_Workshop')
if lib.get_metadata_tag(m,'FrontierPatina')!='8':
    original=ml.get_material_property_input_node(m,prop.MP_BASE_COLOR)
    if not original: raise RuntimeError('Workshop light graph missing')
    p=node(ue.MaterialExpressionWorldPosition,-1380,1100)
    uv=node(ue.MaterialExpressionComponentMask,-1160,1110,r=True,g=True,b=False,a=False)
    wire(p,'',uv,'Input')
    z=node(ue.MaterialExpressionComponentMask,-1160,1310,r=False,g=False,b=True,a=False)
    wire(p,'',z,'Input')
    angle=node(ue.MaterialExpressionConstant2Vector,-1160,1500,r=.6,g=.8)
    shift=blend(ue.MaterialExpressionMultiply,z,angle,-930,1310)
    coords=blend(ue.MaterialExpressionAdd,uv,shift,-750,1100)
    dust=node(ue.MaterialExpressionTextureSample,-300,1060,texture=stone)
    wire(scale(coords,1./175,-530,1120),'',dust,'UVs')
    shade=bias(scale(dust,1.48,-60,840,'R'),.68,150,840)
    out(blend(ue.MaterialExpressionMultiply,original,shade,350,380),prop.MP_BASE_COLOR)
    out(bias(scale(dust,.61,-30,1120,'R'),.50,160,1120),prop.MP_ROUGHNESS)
    lib.set_metadata_tag(m,'FrontierPatina','8')
    if not lib.save_loaded_asset(m,False): raise RuntimeError('Workshop')
    ue.log('FRONTIER_STAGE M_Workshop')
ue.log('FRONTIER_STAGE PASS')
