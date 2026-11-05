"""Editor-only import/material/level authoring; runtime is C++, not Python."""
import json
from pathlib import Path
import unreal as u

ROOT = Path(u.Paths.project_dir()).resolve()
GENERATED = ROOT/'Art'/'Generated'
DEST = '/Game/VisualProof'
assets=u.AssetToolsHelpers.get_asset_tools()
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
meshes=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
library=u.MaterialEditingLibrary
manifest=json.loads((GENERATED/'manifest.json').read_text(encoding='utf-8'))
(ROOT/'Evidence'/'import-result.json').write_text(json.dumps({'editor_import':'IN_PROGRESS','runtime_test':'NOT_RUN'}),encoding='utf-8')
assert len(manifest['parts'])==12
u.EditorAssetLibrary.make_directory(DEST+'/Mech')
u.EditorAssetLibrary.make_directory(DEST+'/Materials')

def expression(mat, cls, x=0, y=0):
    return library.create_material_expression(mat,cls,x,y)

def scalar(mat,value):
    e=expression(mat,u.MaterialExpressionConstant)
    e.set_editor_property('r',value)
    return e

def link(a,out,b,inp):
    assert library.connect_material_expressions(a,out,b,inp)

def material(name,color,metal,rough,texture):
    path=DEST+'/Materials/'+name
    mat=u.load_asset(path)
    if mat:
        library.delete_all_material_expressions(mat)
    else:
        mat=assets.create_asset(name,DEST+'/Materials',u.Material,u.MaterialFactoryNew())
    base=expression(mat,u.MaterialExpressionVectorParameter)
    base.set_editor_property('parameter_name','PaintColor')
    base.set_editor_property('default_value',u.LinearColor(*color,1))
    industrial=expression(mat,u.MaterialExpressionScalarParameter)
    industrial.set_editor_property('parameter_name','Industrial')
    lerp=expression(mat,u.MaterialExpressionLinearInterpolate)
    dark=expression(mat,u.MaterialExpressionConstant3Vector)
    dark.set_editor_property('constant',u.LinearColor(.07,.085,.10,1))
    link(base,'',lerp,'A');link(dark,'',lerp,'B');link(industrial,'',lerp,'Alpha')
    library.connect_material_property(lerp,'',u.MaterialProperty.MP_BASE_COLOR)
    if name in {'Ground','Stone','Concrete'}:
        noise=expression(mat,u.MaterialExpressionNoise)
        noise.set_editor_property('scale',.035 if name=='Ground' else .15)
        noise.set_editor_property('quality',1)
        noise.set_editor_property('levels',2)
        noise.set_editor_property('output_min',.72 if name=='Ground' else .88)
        noise.set_editor_property('output_max',1.25 if name=='Ground' else 1.08)
        modulation=expression(mat,u.MaterialExpressionMultiply)
        link(lerp,'',modulation,'A');link(noise,'',modulation,'B')
        library.connect_material_property(modulation,'',u.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(scalar(mat,metal),'',u.MaterialProperty.MP_METALLIC)
    pos=expression(mat,u.MaterialExpressionWorldPosition)
    mask=expression(mat,u.MaterialExpressionComponentMask)
    mask.set_editor_property('r',True);mask.set_editor_property('g',True)
    link(pos,'',mask,'')
    mult=expression(mat,u.MaterialExpressionMultiply)
    link(mask,'',mult,'A');link(scalar(mat,.022),'',mult,'B')
    tex=expression(mat,u.MaterialExpressionTextureSample)
    tex.set_editor_property('texture',texture)
    tex.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    link(mult,'',tex,'UVs')
    if name not in {'Concrete','Ground','Stone'}:
        coords=expression(mat,u.MaterialExpressionTextureCoordinate)
        coords.set_editor_property('u_tiling',12)
        coords.set_editor_property('v_tiling',12)
        normal=expression(mat,u.MaterialExpressionTextureSample)
        normal.set_editor_property('texture',normal_texture)
        normal.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(coords,'',normal,'UVs')
        library.connect_material_property(normal,'RGB',u.MaterialProperty.MP_NORMAL)
    wear=expression(mat,u.MaterialExpressionScalarParameter)
    wear.set_editor_property('parameter_name','Wear');wear.set_editor_property('default_value',.12)
    variation=expression(mat,u.MaterialExpressionMultiply)
    link(tex,'R',variation,'A');link(wear,'',variation,'B')
    add=expression(mat,u.MaterialExpressionAdd)
    link(scalar(mat,rough),'',add,'A');link(variation,'',add,'B')
    library.connect_material_property(add,'',u.MaterialProperty.MP_ROUGHNESS)
    library.recompile_material(mat)
    u.EditorAssetLibrary.save_loaded_asset(mat)
    return mat

tex_task=u.AssetImportTask()
tex_task.set_editor_property('filename',str(GENERATED/'Microfinish.png'))
tex_task.set_editor_property('destination_path',DEST+'/Materials')
tex_task.set_editor_property('automated',True)
tex_task.set_editor_property('replace_existing',True)
tex_task.set_editor_property('save',True)
assets.import_asset_tasks([tex_task])
texture=u.load_asset(DEST+'/Materials/Microfinish')
assert texture
texture.set_editor_property('srgb',False)
u.EditorAssetLibrary.save_loaded_asset(texture)
normal_task=u.AssetImportTask()
normal_task.set_editor_property('filename',str(GENERATED/'MicroNormal.png'))
normal_task.set_editor_property('destination_path',DEST+'/Materials')
normal_task.set_editor_property('automated',True)
normal_task.set_editor_property('replace_existing',True)
normal_task.set_editor_property('save',True)
assets.import_asset_tasks([normal_task])
normal_texture=u.load_asset(DEST+'/Materials/MicroNormal')
assert normal_texture
normal_texture.set_editor_property('srgb',False)
normal_texture.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
u.EditorAssetLibrary.save_loaded_asset(normal_texture)
MATS={}
for name,color,metal,rough in [
    ('Paint_Blue',(.023,.105,.27),.12,.40),
    ('Paint_White',(.69,.74,.77),.08,.44),
    ('Gunmetal',(.045,.057,.066),.85,.30),
    ('Steel',(.28,.32,.35),.95,.21),
    ('Rubber',(.012,.016,.021),.05,.60),
    ('Warning',(.82,.31,.035),.4,.33),
    ('Optics',(.055,.25,.30),.7,.13),
    ('Concrete',(.19,.20,.19),.02,.72),
    ('Ground',(.12,.105,.085),.01,.79),
    ('Stone',(.19,.18,.16),.01,.75),
]: MATS[name]=material(name,color,metal,rough,texture)

spark=assets.create_asset('Spark',DEST+'/Materials',u.Material,u.MaterialFactoryNew()) if not u.EditorAssetLibrary.does_asset_exist(DEST+'/Materials/Spark') else u.load_asset(DEST+'/Materials/Spark')
library.delete_all_material_expressions(spark)
spark.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
e=expression(spark,u.MaterialExpressionConstant3Vector)
e.set_editor_property('constant',u.LinearColor(3.0,1.0,.12,1))
library.connect_material_property(e,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
library.recompile_material(spark)
u.EditorAssetLibrary.save_loaded_asset(spark)

for part in manifest['parts']+manifest.get('environment',[]):
    # These are this generator's disposable outputs, not artist-authored assets.
    # Recreate after changing importer backend so stale Interchange import data
    # cannot override the explicit FBX transform settings.
    asset_path=DEST+'/Mech/'+part['name']
    if u.EditorAssetLibrary.does_asset_exist(asset_path):
        assert u.EditorAssetLibrary.delete_asset(asset_path), asset_path
    task=u.AssetImportTask()
    task.set_editor_property('filename',str(GENERATED/(part['name']+'.fbx')))
    task.set_editor_property('destination_path',DEST+'/Mech')
    task.set_editor_property('destination_name',part['name'])
    task.set_editor_property('automated',True)
    task.set_editor_property('replace_existing',True)
    task.set_editor_property('replace_existing_settings',True)
    task.set_editor_property('save',True)
    options=u.FbxImportUI()
    options.set_editor_property('automated_import_should_detect_type',False)
    options.set_editor_property('mesh_type_to_import',u.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property('import_mesh',True)
    options.set_editor_property('import_as_skeletal',False)
    options.set_editor_property('import_materials',False)
    options.set_editor_property('import_textures',False)
    data=options.get_editor_property('static_mesh_import_data')
    data.set_editor_property('combine_meshes',True)
    data.set_editor_property('auto_generate_collision',True)
    data.set_editor_property('convert_scene',False)
    data.set_editor_property('convert_scene_unit',False)
    data.set_editor_property('force_front_x_axis',False)
    data.set_editor_property('transform_vertex_to_absolute',True)
    data.set_editor_property('bake_pivot_in_vertex',False)
    data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    task.set_editor_property('options',options)
    # Use the legacy FBX factory for consistent collision/pivot settings on this UE version.
    task.set_editor_property('factory',u.FbxFactory())
    assets.import_asset_tasks([task])
    mesh=u.load_asset(DEST+'/Mech/'+part['name'])
    assert isinstance(mesh,u.StaticMesh), part['name']
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        name=str(slot.get_editor_property('material_slot_name'))
        if name not in MATS:
            raise RuntimeError('Unexpected exported material slot '+name)
        mesh.set_material(i,MATS[name])
    # A convex hull is appropriate for the bounded visual break-off demonstration.
    meshes.remove_collisions(mesh)
    meshes.add_simple_collisions(mesh,u.ScriptingCollisionShapeType.NDOP26)
    if part['name'] not in {'Terrain','Rock'}:
        reduction=u.StaticMeshReductionOptions()
        reduction.set_editor_property('auto_compute_lod_screen_size',False)
        settings=[]
        for fraction,screen in [(1.,1.),(.50,.18),(.18,.06),(.06,.02)]:
            entry=u.StaticMeshReductionSettings()
            entry.set_editor_property('percent_triangles',fraction)
            entry.set_editor_property('screen_size',screen)
            settings.append(entry)
        reduction.set_editor_property('reduction_settings',settings)
        assert meshes.set_lods(mesh,reduction)==4,part['name']
    # Saving flushes async mesh compilation before reading its render bounds.
    u.EditorAssetLibrary.save_loaded_asset(mesh)
    bounds=mesh.get_bounds()
    lo=[bounds.origin.x-bounds.box_extent.x,bounds.origin.y-bounds.box_extent.y,bounds.origin.z-bounds.box_extent.z]
    hi=[bounds.origin.x+bounds.box_extent.x,bounds.origin.y+bounds.box_extent.y,bounds.origin.z+bounds.box_extent.z]
    error=max(abs(actual-expected) for got,want in zip([lo,hi],part['expected_bounds_cm']) for actual,expected in zip(got,want))
    assert error < 1.0, (part['name'],'imported scale/axes differ by cm',error,lo,hi,part['expected_bounds_cm'])
    u.EditorAssetLibrary.save_loaded_asset(mesh)
    u.log('PF_IMPORTED '+part['name']+' bounds='+str(mesh.get_bounds()))

if u.EditorAssetLibrary.does_asset_exist(DEST+'/VisualProofLevel'):
    assert levels.load_level(DEST+'/VisualProofLevel')
    # This exact map is generated by this script; preserve no user scene elsewhere.
    for actor in actors.get_all_level_actors():
        if actor.get_class().get_name() not in {'WorldSettings','LevelScriptActor'}:
            actors.destroy_actor(actor)
else:
    assert levels.new_level(DEST+'/VisualProofLevel')
cube=u.load_asset('/Engine/BasicShapes/Cube')
# A hidden reference ensures the runtime spark primitive is cooked.
sphere=u.load_asset('/Engine/BasicShapes/Sphere')
spark_reference=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,-2000))
spark_reference.static_mesh_component.set_static_mesh(sphere)
spark_reference.set_actor_hidden_in_game(True)

def block(label,position,scale,mat):
    a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*position))
    a.set_actor_label(label)
    a.static_mesh_component.set_static_mesh(cube)
    a.set_actor_scale3d(u.Vector(*scale))
    a.static_mesh_component.set_material(0,MATS[mat])
    return a

