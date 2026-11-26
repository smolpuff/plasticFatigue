"""Project-authored crew, using the modular Blender/FBX pipeline used by Combots.
Metres, X forward, separate anatomical pivots. No original-game assets.
Appearance/animation are authored interpretations, not native mesh recovery.
"""
import bpy, bmesh, math, json
from pathlib import Path
from mathutils import Vector, Matrix
R=Path(__file__).resolve().parents[2]; OUT=R/'Art/Generated/Crew';OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC';S.unit_settings.scale_length=1
PIV={'Body':(0,0,1.15),'Head':(0,0,1.57),'Pelvis':(0,0,.96)}
for side,y in [('L',-.24),('R',.24)]:
 PIV.update({f'UpperArm_{side}':(0,y,1.43),f'Forearm_{side}':(0,y,1.16),f'Hand_{side}':(.015,y,.93),f'Thigh_{side}':(0,y*.46,.94),f'Shin_{side}':(.015,y*.46,.51),f'Foot_{side}':(.025,y*.46,.105)})
PARTS={k:[] for k in PIV};part='Body';mats=[]
for name,col,metal,rough in [('Suit',(.08,.13,.18,1),.02,.78),('Armor',(.13,.24,.34,1),.35,.4),('Trim',(.64,.69,.7,1),.35,.43),('Seal',(.018,.023,.026,1),.02,.65),('Metal',(.3,.34,.36,1),.85,.3),('Visor',(.025,.12,.16,1),.6,.18),('Warning',(.52,.37,.13,1),.2,.5)]:
 m=bpy.data.materials.new(name);m.use_nodes=True;m.diffuse_color=col;b=m.node_tree.nodes.get('Principled BSDF');b.inputs['Base Color'].default_value=col;b.inputs['Metallic'].default_value=metal;b.inputs['Roughness'].default_value=rough;mats.append(m)
def finish(o,mat=0,bevel=0):
 o.data.materials.append(mats[mat]);o['CrewPart']=part
 if bevel:
  bpy.context.view_layer.objects.active=o;mod=o.modifiers.new('Manufactured edge','BEVEL');mod.width=bevel;mod.segments=3;bpy.ops.object.modifier_apply(modifier=mod.name)
 for f in o.data.polygons:f.use_smooth=True
 PARTS[part].append(o);return o
def loft(name,sections,mat=0,n=32):
 # Sections: z, centre x/y, fore-aft/side radii. Oval lofts form fitted anatomy.
 vs=[]
 for z,x,y,rx,ry in sections:
  for i in range(n):
   a=i*math.tau/n;vs.append((x+rx*math.cos(a),y+ry*math.sin(a),z))
 fs=[tuple(reversed(range(n)))]
 for j in range(len(sections)-1):
  for i in range(n):fs.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
 fs.append(tuple(range((len(sections)-1)*n,len(sections)*n)))
 d=bpy.data.meshes.new(name);d.from_pydata(vs,[],fs);d.update();o=bpy.data.objects.new(name,d);S.collection.objects.link(o);return finish(o,mat)
def ell(name,p,r,mat=0):
 bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=20,location=p);o=bpy.context.object;o.name=name;o.scale=r;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);return finish(o,mat)
def box(name,p,size,mat=1,bevel=.008):
 bpy.ops.mesh.primitive_cube_add(size=1,location=p);o=bpy.context.object;o.name=name;o.dimensions=size;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);return finish(o,mat,bevel)
def cable(name,points,r,mat=3):
 d=bpy.data.curves.new(name,'CURVE');d.dimensions='3D';d.resolution_u=8;d.bevel_depth=r;d.bevel_resolution=2;s=d.splines.new('BEZIER');s.bezier_points.add(len(points)-1)
 for b,p in zip(s.bezier_points,points):b.co=p;b.handle_left_type=b.handle_right_type='AUTO'
 o=bpy.data.objects.new(name,d);S.collection.objects.link(o);bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.convert(target='MESH');o.select_set(False);return finish(o,mat)
