"""Frontier UE commandlet. Apply after building the original art graphs.
Source PNGs are only needed on first import. Later runs use the packaged textures.
"""
from pathlib import Path
import os
import unreal as u

a, m, p = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.MaterialProperty
tools = u.AssetToolsHelpers.get_asset_tools()
root = '/Game/Frontier/'
folder = root+'Surfaces/'
source = Path(os.environ.get('FRONTIER_FINISH_SOURCE') or Path(__file__).resolve().parents[1]/'Saved'/'WindowsQA'/'Focus11')


def texture(stem):
    imported = not a.does_asset_exist(folder+stem)
    if imported:
        filename = source/(stem+'.png')
        assert filename.is_file(), filename
        u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.Texture 0')
        task = u.AssetImportTask()
        for key, value in dict(factory=u.TextureFactory(), filename=str(filename), destination_path=folder[:-1],
                               replace_existing=False, automated=True, save=False).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
        tex = a.load_asset(folder+stem)
        assert isinstance(tex,u.Texture2D)
        for key, value in dict(srgb=True, power_of_two_mode=u.TexturePowerOfTwoSetting.RESIZE_TO_SPECIFIC_RESOLUTION,
                               resize_during_build_x=1024, resize_during_build_y=1024,
                               mip_gen_settings=u.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP,
                               address_x=u.TextureAddress.TA_MIRROR).items():
            tex.set_editor_property(key, value)
        tex.get_editor_property('asset_import_data').scripted_add_filename(filename.name,0,'')
    else:
        tex = a.load_asset(folder+stem)
    # Non-power-of-two source PNGs can be imported as uncompressed editor icons.
    # Request ETC2 RGB after the 1024x1024 build resize, without an unused alpha.
    if (imported or tex.get_editor_property('compression_settings')!=u.TextureCompressionSettings.TC_DEFAULT
            or not tex.get_editor_property('compression_no_alpha')):
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
        tex.set_editor_property('compression_no_alpha',True)
        assert a.save_loaded_asset(tex,False)
    return tex


abrasion = texture('T_FrontierAbrasion')
seepage = texture('T_FrontierSeepage')
if not a.does_asset_exist(folder+'M_StationWear'):
    assert a.duplicate_asset(folder+'M_OperatorAlloy',folder+'M_StationWear')


def node(kind, **values):
    expr = m.create_material_expression(mat,kind,-600,300)
    for k,v in values.items():
        expr.set_editor_property(k,v)
    return expr


def custom(title, code, dim, **args):
    pins = []
    for name in args:
        pin = u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    kind = getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim))
    result = node(u.MaterialExpressionCustom, description=title, inputs=pins, code=code, output_type=kind)
    for name, value in args.items():
        expr, slot = value if isinstance(value,tuple) else (value,'')
        assert m.connect_material_expressions(expr,slot,result,name), name
    return result


def output(expr, target):
    assert m.connect_material_property(expr,'',target), target


def channel(src, alpha=False):
    mask = node(u.MaterialExpressionComponentMask,r=not alpha,g=not alpha,b=not alpha,a=alpha)
    assert m.connect_material_expressions(src,'',mask,'Input')
    return mask


def input_at(prop):
    n = m.get_material_property_input_node(mat,prop)
    if n is None:
        return None
    return (n,str(m.get_material_property_input_node_output_name(mat,prop)))


