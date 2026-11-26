"""Build one coherent real-time industrial yard. All mech geometry is preserved."""
from pathlib import Path
import json,math,random,unreal as u
r=Path(u.Paths.project_dir()).resolve();L=u.MaterialEditingLibrary;A=u.AssetToolsHelpers.get_asset_tools();EA=u.EditorAssetLibrary
levels=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level('/Game/VisualProof/VisualProofLevel')
props=json.loads((r/'Evidence/scene-prop-import.json').read_text())
# This prefix belongs solely to this repeatable generator.
for a in list(actors.get_all_level_actors()):
 if a.get_actor_label().startswith('YARD_'):actors.destroy_actor(a)
 elif isinstance(a,u.StaticMeshActor):a.set_actor_hidden_in_game(True);a.set_actor_enable_collision(False)
 elif isinstance(a,u.ExponentialHeightFog):actors.destroy_actor(a)
def E(m,c):return L.create_material_expression(m,c)
def C(m,v):e=E(m,u.MaterialExpressionConstant);e.set_editor_property('r',v);return e
def V(m,v):e=E(m,u.MaterialExpressionConstant3Vector);e.set_editor_property('constant',u.LinearColor(*v,1));return e
def link(a,o,b,i):assert L.connect_material_expressions(a,o,b,i),(o,i)
def op(m,c,a,b):e=E(m,c);link(a,'',e,'A');link(b,'',e,'B');return e
def lerp(m,a,b,t):e=E(m,u.MaterialExpressionLinearInterpolate);link(a,'',e,'A');link(b,'',e,'B');link(t,'',e,'Alpha');return e
# Non-uniform weathered asphalt: blended scales, surface normals and damp patches.
m=u.load_asset('/Game/VisualProof/Materials/YardSurface') or A.create_asset('YardSurface','/Game/VisualProof/Materials',u.Material,u.MaterialFactoryNew());L.delete_all_material_expressions(m)
pos=E(m,u.MaterialExpressionWorldPosition);xy=E(m,u.MaterialExpressionComponentMask);xy.set_editor_property('r',True);xy.set_editor_property('g',True);link(pos,'',xy,'')
uv=op(m,u.MaterialExpressionMultiply,xy,C(m,1/300))
uv2=op(m,u.MaterialExpressionMultiply,xy,C(m,1/710))
noise=E(m,u.MaterialExpressionNoise);noise.set_editor_property('scale',.0012);noise.set_editor_property('levels',3);noise.set_editor_property('quality',1);noise.set_editor_property('output_min',0);noise.set_editor_property('output_max',1)
def sample(name,normal=False,coords=uv):
 e=E(m,u.MaterialExpressionTextureSample);e.set_editor_property('texture',u.load_asset('/Game/VisualProof/Environment/asphalt_02_'+name+'_1k'));e.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR if name=='diff' else u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR);link(coords,'',e,'UVs');return e
base=lerp(m,sample('diff'),sample('diff',coords=uv2),noise)
puddle=op(m,u.MaterialExpressionMultiply,op(m,u.MaterialExpressionSubtract,noise,C(m,.58)),C(m,3.6));clamp=E(m,u.MaterialExpressionClamp);link(puddle,'',clamp,'')
base=op(m,u.MaterialExpressionMultiply,base,op(m,u.MaterialExpressionSubtract,C(m,1),op(m,u.MaterialExpressionMultiply,clamp,C(m,.45))))
assert L.connect_material_property(base,'',u.MaterialProperty.MP_BASE_COLOR)
rough=E(m,u.MaterialExpressionComponentMask);rough.set_editor_property('r',True);rough.set_editor_property('g',False);link(sample('rough'),'R',rough,'')
assert L.connect_material_property(lerp(m,rough,C(m,.16),clamp),'',u.MaterialProperty.MP_ROUGHNESS)
assert L.connect_material_property(lerp(m,sample('nor_dx',True),V(m,(0,0,1)),clamp),'',u.MaterialProperty.MP_NORMAL)
L.recompile_material(m);EA.save_loaded_asset(m)
cube=u.load_asset('/Engine/BasicShapes/Cube')
def spawn(label,mesh,position,rotation=0,scale=1,mat=None,center_base=False):
 a=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*position),u.Rotator(pitch=0,yaw=rotation,roll=0));a.set_actor_label('YARD_'+label);a.static_mesh_component.set_static_mesh(mesh);a.set_actor_scale3d(u.Vector(*(scale if isinstance(scale,tuple) else (scale,scale,scale))))
 if center_base:
  b=mesh.get_bounds();sc=a.get_actor_scale3d();off=u.Vector(-b.origin.x*sc.x,-b.origin.y*sc.y,-(b.origin.z-b.box_extent.z)*sc.z);off=u.MathLibrary.rotate_angle_axis(off,rotation,u.Vector(0,0,1));a.set_actor_location(u.Vector(*position)+off,False,False)
 if mat:a.static_mesh_component.set_material(0,mat)
 return a
