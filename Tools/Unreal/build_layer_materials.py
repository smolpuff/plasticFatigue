"""Author background materials only. Existing level/user edits are untouched."""
import unreal as u
from pathlib import Path
root=Path(u.Paths.project_dir()).resolve()
assets=u.AssetToolsHelpers.get_asset_tools();lib=u.MaterialEditingLibrary;ea=u.EditorAssetLibrary
dest='/Game/VisualProof/Layers';ea.make_directory(dest)
task=u.AssetImportTask();task.filename=str(root/'Art/ReferenceTextures/NASA_BlueMarble.png');task.destination_path=dest;task.automated=True;task.replace_existing=True;task.save=True
assets.import_asset_tasks([task]);texture=u.load_asset(dest+'/NASA_BlueMarble')
assert texture
for name,color in [('Space',(0,0,0)),('Star',(5000,6000,8000)),('Planet',None)]:
    mat=u.load_asset(dest+'/'+name) or assets.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat);mat.set_editor_property('two_sided',True)
    if color is not None:
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        node=lib.create_material_expression(mat,u.MaterialExpressionConstant3Vector);node.constant=u.LinearColor(*color,1)
        assert lib.connect_material_property(node,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        node=lib.create_material_expression(mat,u.MaterialExpressionTextureSample);node.texture=texture
        assert lib.connect_material_property(node,'RGB',u.MaterialProperty.MP_BASE_COLOR)
        # Slight planetary fill keeps the night hemisphere legible under manual exposure.
        scale=lib.create_material_expression(mat,u.MaterialExpressionMultiply);scale.set_editor_property('const_b',50)
        lib.connect_material_expressions(node,'RGB',scale,'A');lib.connect_material_property(scale,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
        rough=lib.create_material_expression(mat,u.MaterialExpressionConstant);rough.r=.85;lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat);ea.save_loaded_asset(mat)
# Import authored smooth planet geometry with explicit centimetre scale.
task=u.AssetImportTask();task.filename=str(root/'Art/Generated/OrbitalPlanet.fbx');task.destination_path=dest;task.automated=True;task.replace_existing=True;task.save=True
options=u.FbxImportUI();options.automated_import_should_detect_type=False;options.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH;options.import_materials=False;options.import_textures=False
options.static_mesh_import_data.set_editor_property('auto_generate_collision',False)
options.static_mesh_import_data.set_editor_property('convert_scene_unit',False)
task.options=options;task.factory=u.FbxFactory();assets.import_asset_tasks([task]);assert u.load_asset(dest+'/OrbitalPlanet')
mat=u.load_asset(dest+'/EarthFloor') or assets.create_asset('EarthFloor',dest,u.Material,u.MaterialFactoryNew());lib.delete_all_material_expressions(mat)
world=lib.create_material_expression(mat,u.MaterialExpressionWorldPosition)
mask=lib.create_material_expression(mat,u.MaterialExpressionComponentMask);mask.set_editor_property('r',True);mask.set_editor_property('g',True);lib.connect_material_expressions(world,'',mask,'')
scale=lib.create_material_expression(mat,u.MaterialExpressionMultiply);scale.set_editor_property('const_b',.001);lib.connect_material_expressions(mask,'',scale,'A')
for suffix,prop in [('diff',u.MaterialProperty.MP_BASE_COLOR),('rough',u.MaterialProperty.MP_ROUGHNESS),('nor_gl',u.MaterialProperty.MP_NORMAL)]:
    tex=u.load_asset('/Game/VisualProof/Environment/sand_rocks_small_01/sand_rocks_small_01_2k/Textures/sand_rocks_small_01_'+suffix)
    sample=lib.create_material_expression(mat,u.MaterialExpressionTextureSample);sample.texture=tex
    if suffix=='nor_gl':sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    if suffix=='rough':sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    lib.connect_material_expressions(scale,'',sample,'UVs')
    if suffix=='diff':
        tint=lib.create_material_expression(mat,u.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','GroundTint');tint.set_editor_property('default_value',u.LinearColor(1,1,1,1));multiply=lib.create_material_expression(mat,u.MaterialExpressionMultiply);lib.connect_material_expressions(sample,'RGB',multiply,'A');lib.connect_material_expressions(tint,'',multiply,'B');lib.connect_material_property(multiply,'',prop)
    else:lib.connect_material_property(sample,'RGB' if suffix!='rough' else 'R',prop)
mat.set_editor_property('used_with_nanite',True)
mat.set_editor_property('used_with_instanced_static_meshes',True)
lib.recompile_material(mat);ea.save_loaded_asset(mat)
u.log('PF_LAYER_MATERIALS_PASS')