# 3 samples, world scale in metres. Macro breakup is independent of panel UVs.
# Project drips down walls, chips across deck plates. No new mesh passes.
wear = """
float3 pfP=pfWorld.xyz*.01;
float3 pfN=abs(pfNormal.xyz);
float pfUp=smoothstep(.55,.88,pfN.z);
float2 pfSide=float2(pfN.x>pfN.y ? pfP.y : pfP.x,-pfP.z);
float2 pfCoord=lerp(pfSide,pfP.xy,pfUp);
float3 pfFlat=Texture2DSample(pfScars,pfScarsSampler,pfP.xy*.304+float2(.21,.41)).rgb;
float3 pfWall=Texture2DSample(pfRuns,pfRunsSampler,pfSide*float2(.247,.268)+float2(.4,.13)).rgb;
float3 pfMark=lerp(pfWall,pfFlat,pfUp);
float2 pfLarge=float2(dot(pfCoord,float2(.072,.044)),dot(pfCoord,float2(-.037,.091)));
float pfDust=Texture2DSample(pfScars,pfScarsSampler,pfLarge+.18).g;
float pfHeel=(1.-pfUp)*saturate(1.-abs(pfP.z)*1.95);
float pfMetal=smoothstep(.29,.57,pfLayer);
float pfScale=clamp(.87+(.52-pfDust)*1.43+.22*pfHeel,.54,1.);
float pfRust=saturate((pfMark.r-pfMark.b-.023)*7.5)*pfMetal;
float pfPit=saturate((.37-pfMark.g)*5.);
float pfChip=saturate((pfMark.g-.61)*5.);
float pfGrain=clamp(-.48+2.55*pfMark.g+.64*(pfDust-.52)-.49*pfHeel,.11,1.21);
float3 pfTint=pfPaint.rgb*pfGrain;
pfTint=lerp(pfTint,float3(.063,.042,.026),pfPit*pfMetal*.57);
pfTint=lerp(pfTint,float3(.129,.051,.021)*(.43+pfMark.r),pfRust*.91);
pfTint=lerp(pfTint,float3(.225,.227,.221),pfChip*.39*pfMetal);
pfTint+=float3(.025,.019,.012)*saturate((.52-pfDust)*3.2+pfHeel)*(.3+.7*pfUp);
float pfFinish=clamp(pfGloss+.23*pfRust+.18*pfPit-.21*pfChip+.12*(.54-pfDust),.24,.96);
return float4(lerp(pfPaint.rgb,pfTint,pfScale),lerp(pfGloss,pfFinish,pfScale));
"""
# Diffuse bounce for mobile's single-key path. Preserve the existing luminous
# details. Direction and facing modulate the fill to keep the silhouette legible.
bounce = """
float pfFace=saturate(dot(pfNormal.xyz,pfEye.xyz));
float pfSky=saturate(.47+.53*pfNormal.z);
float pfEdge=(1.-pfFace)*(1.-pfFace);
float3 pfDiffuse=saturate(pfPaint.rgb);
float3 pfSoft=sqrt(pfDiffuse);
float3 pfEnv=lerp(float3(1.,.876,.772),float3(.81,.914,1.),pfSky);
float3 pfFill=pfDiffuse*(.066+.082*pfSky+.065*pfFace)+.064*pfSoft;
pfFill=(pfFill+(.0027+.01*pfEdge)*(.44+.56*pfSky))*pfEnv;
return pfOriginal + pfFill*pfStrength;
"""
world = ['Surfaces/M_StationWear','Surfaces/M_Voyage','MapOne/M_DockFloor','MapOne/M_Ship']
actors = ['Skinned/Coatings/M_'+name for name in ('Vanguard','Bulwark','Relay','Lifeline','Pathfinder')]
actors += ['Skinned/BreachMaterials/M_BreachCeramic','Pilots/M_Armor','Surfaces/M_FieldPlate',
           'Surfaces/M_FieldWeapon','Surfaces/M_OperatorAlloy','Surfaces/M_OperatorTextile','Surfaces/M_DeckDetail']
for name in world+actors:
    mat = a.load_asset(root+name)
    assert mat, name
    base = input_at(p.MP_BASE_COLOR)
    glow = input_at(p.MP_EMISSIVE_COLOR)
    if glow and isinstance(glow[0],u.MaterialExpressionCustom) and str(glow[0].get_editor_property('description')).startswith('Frontier 11 '):
        if name in world:
            dirt=m.get_inputs_for_material_expression(mat,base[0])[0]
            assert isinstance(dirt,u.MaterialExpressionCustom)
            if dirt.get_editor_property('code') != wear:
                dirt.set_editor_property('code',wear)
                assert a.save_loaded_asset(mat,False)
                u.log('FRONTIER_LIGHT refined '+name)
        u.log('FRONTIER_LIGHT existing '+name)
        continue
    normal = node(u.MaterialExpressionPixelNormalWS)
    if name in world:
        layer = ((node(u.MaterialExpressionVertexColor),'A') if name.endswith('StationWear')
                 else node(u.MaterialExpressionConstant,r=1.))
        dirt = custom('Scratches, oxide, water tracks',wear,4,pfNormal=normal,pfLayer=layer,
                      pfPaint=base,pfGloss=input_at(p.MP_ROUGHNESS),pfWorld=node(u.MaterialExpressionWorldPosition),
                      pfScars=node(u.MaterialExpressionTextureObject,texture=abrasion),
                      pfRuns=node(u.MaterialExpressionTextureObject,texture=seepage))
        worn = channel(dirt)
        output(worn,p.MP_BASE_COLOR)
        output(channel(dirt,True),p.MP_ROUGHNESS)
        indirect = custom('Frontier 11 ambient',
                          'return pfLamp*.74 + pfPanel.rgb*'+('.035;' if glow else '.102;'),3,
                          pfLamp=glow or node(u.MaterialExpressionConstant,r=0.),pfPanel=worn)
    else:
        strength = .69 if glow else 1.
        indirect = custom('Frontier 11 bounce',bounce,3,pfNormal=normal,pfEye=node(u.MaterialExpressionCameraVectorWS),
                          pfPaint=base,pfOriginal=glow or node(u.MaterialExpressionConstant,r=0.),
                          pfStrength=node(u.MaterialExpressionConstant,r=strength))
    output(indirect,p.MP_EMISSIVE_COLOR)
    m.layout_material_expressions(mat)
    assert a.save_loaded_asset(mat,False)
    u.log('FRONTIER_LIGHT saved '+name)
