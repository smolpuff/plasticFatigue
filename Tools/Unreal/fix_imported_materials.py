"""Keep imported glTF material parents inside the project with cooked Nanite support."""
import unreal as u,hashlib
EA=u.EditorAssetLibrary;L=u.MaterialEditingLibrary
cache={}
def prepare(mat):
 if not mat:return None
 path=mat.get_path_name()
 if path in cache:return cache[path]
 own=path.startswith('/Game/VisualProof/')
 target=mat
 if not own:
  name=mat.get_name()+'_'+hashlib.sha1(path.encode()).hexdigest()[:8]
  dest='/Game/VisualProof/Materials/ImportedParents/'+name
  target=u.load_asset(dest) or EA.duplicate_asset(path,dest)
  assert target,path
 cache[path]=target
 if isinstance(target,u.Material):
  target.set_editor_property('used_with_nanite',True);target.set_editor_property('used_with_instanced_static_meshes',True);L.recompile_material(target)
 elif isinstance(target,u.MaterialInstanceConstant):
  parent=prepare(target.get_editor_property('parent'));assert parent
  L.set_material_instance_parent(target,parent);L.update_material_instance(target)
 EA.save_loaded_asset(target)
 return target
for root in ['concrete_road_barrier_02','Barrel_01','overhead_crane','sand_rocks_small_01','grass_medium_01','Alley']:
 for path in EA.list_assets('/Game/VisualProof/Environment/'+root,recursive=True,include_folder=False):
  obj=u.load_asset(path)
  if isinstance(obj,u.MaterialInterface):prepare(obj)
u.log('PF_IMPORTED_MATERIALS_PASS')