def band(name,z,rx,ry,x=0,y=0,mat=3,t=.006):
 return cable(name,[(x+rx*math.cos(i*math.tau/32),y+ry*math.sin(i*math.tau/32),z) for i in range(33)],t,mat)
loft('Tailored pressure suit',[(.98,0,0,.12,.14),(1.07,0,0,.115,.155),(1.18,0,0,.14,.195),(1.34,-.012,0,.14,.215),(1.43,-.02,0,.105,.18),(1.48,-.01,0,.08,.11)])
loft('Fitted chest cuirass',[(1.14,.035,0,.105,.155),(1.18,.045,0,.13,.175),(1.32,.035,0,.145,.19),(1.39,.02,0,.115,.17)],1)
for sy in [-1,1]:
 cable('Chest harness',[(.08,sy*.12,1.44),(.17,sy*.125,1.32),(.165,sy*.13,1.18),(.11,sy*.125,1.06)],.016,3)
 box('Harness latch',(.182,sy*.125,1.28),(.025,.046,.055),4,.004)
for i in range(4):cable('Abdominal fabric fold',[(.10,-.1,1.02+i*.025),(.13,0,1.03+i*.025),(.10,.1,1.02+i*.025)],.004,0)
box('Chest identity panel',(.187,0,1.31),(.018,.10,.045),2,.005)
for i in range(3):box('Rank marking',(.198,-.032+i*.031,1.31),(.004,.009,.024),6,.001)
box('Life-support pack',(-.16,0,1.27),(.18,.265,.32),1,.025)
for sy in [-1,1]:
 loft('Pack pressure cylinder',[(1.10,-.21,sy*.10,.04,.04),(1.13,-.21,sy*.10,.055,.055),(1.36,-.21,sy*.10,.055,.055),(1.40,-.21,sy*.10,.035,.035)],4)
 cable('Protected breathing line',[(-.24,sy*.1,1.35),(-.14,sy*.16,1.46),(-.03,sy*.095,1.50)],.013,3)
for i in range(6):box('Pack radiator blade',(-.258,0,1.16+i*.031),(.015,.13,.009),4,.002)
part='Head'
loft('Flexible neck seal',[(1.46,0,0,.075,.075),(1.53,0,0,.08,.08)],3)
for z in [1.48,1.50,1.52]:band('Neck seal rib',z,.081,.081,t=.003)
ell('Helmet shell',(0,0,1.65),(.125,.125,.145),2)
ell('Helmet face shield',(.073,0,1.655),(.08,.112,.087),5)
band('Helmet lower rim',1.565,.098,.108,mat=1,t=.012)
box('Armored brow',(.093,0,1.735),(.067,.197,.025),1,.009)
for sy in [-1,1]:
 ell('Ear communication pod',(-.015,sy*.126,1.65),(.06,.025,.073),1)
 box('Ear fastener',(.018,sy*.15,1.65),(.015,.01,.018),4,.003)
 cable('Visor gasket',[(.115,sy*.085,1.59),(.145,sy*.075,1.65),(.11,sy*.08,1.714)],.005,3)