spawn('Continuous asphalt',cube,(0,0,-30),scale=(400,400,.6),mat=m)
barrier=u.load_asset(props['concrete_road_barrier_02'][0]['path']);barrel=u.load_asset(props['Barrel_01'][0]['path'])
for side in [-1,1]:
 for group in [-1,1]:
  for j in range(4):spawn('Weathered concrete barrier',barrier,(group*1450+j*157,side*1250,1),rotation=0)
 for x,y in [(-1900,side*1450),(1800,side*1400)]:
  for i in range(4):spawn('Fuel drum',barrel,(x+(i%2)*64,y+(i//2)*65,1),rotation=i*37)
# The overhead service crane has its original component-space pivots baked by glTF.
for item in props['overhead_crane']:spawn('Service crane',u.load_asset(item['path']),(-1000,-1000,800),scale=.7)
steel=u.load_asset('/Game/VisualProof/Materials/Gunmetal');concrete=barrier.get_material(0)
for x in [-1430,-570]:
 spawn('Crane footing',cube,(x,-1000,30),scale=(1.5,1.5,.6),mat=concrete)
 for y in [-1050,-950]:spawn('Steel column flange',cube,(x,y,400),scale=(.48,.055,8),mat=steel)
 spawn('Steel column web',cube,(x,-1000,400),scale=(.065,1,8),mat=steel)
rng=random.Random(511)
rocks=[u.load_asset(i['path']) for i in props['sand_rocks_small_01']]
grasses=[u.load_asset(i['path']) for i in props['grass_medium_01']]
for i in range(24):
 x=rng.uniform(-3300,3300);y=rng.choice([-1,1])*rng.uniform(950,2400)
 mesh=rng.choice(rocks);extent=mesh.get_bounds().box_extent;scale=rng.uniform(.7,1.3)
 spawn('Scanned aggregate',mesh,(x,y,-18),rotation=rng.uniform(0,360),scale=scale,center_base=True)
for i in range(140):
 mesh=rng.choice(grasses);extent=mesh.get_bounds().box_extent;scale=rng.uniform(.8,1.5)
 a=spawn('Roadside weeds',mesh,(rng.uniform(-3300,3300),rng.choice([-1,1])*rng.uniform(1300,2500),0),rotation=rng.uniform(0,360),scale=scale,center_base=True)
 a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
for a in actors.get_all_level_actors():
 if isinstance(a,u.DirectionalLight):
  a.light_component.set_editor_property('intensity',20000);a.light_component.set_editor_property('light_source_angle',.8);a.light_component.set_editor_property('use_temperature',True);a.light_component.set_editor_property('temperature',5800);a.set_actor_rotation(u.Rotator(pitch=-32,yaw=-115,roll=0),False)
 if isinstance(a,u.SkyLight):a.light_component.set_editor_property('intensity',4000)
 if isinstance(a,u.RectLight):a.light_component.set_editor_property('intensity',0)
fog=actors.spawn_actor_from_class(u.ExponentialHeightFog,u.Vector(0,0,-100));fog.set_actor_label('YARD_Atmosphere');fog.component.set_editor_property('fog_density',.008);fog.component.set_editor_property('enable_volumetric_fog',True)
levels.save_current_level();EA.save_directory('/Game/VisualProof',only_if_is_dirty=False,recursive=True)
u.log('PF_YARD_SCENE_PASS')
