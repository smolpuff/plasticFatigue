"""Import the editable crew kit only. Validate each module in UE centimetres."""
import json
import re
from pathlib import Path
import unreal as u

root = Path(u.Paths.project_dir()).resolve()
source = root / 'Art/Generated/Crew'
dest = '/Game/Crew'
assets = u.AssetToolsHelpers.get_asset_tools()
library = u.EditorAssetLibrary
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
materials = u.MaterialEditingLibrary
manifest = json.loads((source / 'manifest.json').read_text())

# Inherit the existing production microfinish, physical UV normal and roughness.
# Keep per-surface paint/wear and especially fabric reflectance specific to crew.
finishes = {
    'Suit': ('Rubber', (.07,.12,.16), .02, .71),
    'Armor': ('Paint_Blue', (.13,.24,.34), .35, .4),
    'Trim': ('Paint_White', (.64,.69,.70), .35, .43),
    'Seal': ('Rubber', (.018,.023,.026), .02, .65),
    'Metal': ('Steel', (.30,.34,.36), .85, .3),
    'Visor': ('Paint_Blue', (.025,.12,.16), .60, .14),
    'Warning': ('Warning', (.52,.37,.13), .20, .5),
}
library.make_directory(dest + '/Materials')
instances = {}
for name, (parent, color, metal, rough) in finishes.items():
    path = dest + '/Materials/' + name
    inst = (u.load_asset(path) if library.does_asset_exist(path) else
            assets.create_asset(name, dest + '/Materials', u.MaterialInstanceConstant,
                                u.MaterialInstanceConstantFactoryNew()))
    materials.set_material_instance_parent(inst, u.load_asset('/Game/Combots/Materials/' + parent))
    materials.set_material_instance_vector_parameter_value(inst, 'PaintColor', u.LinearColor(*color, 1))
    for key, value in [('SurfaceMetallic',metal), ('SurfaceRoughness',rough), ('EdgeWear',.04)]:
        materials.set_material_instance_scalar_parameter_value(inst, key, value)
    materials.update_material_instance(inst)
    library.save_loaded_asset(inst)
    instances[name] = inst

def task_for(filename):
    task = u.AssetImportTask()
    task.filename = str(source / filename)
    task.destination_path = dest
    task.destination_name = Path(filename).stem
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True
    return task

rows = []
for part in manifest['parts']:
    name = part['name']
    task = task_for(name + '.fbx')
    options = u.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = u.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh = True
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
    assert isinstance(mesh, u.StaticMesh), name
    slots = []
    for i, slot in enumerate(mesh.static_materials):
        finish = re.sub(r'_\d+$', '', str(slot.material_slot_name).split('.')[0])
        mesh.set_material(i, instances[finish])
        slots.append(finish)
    # Human-scale modules are rigid instanced animation. Keep four raster
    # LODs with conventional fallback for low-end PCs and precision up close.
    lods = u.StaticMeshReductionOptions()
    lods.auto_compute_lod_screen_size = False
    entries = []
    for fraction, screen in [(1.,1.),(.40,.14),(.13,.055),(.035,.016)]:
        entry = u.StaticMeshReductionSettings()
        entry.percent_triangles = fraction
        entry.screen_size = screen
        entries.append(entry)
    lods.reduction_settings = entries
    assert editor.set_lods(mesh, lods) == 4
    settings = mesh.get_editor_property('nanite_settings')
    settings.enabled = False
    editor.set_nanite_settings(mesh, settings, True)
    library.save_loaded_asset(mesh)
    bounds = mesh.get_bounds()
    lo = bounds.origin - bounds.box_extent
    hi = bounds.origin + bounds.box_extent
    actual = [(p.x,p.y,p.z) for p in [lo,hi]]
    error = max(abs(a-b) for side,want in zip(actual, part['expected_bounds_cm']) for a,b in zip(side,want))
    assert error < .5, (name, actual, part['expected_bounds_cm'])
    assert slots and all(slot.material_interface for slot in mesh.static_materials)
    assert editor.get_number_verts(mesh, 3) < editor.get_number_verts(mesh, 0)
    rows.append(dict(name=name, bounds_error_cm=error, slots=slots, lod_vertices=[
        editor.get_number_verts(mesh, i) for i in range(4)]))
    u.log('PF_CREW_IMPORTED ' + name)

assets.import_asset_tasks([task_for('CrewPortrait.png')])
portrait = u.load_asset(dest + '/CrewPortrait')
assert isinstance(portrait, u.Texture2D)
portrait.set_editor_property('lod_group', u.TextureGroup.TEXTUREGROUP_UI)
portrait.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_EDITOR_ICON)
library.save_loaded_asset(portrait)
(root / 'Evidence/crew-import.json').write_text(json.dumps(dict(modules=rows, portrait=portrait.get_path_name()), indent=2))
u.log('PF_CREW_IMPORT_PASS')
