"""Generate new, separately named UE packages from the project's authored surfaces.
Called by BuildRelief.cmd in a fresh editor process after the C++ atlas bake.
"""
from pathlib import Path
import unreal as ue

lib = ue.EditorAssetLibrary
ml = ue.MaterialEditingLibrary
mp = ue.MaterialProperty
target = '/Game/Frontier/Surfaces/Relief'
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / 'Relief'
tag = 'FrontierRelief'
revision = '1'
maps = ('Machined', 'Woven', 'Shale', 'Carapace', 'Deck', 'Ice')
# Material, source, tile, detail repeats per local UV interval, normal strength,
# proportion of the new roughness, exposed metal weight. No world-space sliding.
definitions = [
    ('Receiver', 'Surfaces/M_FieldPlate', 'Machined', 1.65, 3.2, .60, .35),
    ('Actuator', 'Surfaces/M_FieldPlate', 'Machined', 1.42, 3.1, .61, .38),
    ('Chitin', 'Surfaces/M_FieldPlate', 'Carapace', .68, 3.4, .82, -.92),
    ('Alloy', 'Surfaces/M_OperatorAlloy', 'Machined', 1.44, 3.2, .47, .24),
    ('Vehicle', 'Surfaces/M_DeckDetail', 'Machined', .71, 3.2, .57, .27),
    ('Armour', 'Pilots/M_Armor', 'Machined', .032, 2.8, .53, .24),
    ('Deck', 'Surfaces/M_StationWear', 'Deck', .78, 3.6, .69, .31),
    ('Dry', 'Surfaces/M_StationWear', 'Shale', .95, 3.5, .76, -.86),
    ('Frost', 'Surfaces/M_StationWear', 'Ice', .83, 3.3, .81, -.93),
    ('Orbital', 'Surfaces/M_Voyage', 'Deck', .68, 3.2, .62, .32),
    ('Ground', 'Surfaces/M_ColonyDetail', 'Shale', .87, 3.0, .74, -.79),
    ('Dock', 'MapOne/M_Dock', 'Machined', 2.1, 2.9, .51, .18),
    ('DockFloor', 'MapOne/M_DockFloor', 'Deck', 1.4, 3.0, .68, .28),
    ('Ship', 'MapOne/M_Ship', 'Machined', 3.7, 2.6, .48, .24),
]
for role in ('Pathfinder', 'Vanguard', 'Lifeline', 'Relay', 'Bulwark', 'Breacher'):
    origin = 'Skinned/BreachMaterials/M_BreachCeramic' if role == 'Breacher' else 'Skinned/Coatings/M_' + role
    definitions.append((role, origin, 'Woven', 4.0, 2.6, .39, .03))


def check(ok, message):
    if not ok:
        raise RuntimeError('FRONTIER_RELIEF ' + message)
    return ok


def safe_existing(path, cls):
    if not lib.does_asset_exist(path):
        return None
    obj = lib.load_asset(path)
    check(isinstance(obj, cls) and lib.get_metadata_tag(obj, tag) == revision, 'foreign package ' + path)
    return obj


def save(obj):
    lib.set_metadata_tag(obj, tag, revision)
    check(lib.save_loaded_asset(obj, False), 'save ' + obj.get_name())


