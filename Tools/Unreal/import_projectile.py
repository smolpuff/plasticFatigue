import unreal as u
from pathlib import Path
r=Path(u.Paths.project_dir()).resolve();a=u.AssetToolsHelpers.get_asset_tools()
t=u.AssetImportTask();t.filename=str(r/'Art'/'Generated'/'CombatRocket.fbx');t.destination_path='/Game/VisualProof/Mech';t.automated=True;t.replace_existing=True;t.save=True
options=u.FbxImportUI();options.set_editor_property('automated_import_should_detect_type',False);options.set_editor_property('mesh_type_to_import',u.FBXImportType.FBXIT_STATIC_MESH);options.import_mesh=True;options.import_materials=False;options.import_textures=False
settings=options.static_mesh_import_data;settings.combine_meshes=True;settings.convert_scene=False;settings.convert_scene_unit=False;settings.force_front_x_axis=False;t.options=options;t.factory=u.FbxFactory();a.import_asset_tasks([t]);m=u.load_asset('/Game/VisualProof/Mech/CombatRocket');assert isinstance(m,u.StaticMesh)
for i,slot in enumerate(m.static_materials):m.set_material(i,u.load_asset('/Game/VisualProof/Materials/'+str(slot.material_slot_name)))
u.EditorAssetLibrary.save_loaded_asset(m);u.log('PF_PROJECTILE_IMPORT_PASS')
