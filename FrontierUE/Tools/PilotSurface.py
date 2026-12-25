"""Build two PBR surface graphs. Run PilotSurface.cjs first, then UE's Python commandlet."""
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
folder = '/Game/Frontier/Surfaces'
lib = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
ml = ue.MaterialEditingLibrary
tag = 'FrontierOperatorSurface'


def save(asset):
    lib.set_metadata_tag(asset, tag, '1')
    if not lib.save_loaded_asset(asset, False):
        raise RuntimeError(asset.get_name())


def existing(name):
    path = folder + '/' + name
    if not lib.does_asset_exist(path):
        return None
    obj = lib.load_asset(path)
    if not obj or lib.get_metadata_tag(obj, tag) != '1':
        raise RuntimeError('Unrecognized existing asset ' + path)
    return obj


def bake_map():
    name = 'T_OperatorWear'
    source = root / 'PilotSurface' / (name + '.tga')
    if not source.is_file():
        raise RuntimeError('Run node Tools/PilotSurface.cjs')
    existing(name)
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=folder,
                           automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    tex = lib.load_asset(folder + '/' + name)
    if not isinstance(tex, ue.Texture2D):
        raise RuntimeError('Missing packed material texture')
    tex.set_editor_property('srgb', False)
    tex.set_editor_property('compression_settings', ue.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property('never_stream', False)
    save(tex)
    return tex


def graph(detail, skinned):
    name = 'M_OperatorTextile' if skinned else 'M_OperatorAlloy'
    mat = existing(name)
    if mat:
        ml.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    if skinned:
        mat.set_editor_property('used_with_skeletal_mesh', True)

    def node(kind, x, y, **settings):
        obj = ml.create_material_expression(mat, kind, x, y)
        for key, value in settings.items():
            obj.set_editor_property(key, value)
        return obj

    def connect(src, channel, dest, pin):
        if not ml.connect_material_expressions(src, channel, dest, pin):
            raise RuntimeError('Bad pin ' + pin + ' in ' + name)

    def output(expr, prop):
        if not ml.connect_material_property(expr, '', prop):
            raise RuntimeError(str(prop))

    tiling = 5.5 if skinned else 1.0
    uv = node(ue.MaterialExpressionTextureCoordinate, -1880, 130, u_tiling=tiling, v_tiling=tiling)
    packed = node(ue.MaterialExpressionTextureSample, -1500, 140,
                  texture=detail, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
    connect(uv, '', packed, 'UVs')
    if skinned:
        base = node(ue.MaterialExpressionTextureSampleParameter2D, -1550, -350,
                    texture=lib.load_asset('/Game/Frontier/Textures/ScoutViews'), parameter_name='SuitAlbedo')
        strength = node(ue.MaterialExpressionScalarParameter, -1500, -530,
                        parameter_name='SuitGain', default_value=1.25)
        pigment = node(ue.MaterialExpressionMultiply, -1150, -350)
        connect(base, 'RGB', pigment, 'A')
        connect(strength, '', pigment, 'B')
        grade = (node(ue.MaterialExpressionConstant, -1170, 0, r=.37), '')
    else:
        pigment = node(ue.MaterialExpressionVertexColor, -1200, -360)
        grade = (pigment, 'A')

    common = """
float metal = saturate((finishClass - .12) * 1.78);
float edge = saturate((finishClass - .63) * 3.2);
float variation = detailValue.b - .5;
float wear = saturate(cutDepth*(.52+1.05*edge) + edge*saturate(variation*3.1-.12)) * metal;
"""

    def custom(label, y, code, dim):
        kind = ue.CustomMaterialOutputType
        out_type = getattr(kind, next(n for n in dir(kind) if n.upper().endswith('FLOAT'+str(dim))))
        args = [('paintColor', pigment, 'RGB' if not skinned else ''), ('finishClass', *grade),
                ('detailValue', packed, 'RGB'), ('cutDepth', packed, 'A')]
        inputs = []
        for key, _, _ in args:
            pin = ue.CustomInput()
            pin.set_editor_property('input_name', key)
            inputs.append(pin)
        expr = node(ue.MaterialExpressionCustom, -690, y, description=label,
                    inputs=inputs, output_type=out_type, code=common + code)
        for key, obj, channel in args:
            connect(obj, channel, expr, key)
        return expr

    mp = ue.MaterialProperty
    # Keep authored paint and team colours. Edge wear progressively reveals
    # the cooler alloy, with softer diffuse and specular response on cloth.
    output(custom('Pigment and abrasion', -720, """
float3 enamel = paintColor * max(.38, .84 + variation*.97);
float3 exposed = lerp(enamel, float3(.39,.405,.41), .58);
return saturate(lerp(enamel, exposed, wear));
""", 3), mp.MP_BASE_COLOR)
    output(custom('Microsurface', -320, """
float2 xy = (detailValue.rg-.5)*lerp(.54,.91,metal);
return normalize(float3(xy,1.0));
""", 3), mp.MP_NORMAL)
    output(custom('Surface roughness', 65, """
return clamp(.84 - .33*metal + .48*variation - .18*wear - .10*edge, .22, .94);
""", 1), mp.MP_ROUGHNESS)
    output(custom('Exposed metal', 450, """
return saturate(.03 + metal*(.23+.28*edge) + .64*wear);
""", 1), mp.MP_METALLIC)
    output(custom('Dielectric reflection', 820, """
return lerp(.24,.51,metal);
""", 1), mp.MP_SPECULAR)
    ml.layout_material_expressions(mat)
    # Save the graph headlessly. The rendered editor pass and cook compile it.
    save(mat)
    ue.log('FRONTIER_SURFACE saved ' + name)


texture = bake_map()
graph(texture, False)
graph(texture, True)
ue.log('FRONTIER_SURFACE PASS')
