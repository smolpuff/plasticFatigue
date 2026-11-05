"""Import only the three new authored kits, preserving original mech/assets/maps."""
import unreal as u,json,re,hashlib
from pathlib import Path
R=Path(u.Paths.project_dir()).resolve();A=u.AssetToolsHelpers.get_asset_tools();M=u.get_editor_subsystem(u.StaticMeshEditorSubsystem);EA=u.EditorAssetLibrary
manifest=json.loads((R/'Art/Generated/OriginalCombots/manifest.json').read_text())
previous=json.loads((R/'Evidence/original-combot-import.json').read_text()).get('meshes',[]) if (R/'Evidence/original-combot-import.json').exists() else []
prior={(m['style'],m['part']):m for m in previous}
results=[]
for variant in manifest['variants']:
 dest='/Game/VisualProof/OriginalCombots/'+variant['name'];EA.make_directory(dest)
 for part in variant['parts']:
  source_hash=hashlib.sha256((R/'Art/Generated/OriginalCombots'/variant['name']/(part['name']+'.fbx')).read_bytes()).hexdigest()
  existing=u.load_asset(dest+'/'+part['name']) if EA.does_asset_exist(dest+'/'+part['name']) else None
  if existing and existing.get_editor_property('nanite_settings').enabled and prior.get((variant['name'],part['name']),{}).get('source_sha256')==source_hash:
   results.append({'style':variant['name'],'part':part['name'],'triangles':part['triangles'],'lods':4,'nanite':True,'previous_completed_import':True,'source_sha256':source_hash});u.log('PF_ORIGINAL_COMBOT_IMPORTED_CACHED '+variant['name']+'/'+part['name']);continue
  t=u.AssetImportTask();t.filename=str(R/'Art/Generated/OriginalCombots'/variant['name']/(part['name']+'.fbx'));t.destination_path=dest;t.destination_name=part['name'];t.automated=True;t.replace_existing=True;t.replace_existing_settings=True;t.save=True
  opt=u.FbxImportUI();opt.automated_import_should_detect_type=False;opt.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;opt.import_mesh=True;opt.import_as_skeletal=False;opt.import_materials=False;opt.import_textures=False
  d=opt.static_mesh_import_data;d.combine_meshes=True;d.auto_generate_collision=True;d.convert_scene=False;d.convert_scene_unit=False;d.force_front_x_axis=False;d.transform_vertex_to_absolute=True;d.bake_pivot_in_vertex=False;d.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS;t.options=opt;t.factory=u.FbxFactory();A.import_asset_tasks([t])
  mesh=u.load_asset(dest+'/'+part['name']);assert isinstance(mesh,u.StaticMesh)
  for i,slot in enumerate(mesh.static_materials):
   name=re.sub(r'_\d+$','',str(slot.material_slot_name).split('.')[0]);mat=u.load_asset('/Game/VisualProof/Materials/'+name);assert mat,name;mesh.set_material(i,mat)
  M.remove_collisions(mesh);M.add_simple_collisions(mesh,u.ScriptingCollisionShapeType.NDOP26)
  reductions=u.StaticMeshReductionOptions();reductions.auto_compute_lod_screen_size=False;entries=[]
  for fraction,screen in [(1.,1.),(.35,.18),(.12,.06),(.04,.02)]:
   e=u.StaticMeshReductionSettings();e.percent_triangles=fraction;e.screen_size=screen;entries.append(e)
  reductions.reduction_settings=entries;assert M.set_lods(mesh,reductions)==4
  n=mesh.get_editor_property('nanite_settings');n.enabled=True;M.set_nanite_settings(mesh,n,True);EA.save_loaded_asset(mesh)
  b=mesh.get_bounds();lo=[b.origin.x-b.box_extent.x,b.origin.y-b.box_extent.y,b.origin.z-b.box_extent.z];hi=[b.origin.x+b.box_extent.x,b.origin.y+b.box_extent.y,b.origin.z+b.box_extent.z];error=max(abs(a-v) for actual,want in zip([lo,hi],part['expected_bounds_cm']) for a,v in zip(actual,want));assert error<1.,(variant['name'],part['name'],error)
  results.append({'style':variant['name'],'part':part['name'],'bounds_error_cm':error,'source_sha256':source_hash,'triangles':part['triangles'],'lods':4,'nanite':True});u.log('PF_ORIGINAL_COMBOT_IMPORTED '+variant['name']+'/'+part['name'])
(R/'Evidence/original-combot-import.json').write_text(json.dumps({'passed':True,'meshes':results},indent=2));u.log('PF_ORIGINAL_COMBOT_IMPORT_PASS')
