"""Import licensed scene props; record actual mesh bounds/materials before placement."""
from pathlib import Path
import json,unreal as u
r=Path(u.Paths.project_dir()).resolve();a=u.AssetToolsHelpers.get_asset_tools();report={}
for name in ['concrete_road_barrier_02','Barrel_01','overhead_crane','sand_rocks_small_01','grass_medium_01']:
 task=u.AssetImportTask();task.filename=str(r/'Art'/'External'/'PolyHaven'/name/(name+'_2k.gltf'));task.destination_path='/Game/VisualProof/Environment/'+name;task.automated=True;task.replace_existing=True;task.save=True
 a.import_asset_tasks([task]);items=[]
 for path in task.imported_object_paths:
  asset=u.load_asset(path)
  if isinstance(asset,u.StaticMesh):
   b=asset.get_bounds();items.append({'path':path,'origin':[b.origin.x,b.origin.y,b.origin.z],'extent':[b.box_extent.x,b.box_extent.y,b.box_extent.z],'materials':[str(s.material_slot_name) for s in asset.static_materials]})
 for path in u.EditorAssetLibrary.list_assets(task.destination_path,recursive=True,include_folder=False):
  material=u.load_asset(path)
  if isinstance(material,u.Material):
   material.set_editor_property('used_with_nanite',True);material.set_editor_property('used_with_instanced_static_meshes',True);u.MaterialEditingLibrary.recompile_material(material);u.EditorAssetLibrary.save_loaded_asset(material)
 report[name]=items;assert items, name+' yielded no mesh assets'
(r/'Evidence'/'scene-prop-import.json').write_text(json.dumps(report,indent=2))
u.log('PF_SCENE_PROPS_IMPORT_PASS')
