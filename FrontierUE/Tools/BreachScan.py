"""Import Taran and the three original PBR channels from BreachScan.cjs into UE."""
import sys
from pathlib import Path
import unreal as ue

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
sys.path.insert(0, str(project / 'Tools'))
import ImportRigged as rig

source = project / 'Saved/Meshes/Rigged'
path = '/Game/Frontier/Skinned/BreachMaterials'
lib = ue.EditorAssetLibrary
ml = ue.MaterialEditingLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
tag = 'FrontierBreachShader'


def managed(name):
    target = path + '/' + name
    if not lib.does_asset_exist(target):
        return None
    existing = lib.load_asset(target)
    if lib.get_metadata_tag(existing, tag) != '1':
        raise ValueError('Unmanaged package ' + target)
    return existing


def persist(asset):
    lib.set_metadata_tag(asset, tag, '1')
    if not lib.save_loaded_asset(asset, False):
        raise RuntimeError(asset.get_name())


def texture(filename, compression, srgb=False, flip=False):
    name = Path(filename).stem
    tex = managed(name)
    if not tex:
        task = ue.AssetImportTask()
        task.set_editor_properties(dict(filename=(source / filename).as_posix(), destination_path=path,
                                        automated=True, replace_existing=False, save=False))
        tools.import_asset_tasks([task])
        tex = lib.load_asset(path + '/' + name)
    if not isinstance(tex, ue.Texture2D):
        raise ValueError(name)
    tex.set_editor_property('compression_settings', compression)
    tex.set_editor_property('srgb', srgb)
    tex.set_editor_property('flip_green_channel', flip)
    tex.set_editor_property('never_stream', False)
    persist(tex)
    return tex


def shader():
    tc = ue.TextureCompressionSettings
    paint = texture('T_BreachPaint.jpg', tc.TC_DEFAULT, True)
    orm = texture('T_BreachORM.jpg', tc.TC_MASKS)
    normal = texture('T_BreachNormal.png', tc.TC_NORMALMAP, False, True)
    name = 'M_BreachCeramic'
    mat = managed(name)
    if mat:
        ml.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, path, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('used_with_skeletal_mesh', True)

    def node(kind, x, y, **settings):
        obj = ml.create_material_expression(mat, kind, x, y)
        for key, value in settings.items():
            obj.set_editor_property(key, value)
        return obj

    def link(item, channel, dest, pin):
        if not ml.connect_material_expressions(item, channel, dest, pin):
            raise RuntimeError(pin)

    def emit(item, channel, prop):
        if not ml.connect_material_property(item, channel, prop):
            raise RuntimeError(str(prop))

    def custom(label, y, code):
        kind = ue.CustomMaterialOutputType
        out_type = getattr(kind, next(n for n in dir(kind) if n.upper().endswith('FLOAT3')))
        inp = ue.CustomInput()
        inp.set_editor_property('input_name', 'suitRGB')
        expr = node(ue.MaterialExpressionCustom, -500, y, description=label,
                    inputs=[inp], output_type=out_type, code=code)
        link(color, 'RGB', expr, 'suitRGB')
        return expr

    sampler = ue.MaterialSamplerType
    color = node(ue.MaterialExpressionTextureSample, -1000, -340, texture=paint, sampler_type=sampler.SAMPLERTYPE_COLOR)
    detail = node(ue.MaterialExpressionTextureSample, -1000, 60, texture=orm, sampler_type=sampler.SAMPLERTYPE_MASKS)
    surface = node(ue.MaterialExpressionTextureSample, -1000, 490, texture=normal, sampler_type=sampler.SAMPLERTYPE_NORMAL)
    mp = ue.MaterialProperty
    emit(custom('Ceramic and ballistic weave', -470, 'return saturate(suitRGB*1.50);'), '', mp.MP_BASE_COLOR)
    emit(custom('Amber polarizer', -80, """
float glass = smoothstep(.19,.62,suitRGB.r)*saturate((suitRGB.r-suitRGB.g*2.7)*5.)*
    smoothstep(.015,.095,suitRGB.g)*(1.-smoothstep(.015,.055,suitRGB.b));
return suitRGB*glass*1.35;
"""), '', mp.MP_EMISSIVE_COLOR)
    emit(detail, 'R', mp.MP_AMBIENT_OCCLUSION)
    emit(detail, 'G', mp.MP_ROUGHNESS)
    emit(detail, 'B', mp.MP_METALLIC)
    emit(surface, 'RGB', mp.MP_NORMAL)
    ml.layout_material_expressions(mat)
    persist(mat)
    return mat


body = rig.transfer('Breacher', shader())
ue.log('FRONTIER_SCAN imported ' + body.get_path_name())
if rig.EDITOR.get_lod_count(body) == 1:
    if not rig.EDITOR.regenerate_lod(body, 4, False, False):
        raise RuntimeError('Skeletal reduction failed')
    if not lib.save_loaded_asset(body, False):
        raise RuntimeError('Cannot save reduced LODs')
if rig.EDITOR.get_lod_count(body) != 4:
    raise RuntimeError('Expected four LODs')
for index in range(4):
    ue.log('FRONTIER_SCAN lod ' + str(index) + ' ' + str(rig.EDITOR.get_lod_properties(body, index)))
ue.log('FRONTIER_SCAN PASS')
