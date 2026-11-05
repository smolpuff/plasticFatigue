"""Import the authored development world-object meshes. Preserve accepted art/maps."""
import unreal as u,json
from pathlib import Path
root=Path(u.Paths.project_dir()).resolve();src=root/'Art/Generated/WorldFixtures';dest='/Game/VisualProof/WorldFixtures'
a=u.AssetToolsHelpers.get_asset_tools();ea=u.EditorAssetLibrary;meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem);ea.make_directory(dest)
manifest=json.loads((src/'breakup-manifest.json').read_text());rows=[]
for item in manifest['entities']:
 name=item['name'];task=u.AssetImportTask();task.filename=str(src/(name+'.fbx'));task.destination_path=dest;task.destination_name=name;task.automated=True;task.replace_existing=True;task.replace_existing_settings=True;task.save=True
 options=u.FbxImportUI();options.automated_import_should_detect_type=False;options.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;options.import_mesh=True;options.import_as_skeletal=False;options.import_materials=False;options.import_textures=False
 data=options.static_mesh_import_data
 for key,value in [('combine_meshes',True),('auto_generate_collision',True),('convert_scene',False),('convert_scene_unit',False),('force_front_x_axis',False),('transform_vertex_to_absolute',True),('bake_pivot_in_vertex',False)]:data.set_editor_property(key,value)
 data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS);task.options=options;task.factory=u.FbxFactory();a.import_asset_tasks([task]);mesh=u.load_asset(dest+'/'+name);assert isinstance(mesh,u.StaticMesh)
 for i,slot in enumerate(mesh.static_materials):
  mat=u.load_asset('/Game/VisualProof/Materials/'+str(slot.material_slot_name));assert mat,str(slot.material_slot_name);mesh.set_material(i,mat)
 meshes.remove_collisions(mesh);meshes.add_simple_collisions(mesh,u.ScriptingCollisionShapeType.NDOP26)
 reduction=u.StaticMeshReductionOptions();reduction.auto_compute_lod_screen_size=False;settings=[]
 for fraction,screen in [(1.,1.),(.5,.18),(.2,.06),(.05,.02)]:
  entry=u.StaticMeshReductionSettings();entry.percent_triangles=fraction;entry.screen_size=screen;settings.append(entry)
 reduction.reduction_settings=settings;meshes.set_lods(mesh,reduction)
 bounds=mesh.get_bounding_box();got=[[bounds.min.x,bounds.min.y,bounds.min.z],[bounds.max.x,bounds.max.y,bounds.max.z]]
 assert all(abs(got[j][k]-item['bounds_cm'][j][k])<1 for j in range(2) for k in range(3)),(name,got,item['bounds_cm'])
 ea.save_loaded_asset(mesh);rows.append({'mesh':dest+'/'+name,'bounds_cm':got,'lods':meshes.get_lod_count(mesh)})
(root/'Evidence/Tests/breakup-import.json').write_text(json.dumps({'passed':True,'scope':'New development geometry, not native catalog/art parity','entities':rows},indent=2));u.log('PF_BREAKUP_IMPORT_PASS')

(root/"Source/PlasticFatigue/Game/FarmBreakupOffsets.inl").write_text("// Generated from project-authored breakup-manifest.json; centimeters.\nstatic const FVector FarmPieceOffsets[]={\n"+"".join("    FVector("+",".join(str(v) for v in item["offset_cm"])+"),\n" for item in manifest["entities"])+"};\n")
