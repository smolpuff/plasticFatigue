"""Author only the remake rubble fade material; preserve all existing materials."""
import unreal as u
lib=u.MaterialEditingLibrary
path='/Game/VisualProof/Materials/RuinFade'
mat=u.load_asset(path)
if not mat:mat=u.AssetToolsHelpers.get_asset_tools().create_asset('RuinFade','/Game/VisualProof/Materials',u.Material,u.MaterialFactoryNew())
lib.delete_all_material_expressions(mat)
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
mat.set_editor_property('two_sided',True)
mat.set_editor_property('opacity_mask_clip_value',0.0)
def node(cls):return lib.create_material_expression(mat,cls)
color=node(u.MaterialExpressionConstant3Vector);color.constant=u.LinearColor(.035,.028,.022,1)
rough=node(u.MaterialExpressionConstant);rough.r=0.9
metal=node(u.MaterialExpressionConstant);metal.r=0.35
opacity=node(u.MaterialExpressionScalarParameter);opacity.set_editor_property('parameter_name','RuinOpacity');opacity.set_editor_property('default_value',1.0)
noise=node(u.MaterialExpressionNoise);noise.set_editor_property('scale',0.12);noise.set_editor_property('levels',1);noise.set_editor_property('output_min',0.001);noise.set_editor_property('output_max',0.999)
subtract=node(u.MaterialExpressionSubtract)
lib.connect_material_expressions(opacity,'',subtract,'A');lib.connect_material_expressions(noise,'',subtract,'B')
for expr,prop in [(color,u.MaterialProperty.MP_BASE_COLOR),(rough,u.MaterialProperty.MP_ROUGHNESS),(metal,u.MaterialProperty.MP_METALLIC),(subtract,u.MaterialProperty.MP_OPACITY_MASK)]:lib.connect_material_property(expr,'',prop)
lib.recompile_material(mat);u.EditorAssetLibrary.save_loaded_asset(mat)
u.log('PF_RUIN_MATERIAL_PASS')