box('Chin filter',(.11,0,1.56),(.06,.10,.045),1,.01)
for i in range(5):box('Respirator grille',(.143,-.033+i*.016,1.56),(.005,.006,.021),3,.001)
part='Pelvis';loft('Hip suit',[(.85,0,0,.105,.135),(.94,0,0,.125,.16),(1.03,0,0,.115,.15)])
band('Utility belt',1.01,.128,.16,mat=3,t=.022);box('Belt buckle',(.135,0,1.01),(.025,.058,.045),4,.004)
for sy in [-1,1]:box('Utility pouch',(.08,sy*.16,.94),(.10,.075,.12),0,.013)
for side,y in [('L',-.24),('R',.24)]:
 sign=1 if y>0 else -1;leg=y*.46
 part=f'UpperArm_{side}'
 ell('Shoulder sleeve',(0,y,1.41),(.095,.10,.105));ell('Shoulder cap',(-.008,y+sign*.025,1.44),(.10,.105,.08),1)
 loft('Upper arm sleeve',[(1.18,0,y,.065,.065),(1.25,-.007,y,.08,.079),(1.36,-.012,y,.085,.08),(1.43,0,y,.075,.075)])
 for z in [1.22,1.25]:band('Elbow sleeve pleat',z,.07,.071,y=y,mat=0,t=.005)
 part=f'Forearm_{side}'
 ell('Elbow seal',(0,y,1.16),(.067,.068,.067),3)
 loft('Forearm gauntlet',[(.96,.005,y,.055,.06),(1.0,0,y,.067,.075),(1.12,-.008,y,.071,.075),(1.17,0,y,.06,.06)],1)
 band('Gauntlet cuff',.972,.061,.067,y=y,mat=2,t=.009)
 box('Wrist terminal',(.061,y,1.045),(.035,.075,.06),3,.006);box('Wrist display',(.081,y,1.049),(.007,.052,.038),5,.002)
 part=f'Hand_{side}';ell('Glove palm',(.015,y,.91),(.055,.047,.065),0)
 for digit in range(4):
  dy=(digit-1.5)*.021;ell('Gloved finger',(.026,y+dy,.855),(.020,.011,.038),3);ell('Knuckle cap',(.059,y+dy,.91),(.015,.012,.018),1)
 ell('Thumb',(.025,y+sign*.049,.902),(.025,.018,.04),0)
 part=f'Thigh_{side}'
 loft('Trouser thigh',[(.53,.015,leg,.075,.078),(.62,.0,leg,.09,.09),(.77,-.01,leg,.105,.10),(.91,0,leg,.098,.09)])
 loft('Thigh armor',[(.64,.045,leg,.073,.075),(.78,.045,leg,.08,.085),(.86,.035,leg,.075,.078)],1)
 for z in [.59,.62]:band('Trouser knee fold',z,.082,.082,x=.005,y=leg,mat=0,t=.005)
 part=f'Shin_{side}';ell('Knee joint',(.015,leg,.51),(.075,.077,.075),3);ell('Knee guard',(.073,leg,.52),(.055,.075,.078),2)
 loft('Calf suit',[(.16,0,leg,.057,.06),(.24,-.012,leg,.067,.068),(.37,-.02,leg,.08,.073),(.48,.005,leg,.067,.07)])
 loft('Shin guard',[(.20,.04,leg,.045,.05),(.35,.04,leg,.055,.06),(.44,.04,leg,.05,.054)],1)
 for z in [.19,.41]:band('Calf strap',z,.07,.075,y=leg,mat=3,t=.008)
 part=f'Foot_{side}'
 loft('Boot ankle',[(.07,.025,leg,.08,.075),(.16,.015,leg,.067,.067),(.23,.005,leg,.061,.065)],3)
 ell('Boot toe',(.082,leg,.075),(.145,.08,.07),0)
 box('Boot sole',(.064,leg,.028),(.30,.165,.04),3,.014)
 for x in [-.05,0,.05,.10,.15,.19]:box('Sole tread',(x,leg,.009),(.018,.15,.015),3,.002)
 for z in [.105,.13,.155]:cable('Boot lace',[(.073,leg-.036,z),(.089,leg+.036,z+.007)],.003,4)

# Preserve editable subassemblies; rigid bone parenting matches runtime modules.
bpy.ops.object.select_all(action='DESELECT');bpy.ops.object.armature_add();rig=bpy.context.object;rig.name='Crew_PivotRig'
bpy.ops.object.mode_set(mode='EDIT');rig.data.edit_bones.remove(rig.data.edit_bones[0])
for name,pivot in PIV.items():
 b=rig.data.edit_bones.new(name);b.head=pivot;b.tail=Vector(pivot)+Vector((0,0,.10))
