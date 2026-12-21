"""Apply the Arsenal night lighting to a clean output of BakeMap.py. Run only on a stage."""
import unreal as u
from pathlib import Path

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
CONTENT = ROOT/'Content'
FOLDER = '/Game/Frontier/Surfaces'
A = u.EditorAssetLibrary
ML = u.MaterialEditingLibrary
T = u.AssetToolsHelpers.get_asset_tools()
CODE = """
// Unreal is in cm. Unity metres use the lateral Y and longitudinal X axes.
float3 p = PosWS.xyz * 0.01;
float2 uv = p.yx;
if (abs(SurfaceNormal.z) < 0.65)
    uv = float2(abs(SurfaceNormal.x) > 0.65 ? p.y : p.x, p.z);
float2 atlas = float2(p.y / 78.0 + 0.5, (p.x + 18.0) / 650.0);
float3 lit = Texture2DSample(Lamps,LampsSampler,atlas).rgb;
float4 wear = Texture2DSample(Wear,WearSampler,uv*0.37);
float4 grain = Texture2DSample(Grain,GrainSampler,uv*float2(0.157,0.088));
float grime = clamp(0.65+0.67*wear.g+0.88*(grain.a-0.5),0.27,1.23);
float3 c = Tint.rgb;
float2 aa = clamp(fwidth(uv),0.002,0.15);
if (TypeId < 2.5) {
    float wet = smoothstep(0.4,0.75,grain.a);
    if (TypeId < 0.5) {
        c *= 0.93-0.39*smoothstep(0.72,0.85,wear.r);
        c += wet*0.021;
    } else {
        float2 t = uv * (TypeId > 1.5 ? float2(1.54,1.54) : float2(0.245,0.414));
        float2 cell = abs(frac(t)-0.5);
        float seam = smoothstep(0.489-aa.x*0.34,0.5,max(cell.x,cell.y));
        c *= (1.0-seam*(TypeId > 1.5 ? 0.49 : 0.33))*(1.0-0.32*wet);
    }
    return c*lit*grime*0.74;
}
float3 fill = 0.52+lit*0.6;
if (TypeId > 3.5) {
    float seam = smoothstep(0.477-aa.x*0.3,0.5,abs(frac(uv.x*0.82)-0.5));
    fill *= (1-0.37*seam)*(0.6+0.56*saturate(p.z*0.59));
}
return c*fill*(0.21+0.81*grime);
"""


def check(value,why):
    if not value:
        raise RuntimeError(why)
    return value