terrain=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(0,0,0))
terrain.set_actor_label('Newly authored rocky earth')
terrain.static_mesh_component.set_static_mesh(u.load_asset(DEST+'/Mech/Terrain'))
terrain.static_mesh_component.set_material(0,MATS['Ground'])
rock_mesh=u.load_asset(DEST+'/Mech/Rock')
import random
random.seed(61)
for i in range(38):
    a=random.random()*6.2831853
    radius=random.uniform(1250,3500)
    import math
    rock=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(math.cos(a)*radius,math.sin(a)*radius,-10),u.Rotator(0,random.random()*360,0))
    rock.static_mesh_component.set_static_mesh(rock_mesh)
    size=random.uniform(.25,1.5)
    rock.set_actor_scale3d(u.Vector(size*1.2,size,size*.8))
    rock.static_mesh_component.set_material(0,MATS['Stone'])
for x in range(-3,4):
    for y in range(-3,4):
        block('Industrial concrete slab',(x*300,y*300,-14),(2.985,2.985,.28),'Concrete')
# A restrained industrial detail to establish scale, not a base or gameplay structure.
block('Service plinth',(-700,650,65),(2.8,1.6,1.3),'Gunmetal')
block('Service cabinet',(-700,650,180),(2.4,1.3,1.0),'Concrete')
for y in [600,650,700]: block('Cabinet cooling louver',(-574,y,180),(.03,.33,.05),'Steel')
for y in [-925,925]:
    block('Steel drain frame',(0,y,1),(7.2,.40,.04),'Gunmetal')
    for x in range(-350,351,20): block('Drain grate',(x,y,3),(.06,.35,.035),'Steel')
