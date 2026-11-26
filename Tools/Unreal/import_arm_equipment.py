"""Import game hand and shield modules without changing existing Combot assets."""
import json
from pathlib import Path

import unreal as u

root = Path(u.Paths.project_dir()).resolve()
def import_set(source_name, evidence_name):
    source = root / 'Art/Generated'/source_name
    parts = json.loads((source / 'manifest.json').read_text())['parts']
    dest = '/Game/Combots/ArmEquipment'
    assets = u.AssetToolsHelpers.get_asset_tools()
    editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    library = u.EditorAssetLibrary
    library.make_directory(dest)
    report = []
    for part in parts:
        name = part['name']
        task = u.AssetImportTask()
        task.filename = str(source / (name + '.fbx'))
        task.destination_path = dest
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.replace_existing_settings = True
        task.save = True
        options = u.FbxImportUI()
        options.automated_import_should_detect_type = False
        options.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
        options.import_as_skeletal = False
        options.import_materials = False
        options.import_textures = False
        data = options.static_mesh_import_data
        data.combine_meshes = True
        data.auto_generate_collision = False
        data.convert_scene = False
        data.convert_scene_unit = False
        data.force_front_x_axis = False
        data.transform_vertex_to_absolute = True
        data.bake_pivot_in_vertex = False
        data.normal_import_method = u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
        task.factory = u.FbxFactory()
        task.options = options
        assets.import_asset_tasks([task])
        mesh = u.load_asset(dest + '/' + name)
        slots = []
        for i, slot in enumerate(mesh.static_materials):
            finish = str(slot.material_slot_name).split('.')[0]
            mat = u.load_asset((dest + '/Materials/' if finish in ['MilAgroPaint','NeuropaShell','FieldLight'] else '/Game/Combots/Materials/') + finish)
            assert mat, (name, finish)
            mesh.set_material(i, mat)
            slots.append(finish)
        assert slots and ('Shield' in slots) == (name == 'EnergyShield')
        bounds = mesh.get_bounds()
        actual = [bounds.origin - bounds.box_extent, bounds.origin + bounds.box_extent]
        error = max(abs(val-ref) for xyz,refs in zip(actual,part['expected_bounds_cm'])
                    for val,ref in zip([xyz.x,xyz.y,xyz.z],refs))
        assert error < .5, (name,error)
        lods = u.StaticMeshReductionOptions()
        lods.auto_compute_lod_screen_size = False
        entries = []
        for fraction, screen in [(1.,1.),(.50,.16),(.2,.065),(.07,.02)]:
            entry = u.StaticMeshReductionSettings()
            entry.percent_triangles = fraction
            entry.screen_size = screen
            entries.append(entry)
        lods.reduction_settings = entries
        assert editor.set_lods(mesh, lods) == 4
        settings = mesh.get_editor_property('nanite_settings')
        settings.enabled = name != 'EnergyShield'
        settings.normal_precision = 12
        settings.fallback_relative_error = .15
        editor.set_nanite_settings(mesh, settings, True)
        library.save_loaded_asset(mesh)
        verts = [editor.get_number_verts(mesh, i) for i in range(4)]
        assert 0 < verts[-1] < verts[0]
        report.append(dict(name=name,slots=slots,nanite=settings.enabled,lod_vertices=verts,bounds_error_cm=error))
    (root/'Evidence'/evidence_name).write_text(json.dumps(report,indent=2))
    u.log('PF_ARM_EQUIPMENT_IMPORT_PASS')

if __name__ == '__main__':
    import_set('ArmEquipment', 'arm-equipment-import.json')
