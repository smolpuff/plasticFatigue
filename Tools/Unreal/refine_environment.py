"""Refine only the generated environment and lighting, preserving mech assets."""
from pathlib import Path
import unreal as u
R=Path(u.Paths.project_dir()).resolve();L=u.MaterialEditingLibrary;A=u.AssetToolsHelpers.get_asset_tools();EA=u.EditorAssetLibrary
levels=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels.load_level('/Game/VisualProof/VisualProofLevel')
textures={}
for kind,suffix in [('Diffuse','diff'),('Normal','nor_dx'),('Rough','rough')]:
 t=u.AssetImportTask();t.filename=str(R/'Art'/'External'/'PolyHaven'/'asphalt_02'/('asphalt_02_'+suffix+'_4k.png'));t.destination_path='/Game/VisualProof/Environment';t.automated=True;t.replace_existing=True;t.save=True;A.import_asset_tasks([t]);tex=u.load_asset(t.imported_object_paths[0]);textures[kind]=tex
 if kind=='Normal':tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP);tex.set_editor_property('srgb',False)
 elif kind=='Rough':tex.set_editor_property('srgb',False)
 EA.save_loaded_asset(tex)
def E(m,c):return L.create_material_expression(m,c)
def C(m,v):e=E(m,u.MaterialExpressionConstant);e.set_editor_property('r',v);return e
def connect(a,o,b,i):assert L.connect_material_expressions(a,o,b,i),(o,i)
for name,scale,dark in [('Ground',.00333,.75),('Concrete',.006,.95),('Stone',.006,.65)]:
 m=u.load_asset('/Game/VisualProof/Materials/'+name);L.delete_all_material_expressions(m)
 pos=E(m,u.MaterialExpressionWorldPosition);xy=E(m,u.MaterialExpressionComponentMask);xy.set_editor_property('r',True);xy.set_editor_property('g',True);connect(pos,'',xy,'')
 uv=E(m,u.MaterialExpressionMultiply);connect(xy,'',uv,'A');connect(C(m,scale),'',uv,'B')
 for kind,prop in [('Diffuse',u.MaterialProperty.MP_BASE_COLOR),('Normal',u.MaterialProperty.MP_NORMAL),('Rough',u.MaterialProperty.MP_ROUGHNESS)]:
  sample=E(m,u.MaterialExpressionTextureSample);sample.set_editor_property('texture',textures[kind]);connect(uv,'',sample,'UVs')
  if kind=='Normal':sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
  if kind=='Rough':sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
  if kind=='Diffuse':
   mul=E(m,u.MaterialExpressionMultiply);connect(sample,'RGB',mul,'A');connect(C(m,dark),'',mul,'B');assert L.connect_material_property(mul,'',prop)
  else:assert L.connect_material_property(sample,'' if kind=='Normal' else 'R',prop)
 L.recompile_material(m);EA.save_loaded_asset(m)
for a in actors.get_all_level_actors():
 if isinstance(a,u.RectLight):a.light_component.set_editor_property('intensity',7000)
 if isinstance(a,u.DirectionalLight):a.light_component.set_editor_property('intensity',2.6);a.light_component.set_editor_property('light_source_angle',3.5)
 if isinstance(a,u.SkyLight):a.light_component.set_editor_property('intensity',.7)
 # Clear the most conspicuous faceted rock clutter; keep the generated ground.
 if isinstance(a,u.StaticMeshActor):
  mesh=a.static_mesh_component.static_mesh
  if mesh and mesh.get_name()=='Rock':a.set_actor_hidden_in_game(True)
levels.save_current_level();EA.save_directory('/Game/VisualProof',only_if_is_dirty=False,recursive=True)
u.log('PF_ENVIRONMENT_REFINEMENT_PASS')
