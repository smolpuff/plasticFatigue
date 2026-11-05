"""Calibrated photographic finishing; no mech geometry is changed."""
from pathlib import Path
import unreal as u
R=Path(u.Paths.project_dir()).resolve();L=u.MaterialEditingLibrary;A=u.AssetToolsHelpers.get_asset_tools();EA=u.EditorAssetLibrary
levels=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem);levels.load_level('/Game/VisualProof/VisualProofLevel')
def E(m,c):return L.create_material_expression(m,c)
def C(m,v):e=E(m,u.MaterialExpressionConstant);e.set_editor_property('r',v);return e
def V(m,v):e=E(m,u.MaterialExpressionConstant3Vector);e.set_editor_property('constant',u.LinearColor(*v,1));return e
def link(a,o,b,i):assert L.connect_material_expressions(a,o,b,i),(o,i)
def op(m,c,a,b):e=E(m,c);link(a,'',e,'A');link(b,'',e,'B');return e
tex={}
for kind,suffix in [('Normal','nor_dx'),('Rough','rough'),('AO','ao')]:
 t=u.AssetImportTask();t.filename=str(R/'Art'/'External'/'PolyHaven'/'rusty_metal_02'/('rusty_metal_02_'+suffix+'_4k.png'));t.destination_path='/Game/VisualProof/Environment';t.automated=True;t.replace_existing=True;t.save=True;A.import_asset_tasks([t]);a=u.load_asset(t.imported_object_paths[0]);a.set_editor_property('srgb',False)
 if kind=='Normal':a.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
 EA.save_loaded_asset(a);tex[kind]=a
for name,color,metal,rough in [('Paint_Blue',(.023,.105,.27),.05,.28),('Paint_White',(.5,.53,.55),.03,.32),('Gunmetal',(.18,.20,.22),.9,.18),('Steel',(.5,.52,.54),1.,.16)]:
 m=u.load_asset('/Game/VisualProof/Materials/'+name);L.delete_all_material_expressions(m);m.set_editor_property('used_with_instanced_static_meshes',True)
 uv=E(m,u.MaterialExpressionTextureCoordinate);uv.set_editor_property('u_tiling',4);uv.set_editor_property('v_tiling',4)
 samples={}
 for kind in tex:
  t=E(m,u.MaterialExpressionTextureSample);t.set_editor_property('texture',tex[kind]);t.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind=='Normal' else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR);link(uv,'',t,'UVs');samples[kind]=t
 ao=E(m,u.MaterialExpressionComponentMask);ao.set_editor_property('r',True);ao.set_editor_property('g',False);link(samples['AO'],'R',ao,'')
 base=E(m,u.MaterialExpressionVectorParameter);base.set_editor_property('parameter_name','PaintColor');base.set_editor_property('default_value',u.LinearColor(*color,1))
 albedo=op(m,u.MaterialExpressionMultiply,base,op(m,u.MaterialExpressionAdd,C(m,.82),op(m,u.MaterialExpressionMultiply,ao,C(m,.18))))
 assert L.connect_material_property(albedo,'',u.MaterialProperty.MP_BASE_COLOR)
 assert L.connect_material_property(C(m,metal),'',u.MaterialProperty.MP_METALLIC)
 roughSample=E(m,u.MaterialExpressionComponentMask);roughSample.set_editor_property('r',True);roughSample.set_editor_property('g',False);link(samples['Rough'],'R',roughSample,'')
 roughness=op(m,u.MaterialExpressionAdd,C(m,rough),op(m,u.MaterialExpressionMultiply,roughSample,C(m,.3)))
 assert L.connect_material_property(roughness,'',u.MaterialProperty.MP_ROUGHNESS)
 normal=E(m,u.MaterialExpressionLinearInterpolate);link(V(m,(0,0,1)),'',normal,'A');link(samples['Normal'],'RGB',normal,'B');link(C(m,.16),'',normal,'Alpha');assert L.connect_material_property(normal,'',u.MaterialProperty.MP_NORMAL)
 assert L.connect_material_property(ao,'',u.MaterialProperty.MP_AMBIENT_OCCLUSION)
 if name.startswith('Paint'):
  m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_DEFAULT_LIT)
  u.log('PF_CLEARCOAT_ENUMS '+str([n for n in dir(u.MaterialProperty) if 'CUSTOM' in n]))
 L.recompile_material(m);EA.save_loaded_asset(m)
# Real high-dynamic-range environment lighting, rather than an artificial fill.
t=u.AssetImportTask();t.filename=str(R/'Art'/'External'/'PolyHaven'/'factory_yard'/'factory_yard_2k.hdr');t.destination_path='/Game/VisualProof/Environment';t.automated=True;t.replace_existing=True;t.save=True;t.factory=u.TextureFactory();A.import_asset_tasks([t]);cube=u.load_asset(t.imported_object_paths[0]);assert isinstance(cube,u.TextureCube),type(cube)
for a in actors.get_all_level_actors():
 if isinstance(a,u.SkyLight):
  a.light_component.set_editor_property('real_time_capture',False);a.light_component.set_editor_property('source_type',u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP);a.light_component.set_editor_property('cubemap',cube);a.light_component.set_editor_property('intensity',.7);a.light_component.set_editor_property('cubemap_resolution',512)
 if isinstance(a,u.RectLight):a.light_component.set_editor_property('intensity',0)
 if isinstance(a,u.DirectionalLight):
  a.light_component.set_editor_property('intensity',2.1);a.light_component.set_editor_property('light_source_angle',4.5);a.light_component.set_editor_property('contact_shadow_length',.15)
levels.save_current_level();EA.save_directory('/Game/VisualProof',only_if_is_dirty=False,recursive=True)
u.log('PF_PHOTOGRAPHIC_FINISH_PASS')
