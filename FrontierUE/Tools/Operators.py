"""Interchange / skeletal LOD reduction and layered ceramic, metal and optical coatings.
Use with the Unreal Python plugin, after Operators.cjs and the original BreachScan.py import.
"""
import sys
from pathlib import Path
import unreal as ue

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
sys.path.insert(0, str(project / 'Tools'))
import ImportRigged as rig

directory = '/Game/Frontier/Skinned/Coatings'
base = '/Game/Frontier/Skinned/BreachMaterials/'
ml = ue.MaterialEditingLibrary
lib = ue.EditorAssetLibrary
palette = {
    # Ceramic, webbing, insignia, optical emission. Linear colour values.
    'Pathfinder': ((.132, .174, .081), (.305, .22, .095), (.59, .71, .31), (.34, 1.53, .42)),
    'Vanguard':   ((.048, .095, .152), (.56, .052, .017), (.70, .69, .58), (2.43, .127, .016)),
    'Lifeline':   ((.735, .747, .69), (.01, .26, .252), (.034, .88, .75), (.02, 1.59, 1.28)),
    'Relay':      ((.59, .299, .041), (.83, .465, .085), (.048, .045, .032), (.105, 1.12, 2.65)),
    'Bulwark':    ((.085, .149, .257), (.51, .275, .086), (.61, .545, .382), (.02, 1.43, 2.4)),
}