def create_material():
    source = ROOT.parent/'LightData/ArsenalLights.tga'
    path = FOLDER+'/ArsenalLights'
    check(source.is_file(),str(source))
    check(not A.does_asset_exist(path),'Use fresh staging surfaces without ArsenalLights')
    task = u.AssetImportTask()
    for key,value in dict(filename=source.as_posix(),destination_path=FOLDER,automated=True,save=False).items():
        task.set_editor_property(key,value)
    T.import_asset_tasks([task])
    tex = task.get_objects()[0]
    check(tex.get_name()=='ArsenalLights','Wrong light map name')
    for key,value in dict(srgb=False,compression_settings=u.TextureCompressionSettings.TC_DEFAULT,
                          address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP,
                          mip_gen_settings=u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP).items():
        tex.set_editor_property(key,value)
    check(A.save_loaded_asset(tex,False),'Save lightmap')
    mat = T.create_asset('M_Workshop',FOLDER,u.Material,u.MaterialFactoryNew())

    def node(cls,x,y,**props):
        obj = check(ML.create_material_expression(mat,cls,x,y),str(cls))
        for key,value in props.items():
            obj.set_editor_property(key,value)
        return obj

    def texture(asset,y):
        return node(u.MaterialExpressionTextureObject,-990,y,texture=asset,
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    inputs = {
        'PosWS':node(u.MaterialExpressionWorldPosition,-990,-510),
        'SurfaceNormal':node(u.MaterialExpressionPixelNormalWS,-990,-335),
        'Tint':node(u.MaterialExpressionVectorParameter,-990,-190,parameter_name='Color',
                    default_value=u.LinearColor(.15,.16,.17,1)),
        'TypeId':node(u.MaterialExpressionScalarParameter,-990,45,parameter_name='SurfaceType',default_value=3.0),
        'Lamps':texture(tex,220),
        'Wear':texture(A.load_asset('/Game/Frontier/Textures/DuneMetalWear'),500),
        'Grain':texture(A.load_asset('/Game/Frontier/Textures/DuneSandField'),780)
    }
    pins = []
    for name in inputs:
        pin = u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    custom = node(u.MaterialExpressionCustom,-540,-50,code=CODE,description='Arsenal workshop lights',
                  inputs=pins,
                  output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name,obj in inputs.items():
        check(ML.connect_material_expressions(obj,'',custom,name),'Input '+name)
    check(ML.connect_material_property(custom,'',u.MaterialProperty.MP_BASE_COLOR),'Base')
    spill = node(u.MaterialExpressionMultiply,-265,260,const_b=.24)
    check(ML.connect_material_expressions(custom,'',spill,'A'),'Fill')
    check(ML.connect_material_property(spill,'',u.MaterialProperty.MP_EMISSIVE_COLOR),'Glow')
    rough = node(u.MaterialExpressionConstant,-275,120,r=.67)
    check(ML.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS),'Roughness')
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    check(A.save_loaded_asset(mat,False),'Save material')
    return mat


def main():
    check(ROOT.parent.name=='Saved' and ROOT.name.startswith('LightStage'),'Use a clean light stage')
    mat = create_material()
    signal = check(A.load_asset(FOLDER+'/M_Signal'),'Missing light material')
    check(A.get_metadata_tag(signal,'FrontierGeneratedArsenal')=='1','Unexpected light material')
    signal.set_editor_property('used_with_instanced_static_meshes', True)
    check(A.save_loaded_asset(signal,False),'Save signals')
    count = 0
    for file in sorted((CONTENT/'Frontier/Surfaces').glob('MI_Metal_*.uasset')):
        obj = check(A.load_asset(FOLDER+'/'+file.stem),str(file))
        check(A.get_metadata_tag(obj,'FrontierGeneratedArsenal')=='1',str(file))
        code = file.stem.rsplit('_',1)[-1]
        level = {'4E535B':0,'C9C3B8':1,'AFACA6':2,'9D1B18':4}.get(code,3)
        color = ML.get_material_instance_vector_parameter_value(obj,'Color')
        ML.set_material_instance_parent(obj,mat)
        check(ML.set_material_instance_vector_parameter_value(obj,'Color',color),'Set color')
        check(ML.set_material_instance_scalar_parameter_value(obj,'SurfaceType',float(level)),'Set type')
        ML.update_material_instance(obj)
        check(A.save_loaded_asset(obj,False),'Save '+code)
        count += 1
    world = u.EditorLoadingAndSavingUtils.load_map(str(CONTENT/'Maps/RedArsenal.umap'))
    lights = u.GameplayStatics.get_all_actors_of_class(world,u.DirectionalLight)
    check(len(lights)==2,'Expected two directional lights')
    for actor in lights:
        light = actor.get_component_by_class(u.DirectionalLightComponent)
        power = {'Arsenal_Key':1.68,'Arsenal_Fill':.88}[actor.get_actor_label()]
        light.set_intensity(power)
        light.set_editor_property('forward_shading_priority', 1 if actor.get_actor_label() == 'Arsenal_Key' else 0)
    check(u.EditorLoadingAndSavingUtils.save_map(world,'/Game/Maps/RedArsenal'),'Save map')
    u.log(f'FRONTIER_LIGHT materials={count} lights={len(lights)}')


main()