parents={'Body':'Pelvis','Head':'Body'}
for side in ['L','R']:
 for child,parent in [('UpperArm','Body'),('Forearm','UpperArm'),('Hand','Forearm'),('Thigh','Pelvis'),('Shin','Thigh'),('Foot','Shin')]:
  parents[child+'_'+side]=parent if parent in ('Body','Pelvis') else parent+'_'+side
for child,parent in parents.items():
 rig.data.edit_bones[child].parent=rig.data.edit_bones[parent]
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()
for name,objects in PARTS.items():
 for o in objects:
  # Physical UVs use the same projection convention as current modular Combots.
  for uv in list(o.data.uv_layers):o.data.uv_layers.remove(uv)
  uv=o.data.uv_layers.new(name='PhysicalSurfaceUV')
  for f in o.data.polygons:
   axis=max(range(3),key=lambda k:abs(f.normal[k]));axes=[k for k in range(3) if k!=axis]
   for li in f.loop_indices:
    q=o.matrix_world@o.data.vertices[o.data.loops[li].vertex_index].co;uv.data[li].uv=(q[axes[0]]*4,q[axes[1]]*4)
  o['JointPivotMetres']=PIV[name]
  world=o.matrix_world.copy()
  o.parent=rig
  o.parent_type='BONE'
  o.parent_bone=name
  o.matrix_world=world
# A tightly framed three-quarter portrait comes from the same editable mesh.
def aim(obj,point):
 obj.rotation_euler=(Vector(point)-obj.location).to_track_quat('-Z','Y').to_euler()
def area(name,position,color,energy,size):
 light=bpy.data.lights.new(name,'AREA');light.color=color;light.energy=energy;light.shape='DISK';light.size=size
 obj=bpy.data.objects.new(name,light);S.collection.objects.link(obj);obj.location=position;aim(obj,(0,0,1.54))
area('Softbox',(1.3,-1.2,2.7),(1,.87,.74),105,1.2)
area('Fill',(.7,1.5,1.8),(.57,.74,1),65,1.4)
area('Rim',(-1.4,.4,2),(.64,.82,1),160,.9)
bpy.ops.object.camera_add(location=(1.5,-.85,1.79))
S.camera=bpy.context.object;aim(S.camera,(0,0,1.54));S.camera.data.type='ORTHO';S.camera.data.ortho_scale=.57
S.render.engine='CYCLES';S.cycles.samples=20;S.cycles.use_denoising=True
S.render.resolution_x=384;S.render.resolution_y=384;S.render.resolution_percentage=100
S.render.film_transparent=True;S.render.filepath=str(OUT/'CrewPortrait.png')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(R/'Art/Source/Crew.blend'))
bpy.ops.render.render(write_still=True)
manifest={'schema':'pf.crew-art.v1','author':'Project-authored crew geometry','license':'Project-authored; no third-party meshes or original payloads','fidelity':'INFERRED new armored human pilot; native appearance/animation unverified','pipeline':'Same modular static mesh FBX, pivots, physical UV, PBR and runtime joint animation as existing Combots','pivots_cm':{k:[v*100 for v in p] for k,p in PIV.items()},'parts':[]}
for name,objects in PARTS.items():
 bpy.ops.object.select_all(action='DESELECT')
 for o in objects:
  world=o.matrix_world.copy()
  o.parent=None
  o.matrix_world=world
  o.select_set(True)
 bpy.context.view_layer.objects.active=objects[0];bpy.ops.object.join();o=bpy.context.object;o.name=name
 S.cursor.location=PIV[name];bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0);bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
 bounds=[[min(v[k] for v in o.bound_box)*100 for k in range(3)],[max(v[k] for v in o.bound_box)*100 for k in range(3)]]
 triangles=sum(len(f.vertices)-2 for f in o.data.polygons)
 o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))))
 bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free()
 bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,bake_anim=False,path_mode='STRIP')
 manifest['parts'].append({'name':name,'triangles':triangles,'expected_bounds_cm':bounds})
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2));print('PF_CREW_EXPORTED',sum(p['triangles'] for p in manifest['parts']),flush=True)