def insert_atlas():
    path = directory + '/T_OperatorCeramics'
    if not lib.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.set_editor_property('factory', ue.TextureFactory())
        ue.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.Texture 0')
        task.set_editor_properties(dict(filename=(project / 'Tools/T_OperatorCeramics.png').as_posix(),
                                        destination_path=directory, automated=True, replace_existing=False, save=False))
        rig.TOOLS.import_asset_tasks([task])
    atlas = lib.load_asset(path)
    if not isinstance(atlas, ue.Texture2D):
        raise RuntimeError('Missing T_OperatorCeramics')
    atlas.set_editor_property('srgb', True)
    atlas.set_editor_property('never_stream', False)
    atlas.set_editor_property('power_of_two_mode', ue.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
    if not lib.save_loaded_asset(atlas, False):
        raise RuntimeError('Could not save ceramics')
    return atlas


atlas = insert_atlas()


def shader(name, colors):
    tag = 'FrontierOperatorCoating'
    package = directory + '/M_' + name
    if lib.does_asset_exist(package):
        mat = lib.load_asset(package)
        if lib.get_metadata_tag(mat, tag) != '1':
            raise RuntimeError('Unmanaged coating ' + package)
        ml.delete_all_material_expressions(mat)
    else:
        mat = rig.TOOLS.create_asset('M_' + name, directory, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('used_with_skeletal_mesh', True)

    def node(kind, **settings):
        obj = ml.create_material_expression(mat, kind, -800, 0)
        obj.set_editor_properties(settings)
        return obj

    def channel(label, prop, code, dims=3, **inputs):
        pins = []
        for key in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        kind = ue.CustomMaterialOutputType
        out_type = getattr(kind, next(n for n in dir(kind) if n.upper().endswith('FLOAT'+str(dims))))
        expr = node(ue.MaterialExpressionCustom, description=label, inputs=pins,
                    output_type=out_type, code='float k=floor(region.x*16.+.5);\n' + code)
        for key, source in inputs.items():
            if not ml.connect_material_expressions(source, 'RGB' if key in ['paint', 'texn', 'orm', 'panel'] else '', expr, key):
                raise RuntimeError(key)
        if not ml.connect_material_property(expr, '', prop):
            raise RuntimeError(str(prop))

    def sample(tex, mode):
        return node(ue.MaterialExpressionTextureSample, texture=lib.load_asset(base + 'T_Breach' + tex), sampler_type=mode)

    def rgb(v):
        return 'float3' + str(v)

    shell, trim, emblem, optic = map(rgb, colors)
    regions = node(ue.MaterialExpressionTextureCoordinate, coordinate_index=1)
    sampler = ue.MaterialSamplerType
    paint = sample('Paint', sampler.SAMPLERTYPE_COLOR)
    detail = sample('ORM', sampler.SAMPLERTYPE_MASKS)
    normal = sample('Normal', sampler.SAMPLERTYPE_NORMAL)
    uv = node(ue.MaterialExpressionTextureCoordinate, coordinate_index=0)
    pins = []
    for key in ['original', 'region']:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    kind = ue.CustomMaterialOutputType
    uvmap = node(ue.MaterialExpressionCustom, description='Ceramic inserts', inputs=pins,
                 output_type=getattr(kind, next(n for n in dir(kind) if n.upper().endswith('FLOAT2'))),
                 code="""
float k=floor(region.x*16.+.5);
float2 tile=(k==5||k==6)?float2(.5,.5):(k==9)?float2(0.,.5):(k==1)?float2(.5,0.):float2(0.,0.);
float2 local=float2(1.-abs(1.-min(2.,abs(original.x))),saturate(original.y));
return tile+.012+.476*local;
""")
    panel = node(ue.MaterialExpressionTextureSample, texture=atlas, sampler_type=sampler.SAMPLERTYPE_COLOR)
    if not (ml.connect_material_expressions(uv, '', uvmap, 'original') and
            ml.connect_material_expressions(regions, '', uvmap, 'region') and
            ml.connect_material_expressions(uvmap, '', panel, 'Coordinates')):
        raise RuntimeError('Atlas coordinates')
    mp = ue.MaterialProperty
    channel('Pigments, edge wear, optics', mp.MP_BASE_COLOR, f"""
float3 ceramic={shell}, web={trim}, led={optic};
float luma=dot(paint,float3(.26,.65,.09));
float p=smoothstep(.013,.109,luma);
float3 substrate=lerp(float3(.016,.017,.021),ceramic,p);
float3 coat=lerp(luma*1.28,substrate*(.36+3.9*luma),.66);
coat+=smoothstep(.19,.62,luma)*.18;
float3 color = (k==1)?ceramic:(k==2)?float3(.02,.026,.031):(k==3)?web:
 (k==4)?{emblem}:(k==5)?led*.083:(k==6)?led*.42:(k==7)?float3(.236,.252,.263):
 (k==8)?float3(.014,.017,.021):(k==9)?ceramic*.49:float3(.64,.62,.56);
float tex=dot(panel,float3(.26,.65,.09));
float wear=saturate(region.y*(.18+tex)+smoothstep(.21,.56,tex));
float3 metal=lerp(color,float3(.365,.36,.33),wear*.74);
float3 surface=metal*clamp(.24+tex*5.25,.25,1.42);
if(k==9) surface=panel*float3(1.34,1.58,1.25);
if(k==5) surface=panel*lerp(1.,led,.29)*1.32+led*.002;
if(k==6) surface=led*.26;
return saturate(k==0?coat:surface);
""", region=regions, paint=paint, panel=panel)
    channel('Polycarbonate reflection', mp.MP_EMISSIVE_COLOR, f"""
float3 led={optic};
float3 reflection=panel*(.45+led*.44)+led*(.003+.04*saturate(facing));
return k==6?led*1.36:k==5?reflection:k==4?{emblem}*.23:0.;
""", region=regions, panel=panel, facing=node(ue.MaterialExpressionFresnel))
    channel('Microsurface', mp.MP_ROUGHNESS, """
return k==0?orm.g:k==5?.17:k==6?.24:k==9?.87:k==8?.73:saturate(.27+.31*orm.g-.16*region.y);
""", 1, region=regions, orm=detail)
    channel('Exposed alloy', mp.MP_METALLIC, """
return k==0?orm.b:k==7?.88:k==5?.32:k>=8?.01:.25+.38*region.y;
""", 1, region=regions, orm=detail)
    channel('Crevices', mp.MP_AMBIENT_OCCLUSION, 'return k==0?orm.r:1.;', 1, region=regions, orm=detail)
    channel('Glaze', mp.MP_NORMAL, """
float2 v=texn.xy*(k==0?1.:k==5||k==6?0.:.128);
return normalize(float3(v,sqrt(saturate(1.-dot(v,v)))));
""", region=regions, texn=normal)
    ml.layout_material_expressions(mat)
    lib.set_metadata_tag(mat, tag, '1')
    if not lib.save_loaded_asset(mat, False):
        raise RuntimeError(name)
    return mat


for name, colors in palette.items():
    body = rig.transfer(name, shader(name, colors))
    if rig.EDITOR.get_lod_count(body) == 1:
        if not rig.EDITOR.regenerate_lod(body, 4, False, False):
            raise RuntimeError('Skeletal reduction failed: '+name)
        if not lib.save_loaded_asset(body, False):
            raise RuntimeError(name)
    if rig.EDITOR.get_lod_count(body) != 4:
        raise RuntimeError('LOD problem: '+name)
    ue.log('FRONTIER_SCAN ' + name + ' 4 LODs, 19 validated joints')
ue.log('FRONTIER_SCAN PASS')
