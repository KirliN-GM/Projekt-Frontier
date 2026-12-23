"""Build the two native UE equipment shaders. No changes to the Unity atlases."""
import unreal as ue
ml = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
folder = '/Game/Frontier/Surfaces'


def build(name, atlas):
    path = folder + '/' + name
    if assets.does_asset_exist(path):
        material = assets.load_asset(path)
        if assets.get_metadata_tag(material, 'FrontierSurface') != '7':
            raise RuntimeError("Unexpected existing material " + path)
        return
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,ue.Material,ue.MaterialFactoryNew())
    def node(kind, x, y, **settings):
        expr = ml.create_material_expression(material, kind, x, y)
        for key, value in settings.items():
            expr.set_editor_property(key, value)
        return expr
    def wire(src, channel, target, label):
        if not ml.connect_material_expressions(src,channel,target,label):
            raise RuntimeError("Invalid input " + label)
    def use(src, prop):
        if not ml.connect_material_property(src, '', prop):
            raise RuntimeError("Invalid output " + str(prop))
    def sample(key, y):
        image = assets.load_asset('/Game/Frontier/Textures/'+key)
        if not image: raise RuntimeError(key)
        return node(ue.MaterialExpressionTextureSample,-1120,y,texture=image)
    base = sample('Overview',-320) if atlas else node(ue.MaterialExpressionVertexColor,-1120,-320)
    # Detail coordinates follow the articulated part, including a separate UV set
    # on catalogue weapons to preserve the original colour atlas on UV0.
    coords=node(ue.MaterialExpressionTextureCoordinate,-1410,60,coordinate_index=int(atlas))
    metal=sample('DuneMetalWear',60)
    wire(coords,'',metal,'UVs')
    wear = node(ue.MaterialExpressionMultiply,-810,50,const_b=.41)
    wire(metal,'R',wear,'A')
    tint = node(ue.MaterialExpressionAdd,-570,50,const_b=.79)
    wire(wear,'',tint,'A')
    colour = node(ue.MaterialExpressionMultiply,-280,-240)
    wire(base,'RGB' if atlas else '',colour,'A')
    wire(tint,'',colour,'B')
    use(colour,ue.MaterialProperty.MP_BASE_COLOR)
    gloss = node(ue.MaterialExpressionOneMinus,-550,315)
    wire(wear,'',gloss,'Input')
    rough=node(ue.MaterialExpressionMultiply,-265,310,const_b=.61 if atlas else .68)
    wire(gloss,'',rough,'A')
    use(rough,ue.MaterialProperty.MP_ROUGHNESS)
    alloy=node(ue.MaterialExpressionAdd,-260,60,const_b=.25 if atlas else .105)
    wire(wear,'',alloy,'A')
    use(alloy,ue.MaterialProperty.MP_METALLIC)
    # The -nullrhi asset bake only saves the graph. The rendered UE check compiles it.
    assets.set_metadata_tag(material,'FrontierSurface','7')
    if not assets.save_loaded_asset(material,False): raise RuntimeError(path)
    ue.log("FRONTIER_SURFACE " + path)


build('M_FieldPlate',False)
build('M_FieldWeapon',True)
ue.log('FRONTIER_SURFACE PASS')
