"""Project-owned Nanite materials, real foliage cutouts and rigid mech rendering."""
from pathlib import Path
import runpy,unreal as u
r=Path(u.Paths.project_dir());EA=u.EditorAssetLibrary;L=u.MaterialEditingLibrary;meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
helpers=runpy.run_path(str(r/'Tools/Unreal/fix_imported_materials.py'))
mask=helpers['prepare'](u.load_asset('/InterchangeAssets/gltf/MaterialInstances/MI_Default_Mask_DS'));assert mask
def blend(m):
 if isinstance(m,u.MaterialInstanceConstant):
  override=m.get_editor_property('base_property_overrides')
  return override.get_editor_property('blend_mode') if override.get_editor_property('override_blend_mode') else blend(m.get_editor_property('parent'))
 return m.get_editor_property('blend_mode')
for path in EA.list_assets('/Game/VisualProof/Environment/Alley',recursive=True,include_folder=False):
 m=u.load_asset(path)
 if isinstance(m,u.MaterialInstanceConstant) and blend(m)==u.BlendMode.BLEND_TRANSLUCENT and any(s in m.get_name().lower() for s in ['leaves','leaf','branches','ivy','grass','weed','plant','facade_objects','chainlink_fence_wire']):
  L.set_material_instance_parent(m,mask);L.update_material_instance(m);EA.save_loaded_asset(m)
for folder in ['/Game/VisualProof/Mech','/Game/VisualProof/Environment/Alley']:
 for path in EA.list_assets(folder,recursive=True,include_folder=False):
  mesh=u.load_asset(path)
  if not isinstance(mesh,u.StaticMesh):continue
  supported=True
  for slot in mesh.static_materials:
   mat=slot.material_interface
   if not mat:continue
   supported &= blend(mat) in [u.BlendMode.BLEND_OPAQUE,u.BlendMode.BLEND_MASKED]
   if isinstance(mat,u.Material):mat.set_editor_property('used_with_nanite',True);L.recompile_material(mat);EA.save_loaded_asset(mat)
  settings=mesh.get_editor_property('nanite_settings');settings.enabled=supported;meshes.set_nanite_settings(mesh,settings,True);EA.save_loaded_asset(mesh)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem);assert levels.load_level('/Game/VisualProof/EnvironmentCandidate')
asphalt=u.load_asset('/Game/VisualProof/Materials/YardSurface');asphalt.set_editor_property('used_with_nanite',True);L.recompile_material(asphalt);EA.save_loaded_asset(asphalt)
ground=EA.load_asset('/Game/VisualProof/Environment/NaniteGround') if EA.does_asset_exist('/Game/VisualProof/Environment/NaniteGround') else EA.duplicate_asset('/Engine/BasicShapes/Cube','/Game/VisualProof/Environment/NaniteGround')
settings=ground.get_editor_property('nanite_settings');settings.enabled=True;meshes.set_nanite_settings(ground,settings,True);EA.save_loaded_asset(ground)
for a in actors.get_all_level_actors():
 if a.get_actor_label()=='CANDIDATE_ContinuousGround':a.static_mesh_component.set_static_mesh(ground)
 if a.get_actor_label().startswith('ALLEY_'):
  mesh=a.static_mesh_component.static_mesh
  a.static_mesh_component.set_editor_property('disallow_nanite',not mesh.get_editor_property('nanite_settings').enabled)
  if mesh.get_name()=='Alley_BG_floor':a.static_mesh_component.set_material(0,asphalt)
levels.save_current_level()
u.log('PF_RUNTIME_RENDERING_PASS')
