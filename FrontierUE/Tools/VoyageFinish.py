"""Build the mobile Signal lacquer and the translucent electric discharge graph."""
from pathlib import Path
import os
import unreal as ue

root = Path(os.environ.get('FRONTIER_SIGNAL_SOURCE') or Path(__file__).resolve().parents[1] / 'Saved' / 'WindowsQA' / 'Voyage19')
folder = '/Game/Frontier/Surfaces'
lib, ml = ue.EditorAssetLibrary, ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
mp = ue.MaterialProperty


def import_texture(file, path, ui=False):
    if file.is_file():
        # Avoid serializing Interchange's absolute Factory_<home> path in editor packages.
        ue.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.Texture 0')
        task = ue.AssetImportTask()
        task.set_editor_property('factory',ue.TextureFactory())
        for k, v in dict(filename=str(file), destination_path=path, replace_existing=True, automated=True, save=False).items():
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
    tex=lib.load_asset(path+'/'+file.stem)
    assert isinstance(tex,ue.Texture2D)
    if ui:
        tex.set_editor_property('lod_group',ue.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property('max_texture_size',1024)
    tex.set_editor_property('srgb',True)
    if file.is_file():
        assert lib.save_loaded_asset(tex,False)
    return tex

def make(mat_name):
    path=folder+'/'+mat_name
    if lib.does_asset_exist(path):
        material=lib.load_asset(path)
        ml.delete_all_material_expressions(material)
        return material
    return tools.create_asset(mat_name,folder,ue.Material,ue.MaterialFactoryNew())

def node(kind,x,y,**props):
    expr=ml.create_material_expression(mat,kind,x,y)
    for k,v in props.items():
        expr.set_editor_property(k,v)
    return expr

def link(src,out,dst,pin):
    assert ml.connect_material_expressions(src,out,dst,pin),pin

def out(src,socket,target):
    assert ml.connect_material_property(src,socket,target),str(target)

def save():
    ml.layout_material_expressions(mat)
    assert lib.save_loaded_asset(mat,False)
    ue.log('FRONTIER_SIGNAL '+mat.get_name())

def surface(label,code,width,key):
    args=[('vPaint',paint,'RGB'),('vCoat',paint,'A'),('vFine',fine,'RGB'),
          ('vScratch',fine,'A'),('vGrime',weather,'RGB'),('vSalt',bloom,'R')]
    output=ue.CustomMaterialOutputType
    dim=getattr(output,next(k for k in dir(output) if k.upper().endswith('FLOAT'+str(width))))
    slots=[]
    for name,_,_ in args:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',name)
        slots.append(pin)
    expr=node(ue.MaterialExpressionCustom,-650,240*len(slots),description=label,
              inputs=slots,output_type=dim,code="""
float alloy=saturate(vCoat);
// Larger patterns at 8.4 m. Separate the wet centres and pale evaporated rims.
float dirt=clamp(7.5*(vSalt-.069),-.34,.68);
float rim=saturate((vSalt-.116)*9.);
float oil=saturate((.054-vSalt)*29.);
float stain=clamp(4.03*(vGrime.g-.169),-.37,.52);
float grit=vFine.b-.5;
float chip=saturate(vScratch*.95+max(0.,stain-.22)*1.6);
float wear=saturate(chip*(.55+alloy)+max(0.,grit-.26)*.82);
"""+code)
    for name,src,slot in args:
        link(src,slot,expr,name)
    out(expr,'',key)

if os.getenv('FRONTIER_SIGNAL_TEXTURES') == '1':
    for name in ('T_Patina','T_Quench'):
        import_texture(root/(name+'.png'),folder)
    for mid in range(17,22):
        import_texture(root/'Previews'/('T_Voyage%d.png'%mid),'/Game/Frontier/Textures',True)
elif os.getenv('FRONTIER_SIGNAL_PREVIEW') == '1':
    for mid in range(17,22):
        import_texture(root/'Previews'/('T_Voyage%d.png'%mid),'/Game/Frontier/Textures',True)
else:
    tex=import_texture(root/'T_Patina.png',folder)
    salt=import_texture(root/'T_Quench.png',folder)
    detail=lib.load_asset(folder+'/T_OperatorWear')
    mat=make('M_Voyage')
    paint=node(ue.MaterialExpressionVertexColor,-1430,-362)
    fine=node(ue.MaterialExpressionTextureSample,-1500,300,texture=detail,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
    weather=node(ue.MaterialExpressionTextureSample,-1500,0,texture=tex,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    bloom=node(ue.MaterialExpressionTextureSample,-1500,650,texture=salt,sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    link(node(ue.MaterialExpressionTextureCoordinate,-1820,650,u_tiling=.293,v_tiling=.293),'',bloom,'UVs')
    link(node(ue.MaterialExpressionTextureCoordinate,-1820,300,u_tiling=2.41,v_tiling=2.41),'',fine,'UVs')
    link(node(ue.MaterialExpressionTextureCoordinate,-1820,0,u_tiling=.63,v_tiling=.63),'',weather,'UVs')
    surface('Matte paint and burnished steel',"""
float3 base = vPaint * clamp(1.01+stain+.63*grit-.28*oil+.42*dirt,.29,1.81);
// Rust blooms in the darker, more absorbent parts of the steel.
float oxide = saturate(-stain*.96-.11)*(.14+.55*alloy);
base = lerp(base, float3(.145,.055,.018),oxide);
base += rim*float3(.071,.061,.049);
return saturate(lerp(base, float3(.38,.405,.42),.51*wear));
""",3,mp.MP_BASE_COLOR)
    surface('Fine scratches',"""
float2 slope = (vFine.rg-.5)*(.72+.34*alloy+.76*rim-.28*oil);
return normalize(float3(slope,1.0));
""",3,mp.MP_NORMAL)
    surface('Uneven varnish','return clamp(.58-.23*alloy-.24*wear+.24*grit-.42*stain+.18*rim-.28*oil,.17,.89);',1,mp.MP_ROUGHNESS)
    surface('Nickel inclusions','return saturate(.09+.26*alloy+.55*wear+.21*oil-.12*rim);',1,mp.MP_METALLIC)
    surface('Indirect fill','return vPaint*(.11+.13*stain+.05*grit+.066*dirt);',3,mp.MP_EMISSIVE_COLOR)
    save()
    mat=make('M_VoyageIon')
    mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided',True)
    color=node(ue.MaterialExpressionVertexColor,-500,-120)
    scale=node(ue.MaterialExpressionMultiply,-230,-120,const_b=2.08)
    link(color,'RGB',scale,'A')
    out(scale,'',mp.MP_EMISSIVE_COLOR)
    out(color,'A',mp.MP_OPACITY)
    save()
ue.log('FRONTIER_SIGNAL PASS')