for x in [-900,900]:
    for y in [-900,900]:
        block('Low safety bollard',(x,y,52),(.22,.22,1.04),'Warning')

sun=actors.spawn_actor_from_class(u.DirectionalLight,u.Vector(0,0,2000),u.Rotator(-38,-35,0))
sun.set_actor_label('Soft daylight key')
sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
sun.set_actor_rotation(u.Rotator(-38,-135,0),False)
sun.light_component.set_editor_property('intensity',4.0)
sun.light_component.set_editor_property('light_source_angle',5.0)
sun.light_component.set_editor_property('atmosphere_sun_light',True)
sky=actors.spawn_actor_from_class(u.SkyLight,u.Vector(0,0,1500))
sky.light_component.set_mobility(u.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property('real_time_capture',True)
sky.light_component.set_editor_property('intensity',1.1)
actors.spawn_actor_from_class(u.SkyAtmosphere,u.Vector(0,0,0))
fill=actors.spawn_actor_from_class(u.RectLight,u.Vector(1400,1000,1200),u.Rotator(-30,-145,0))
fill.light_component.set_mobility(u.ComponentMobility.MOVABLE)
fill.light_component.set_editor_property('intensity',25000)
fill.light_component.set_editor_property('source_width',1200)
fill.light_component.set_editor_property('source_height',1200)
player=actors.spawn_actor_from_class(u.PlayerStart,u.Vector(0,0,800))
levels.save_current_level()
u.EditorAssetLibrary.save_directory(DEST,only_if_is_dirty=False,recursive=True)
report={'editor_import':'PASS','parts':len(manifest['parts']),
        'level':DEST+'/VisualProofLevel','artistic_approval':'PENDING','runtime_test':'NOT_RUN'}
(ROOT/'Evidence'/'import-result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
u.log('PF_SCENE_RESULT '+json.dumps(report))