def texture(key):
    name = 'T_PF_' + key
    path = target + '/' + name
    # The revision is immutable. It is safe to use the same build on a second machine.
    existing = safe_existing(path, ue.Texture2D)
    if existing:
        return existing
    task = ue.AssetImportTask()
    for prop, value in dict(filename=str(source / (name + '.tga')), factory=ue.TextureFactory(),
                            destination_path=target, automated=True, replace_existing=False, save=False).items():
        task.set_editor_property(prop, value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = lib.load_asset(path)
    check(isinstance(tex, ue.Texture2D), 'texture import ' + path)
    tex.set_editor_property('srgb', False)
    tex.set_editor_property('compression_settings', ue.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property('compression_no_alpha', False)
    tex.set_editor_property('never_stream', False)
    tex.set_editor_property('address_x', ue.TextureAddress.TA_WRAP)
    tex.set_editor_property('address_y', ue.TextureAddress.TA_WRAP)
    save(tex)
    return tex


def build(name, base, tile, repeat, depth, roughness, metal):
    path = target + '/M_PF_' + name
    if safe_existing(path, ue.Material):
        return
    mat = check(lib.duplicate_asset('/Game/Frontier/' + base, path), 'duplicate ' + path)

    def node(kind, **values):
        out = check(ml.create_material_expression(mat, kind, -1100, 230), 'node ' + name)
        for k, v in values.items():
            out.set_editor_property(k, v)
        return out

    def wire(link, dest, slot):
        check(ml.connect_material_expressions(link[0], link[1], dest, slot), 'pin ' + name + '.' + slot)

    def original(prop, default):
        previous = ml.get_material_property_input_node(mat, prop)
        if previous:
            return previous, str(ml.get_material_property_input_node_output_name(mat, prop))
        if default is None:
            raise RuntimeError('Missing source colour in ' + base)
        if isinstance(default, tuple):
            return node(ue.MaterialExpressionConstant3Vector, constant=ue.LinearColor(*default, 1.)), ''
        return node(ue.MaterialExpressionConstant, r=default), ''

    def output(label, prop, width, body, **inputs):
        pins = []
        for field in inputs:
            part = ue.CustomInput()
            part.set_editor_property('input_name', field)
            pins.append(part)
        enum = ue.CustomMaterialOutputType
        dim = getattr(enum, next(x for x in dir(enum) if x.upper().endswith('FLOAT' + str(width))))
        expr = node(ue.MaterialExpressionCustom, description='PF Relief ' + label,
                    inputs=pins, output_type=dim, code=body)
        for key, link in inputs.items():
            wire(link, expr, key)
        check(ml.connect_material_property(expr, '', prop), 'output ' + label)

    def lookup(key, scale):
        uv = node(ue.MaterialExpressionTextureCoordinate, coordinate_index=0, u_tiling=scale, v_tiling=scale)
        t = node(ue.MaterialExpressionTextureSample, texture=tiles[key],
                 sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS)
        if not ml.connect_material_expressions(uv, '', t, 'UVs'):
            wire((uv, ''), t, 'Coordinates')
        return t

    # Read all parent outputs once, before rewiring. The original emissive
    # branch stays intact, including optics and readable combat warnings.
    base_rgb = original(mp.MP_BASE_COLOR, None)
    base_rough = original(mp.MP_ROUGHNESS, .52)
    base_metal = original(mp.MP_METALLIC, .0)
    base_normal = original(mp.MP_NORMAL, (0., 0., 1.))
    base_ao = original(mp.MP_AMBIENT_OCCLUSION, 1.)
    fine = lookup(tile, repeat)
    blend = None
    if name in ('Dry', 'Frost', 'Deck', 'Orbital'):
        # The map survey puts a lithology / alloy code in the vertex alpha.
        # Engineered fittings retain machining even inside sand or snow.
        mix = node(ue.MaterialExpressionVertexColor)
        secondary = lookup('Machined', repeat * 2.91)
        blend = 'smoothstep(.42,.69,pfRegion)'
        mask = (mix, 'A')
    elif tile == 'Woven':
        # The six operator rigs encode their optical, ceramic and textile
        # regions in UV1. Never print a weave over the helmet visor.
        mix = node(ue.MaterialExpressionTextureCoordinate, coordinate_index=1)
        secondary = lookup('Machined', repeat * .67)
        blend = '(pfPart==0. || pfPart==3. || pfPart==9.) ? 0. : 1.'
        mask = (mix, '')

    inputs = dict(pfTile=(fine, 'RGB'), pfWear=(fine, 'A'))
    code = 'float4 pfD=float4(pfTile.rgb,pfWear);\nfloat pfFade=1.;\n'
    if blend:
        inputs.update(pfOther=(secondary, 'RGB'), pfOtherWear=(secondary, 'A'), pfRegion=mask)
        if tile == 'Woven':
            code += 'float pfPart=floor(pfRegion.x*16.+.5); pfFade=(pfPart==5. || pfPart==6.) ? 0. : .87;\n'
        code += 'float pfMix=' + blend + ';\npfD=lerp(pfD,float4(pfOther.rgb,pfOtherWear),pfMix);\n'
    strength = '.49' if tile == 'Woven' else '.88'
    output('albedo', mp.MP_BASE_COLOR, 3, code + f"""
float3 pfAlbedo=pfBase.rgb*clamp(.38+1.26*pfD.b,.20,1.36);
return saturate(lerp(pfBase.rgb,pfAlbedo,pfFade*{strength}));""", pfBase=base_rgb, **inputs)
    output('normal', mp.MP_NORMAL, 3, code + f"""
float3 pfSlope=normalize(float3((pfD.rg-.5)*{depth}*pfFade,1.));
float3 pfAxis=pfOld.xyz+float3(0.,0.,1.);
float3 pfLocal=pfSlope*float3(-1.,-1.,1.);
return normalize(pfAxis*dot(pfAxis,pfLocal)/max(pfAxis.z,.001)-pfLocal);""", pfOld=base_normal, **inputs)
    output('roughness', mp.MP_ROUGHNESS, 1, code + f"""
return clamp(lerp(pfPrevious,.15+.70*pfD.a,pfFade*{roughness}),.11,.965);""", pfPrevious=base_rough, **inputs)
    response = f'pfMetal*{1.+metal}' if metal < 0 else f'pfMetal+(1.-pfMetal)*(1.-pfD.a)*{metal}'
    if name in ('Dry', 'Frost'):
        response = f'lerp({response},pfMetal+.18*(1.-pfMetal),pfMix)'
    output('metal', mp.MP_METALLIC, 1, code + f"""
return saturate(lerp(pfMetal,{response},pfFade));""", pfMetal=base_metal, **inputs)
    output('cavities', mp.MP_AMBIENT_OCCLUSION, 1, code + """
return saturate(pfAmbient*lerp(1.,.72+.28*smoothstep(.15,.55,pfD.b),pfFade));""", pfAmbient=base_ao, **inputs)
    ml.layout_material_expressions(mat)
    ml.recompile_material(mat)
    save(mat)


# Avoid partially baking a project with missing survey materials or inputs.
for key in maps:
    path = source / ('T_PF_' + key + '.tga')
    check(path.is_file() and path.stat().st_size == 18 + 4 * 2048**2, 'missing bake ' + str(path))
for label, parent, *_ in definitions:
    check(isinstance(lib.load_asset('/Game/Frontier/' + parent), ue.Material), 'missing parent ' + parent)
    safe_existing(target + '/M_PF_' + label, ue.Material)
if not lib.does_directory_exist(target):
    check(lib.make_directory(target), 'create folder')
ue.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.Texture 0')
tiles = {key: texture(key) for key in maps}
for item in definitions:
    build(*item)
for label, *_ in definitions:
    check(safe_existing(target + '/M_PF_' + label, ue.Material), 'readback ' + label)
ue.log(f'FRONTIER_RELIEF PASS maps={len(tiles)} materials={len(definitions)}')
