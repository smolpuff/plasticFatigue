"""Three project-authored placeholder kits on the existing 12-piece Blender/UE rig.
No original meshes/textures or new external asset dependency. Existing kit untouched.
"""
import bpy,math,json,bmesh,sys
from pathlib import Path
from mathutils import Vector,Matrix
ROOT=Path(__file__).resolve().parents[2]
BASE=(ROOT/'Tools/Art/build_mech.py').read_text().split("begin('Terrain'")[0]
ONLY=sys.argv[sys.argv.index('--style')+1] if '--style' in sys.argv else None
PART_ONLY=sys.argv[sys.argv.index('--part')+1] if '--part' in sys.argv else None
ALL=json.loads((ROOT/'Art/Generated/FactionCombots/manifest.json').read_text())['variants'] if ONLY else []
for STYLE,NAME in [(1,'RimTech'),(2,'MilAgro'),(3,'Neuropa')]:
 if ONLY and NAME!=ONLY:continue
 exec(compile(BASE,str(ROOT/'Tools/Art/build_mech.py'),'exec'),globals())
 OUT=ROOT/'Art/Generated/FactionCombots'/NAME;OUT.mkdir(parents=True,exist_ok=True)
 def use(part):
  global CURRENT
  CURRENT=part
 def remove_matching(part,terms):
  for obj in list(PARTS[part]['objects']):
   if any(t in obj.name for t in terms):PARTS[part]['objects'].remove(obj);bpy.data.objects.remove(obj,do_unlink=True)
 def shell(name,rings,mat=0,cx=0,cy=0):
  # Compound faceted armor with a deliberately shaped silhouette, not stock cubes.
  n=12;verts=[]
  for z,depth,width in rings:
   for i in range(n):
    a=2*math.pi*i/n;verts.append((cx+depth*math.cos(a),cy+width*math.sin(a),z))
  faces=[tuple(range(n-1,-1,-1)),tuple((len(rings)-1)*n+i for i in range(n))]
  for j in range(len(rings)-1):
   for i in range(n):faces.append((j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i))
  me=bpy.data.meshes.new(name);me.from_pydata(verts,[],faces);me.update();o=bpy.data.objects.new(name,me);scene.collection.objects.link(o);return finish_obj(o,mat,.025)
 # Head/neck are carried by the torso component; shoulders/limbs keep exact existing pivots.
 remove_matching('Torso',['Low integrated command cowl','Armored panoramic sight','Recessed panoramic glass'])
 use('Torso');heavy=STYLE==2;sleek=STYLE==3
 shell('Contoured layered pectoral chassis',[(4.35,.58,.70),(4.65,.80,1.05),(5.25,.94,1.40 if heavy else 1.25),(5.72,.62,1.15)],0)
 for side in [-1,1]:
  armor('Split overlapping chest plate',(1.00,side*.63,5.31),(.18,1.04,.70),1 if sleek else 0,.65)
  for j in range(3):armor('Abdominal floating lamella',(.77,side*.42,4.47+j*.16),(.16,.72,.10),1,.7)
  piston((.56,side*.92,4.30),(.70,side*1.05,5.03),.09 if heavy else .065)
 cylinder('Exposed neck spindle',(.03,0,5.8),(.03,0,6.23),.22,3)
 ring('Neck armored bearing',(.03,0,6.06),.25,.045,2,'Z')
 shell('Recognizable armored helmet',[(6.10,.25,.28),(6.25,.42,.40),(6.61 if not heavy else 6.78,.36,.38),(6.78 if not heavy else 6.96,.18,.23)],0,cx=.12)
 armor('Inset face and cheek mask',(.51,0,6.36),(.12,.58,.43),1,.7)
 armor('Helmet visor recess',(.59,0,6.51),(.09,.63,.14),4,.72)
 box('Optical visor glass',(.646,0,6.51),(.018,.48,.065),6,.008)
 for side in [-1,1]:
  cylinder('Helmet jaw servo',(.25,side*.36,6.24),(.25,side*.43,6.24),.11,3)
  for z in [6.20,6.27,6.34]:box('Respirator cheek grille',(.586,side*.14,z),(.025,.12,.024),2,.004)
 if heavy:
  for side in [-1,1]:
   cylinder('Tall diesel exhaust',(-.88,side*.83,5.68),(-.88,side*.83,6.90),.16,2)
   for z in [6.15,6.42,6.69]:ring('Exhaust segmented collar',(-.88,side*.83,z),.17,.035,3,'Z')
   armor('Heavy ribbed clavicle',(.55,side*.9,5.86),(.65,.9,.25),0,.7)
 if sleek:
  for side in [-1,1]:
   armor('Swept high technology dorsal vane',(-.62,side*.9,6.12),(.45,.20,1.02),1,.42)
   cylinder('Sensor mast',(-.16,side*.36,6.64),(-.16,side*.36,7.10),.025,3,16)
   for z in [4.7,4.86,5.02]:armor('Precision chest heat exchanger',(.98,side*.98,z),(.08,.3,.065),2,.65)
 for side,sign in [('L',-1),('R',1)]:
  y=sign*1.74;use('Arm_'+side)
  shell('Compound shoulder carapace',[(5.58,.58,.47),(5.94,.75 if heavy else .64,.73 if heavy else .54),(6.40 if heavy else 6.30,.48,.54 if heavy else .40)],0,cy=y)
  armor('Layered shoulder lip',(.67,y,5.88),(.18,1.3 if heavy else 1.,.21),1,.72)
  if sleek:armor('Swept shoulder fin',(-.16,y+sign*.48,6.23),(.78,.12,.73),0,.38)
  for j in range(3):bolt((.72,y+sign*(j-1)*.18,6.04),r=.026)
  use('Thigh_'+side);armor('Contoured thigh flank',(.27,sign*.69,2.76),(.68,.78 if heavy else .61,.96),1,.7)
  use('Shin_'+side)
  shell('Layered shaped shin greave',[(.58,.27,.30),(1.05,.44 if heavy else .32,.44 if heavy else .33),(1.75,.38,.40),(1.98,.24,.30)],0,cx=.12,cy=sign*.69)
  armor('Angular articulated knee guard',(.52,sign*.69,1.92),(.24,.82 if heavy else .65,.46),1,.68)
  for q in [-1,1]:piston((.12,sign*.69+q*.29,.65),(.13,sign*.69+q*.29,1.57),.06)
  use('Foot_'+side)
  for j in [-1,0,1]:armor('Separate armored toe',(.61,sign*.69+j*.19,.19),(.67,.16,.19),1,.62)
 # Replace forward weapon housings while retaining the detailed forearm joint/core armor.
 remove_matching('Forearm_R',['Ranged weapon','Barrel','barrel','Weapon barrel','Muzzle','muzzle','Weapon sight','R-01'])
 use('Forearm_R');y=1.74
 if heavy:
  cylinder('Rotary receiver',(.62,y,4.21),(1.02,y,4.21),.39,2)
  for a in range(6):
   angle=a*math.tau/6;dy=math.cos(angle)*.24;dz=math.sin(angle)*.24
   cylinder('Six actual Gatling barrels',(1.0,y+dy,4.21+dz),(2.04,y+dy,4.21+dz),.075,3,32)
   cylinder('Dark individual barrel bore',(2.04,y+dy,4.21+dz),(2.055,y+dy,4.21+dz),.052,4,24)
  for x in [1.05,1.65,1.96]:ring('Rotary barrel retention cage',(x,y,4.21),.33,.055,2,'X')
  armor('Ammunition feed armored drum',(.35,y+.55,4.22),(.72,.48,.62),0,.76)
 else:
  armor('Contoured energy weapon receiver',(1.12,y,4.21),(1.0,.68 if not sleek else .51,.58),0,.67)
  cylinder('Precision energy emitter',(1.25,y,4.21),(2.04,y,4.21),.14 if sleek else .21,3)
  for x in [1.2,1.45,1.7,1.95]:ring('Energy focusing collar',(x,y,4.21),.22 if sleek else .28,.035,2,'X')
  cylinder('Inset optical emitter',(2.04,y,4.21),(2.055,y,4.21),.115,6)
  for sign in [-1,1]:armor('Layered cooling shroud',(1.36,y+sign*.25,4.21),(.94,.09,.38),1,.50)
 remove_matching('Forearm_L',['Blade guard','Detachable blade'])
 use('Forearm_L');y=-1.74
 if STYLE==1:
  armor('Armored combat palm',(.38,y,3.54),(.54,.68,.55),2,.8)
  for j in range(4):
   yy=y+(j-1.5)*.15
   for k in range(2):armor('Individual gauntlet finger',(.62-k*.10,yy,3.65-k*.24),(.22,.13,.25),1,.8)
  armor('Gauntlet opposed thumb',(.20,y-.40,3.60),(.35,.18,.30),0,.75)
 elif heavy:
  cylinder('Hammer mechanical grip',(.31,y,3.80),(.31,y,2.90),.12,2)
  shell('Massive contoured hammer head',[(2.50,.28,.62),(2.64,.48,.86),(3.10,.48,.86),(3.24,.28,.62)],3,cx=.31,cy=y)
  for sign in [-1,1]:armor('Hammer impact anvil',(.31,y+sign*.84,2.86),(.84,.22,.58),2,.75)
 else:
  cylinder('Rotary blade axle',(.34,y-.35,3.62),(.34,y+.35,3.62),.17,2)
  ring('Rotary cutting wheel',(.34,y-.38,3.62),.68,.07,3,'Y')
  for j in range(18):
   a=j*math.tau/18
   tooth=armor('Radial faceted blade tooth',(.34+math.cos(a)*.69,y-.38,3.62+math.sin(a)*.69),(.23,.12,.20),3,.45);center=Vector((.34+math.cos(a)*.69,y-.38,3.62));tooth.data.transform(Matrix.Translation(center) @ Matrix.Rotation(-a,4,'Y') @ Matrix.Translation(-center))
  cylinder('Rotary central hub',(.34,y-.41,3.62),(.34,y-.48,3.62),.20,0)
 # Replace inherited rectangular breastplates/pauldrons with sculpted polygon armor.
 remove_matching('Torso',['Floating sloped breastplate','Breastplate top bevel strip','Lower chest stacked plate','Tapered central pressure hull','Recessed armored chest','Lower chest plastron','Split overlapping chest plate'])
 def plate(name,outline,x,thickness,mat):
  vertices=[(x,y,z) for y,z in outline]+[(x+thickness,y,z) for y,z in outline];n=len(outline);faces=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
  me=bpy.data.meshes.new(name);me.from_pydata(vertices,[],faces);me.update();o=bpy.data.objects.new(name,me);scene.collection.objects.link(o);return finish_obj(o,mat,.035)
 use('Torso')
 if heavy:
  outline=[(-1.26,5.62),(-.78,5.86),(.78,5.86),(1.26,5.62),(1.40,5.10),(.77,4.74),(-.77,4.74),(-1.40,5.10)]
  plate('Broad angular assault cuirass backing',outline,.82,.20,1)
  plate('Contoured single assault breastplate',[(y*.88,(z-5.28)*.83+5.28) for y,z in outline],1.03,.13,0)
  for sign in [-1,1]:
   for j in range(5):plate('Diagonal intake vent',[(sign*.79,5.17+j*.08),(sign*1.10,5.26+j*.08),(sign*1.10,5.29+j*.08),(sign*.79,5.20+j*.08)],1.18,.025,2)
 else:
  for sign in [-1,1]:
   outline=[(sign*.13,5.74),(sign*1.04,5.64),(sign*1.32,5.29),(sign*.79,4.94),(sign*.17,5.06)]
   plate('Swept pectoral outer plate',outline,.87,.17,1)
   cy=sum(y for y,z in outline)/len(outline);cz=sum(z for y,z in outline)/len(outline)
   plate('Inset faceted pectoral armor',[(cy+(y-cy)*.84,cz+(z-cz)*.82) for y,z in outline],1.045,.10,0)
  if sleek:plate('Neuropa central energy keystone',[(-.15,5.62),(.15,5.62),(.25,5.20),(0,4.83),(-.25,5.20)],1.11,.11,3)
 for side,sign in [('L',-1),('R',1)]:
  remove_matching('Arm_'+side,['Floating blue shoulder armor','Shoulder layered crown','Shoulder leading armor','Shoulder leading inset','White shoulder end cap','Shoulder crown intake'])
  use('Arm_'+side);y=sign*1.74
  # Compound shells remain separate from arm servos and travel with shoulder joints.
  shell('Outer segmented shoulder shell',[(5.66,.58,.50),(5.95,.76 if heavy else .64,.72 if heavy else .55),(6.32 if not heavy else 6.45,.48,.50 if heavy else .36)],0,cy=y)
  for j in range(3):armor('Overlapping pauldron rim',(.14,y+sign*(.38+j*.07),5.79+j*.14),(.9,.12,.22),1,.62)
 # Persist editable constituent geometry, then export each existing rig piece.
 bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Art/Source'/('Combot_'+NAME+'.blend')))
 record={'style':STYLE,'name':NAME,'author':'Project-authored geometry; existing project kit derivative','status':'Faction-inspired functional placeholder, not original model parity','parts':[]}
 for name,part in PARTS.items():
  if PART_ONLY and name!=PART_ONLY:
   previous=next(v for v in ALL if v['name']==NAME);record['parts'].append(next(p for p in previous['parts'] if p['name']==name));continue
  bpy.ops.object.select_all(action='DESELECT')
  for o in part['objects']:o.select_set(True)
  bpy.context.view_layer.objects.active=part['objects'][0];bpy.ops.object.join();o=bpy.context.object;o.name=name
  scene.cursor.location=Vector(part['pivot']);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0);bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
  bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.015);bpy.ops.object.mode_set(mode='OBJECT')
  bounds=[[round(min(v[i] for v in o.bound_box)*100,4) for i in range(3)],[round(max(v[i] for v in o.bound_box)*100,4) for i in range(3)]]
  triangles=sum(len(f.vertices)-2 for f in o.data.polygons)
  o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))));bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free();o.data.update()
  bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1.,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
  record['parts'].append({'name':name,'triangles':triangles,'expected_bounds_cm':bounds,'materials':[m.name for m in o.data.materials]})
 ALL=[v for v in ALL if v['name']!=NAME];ALL.append(record);print('PF_FACTION_EXPORTED '+NAME,flush=True)
(ROOT/'Art/Generated/FactionCombots/manifest.json').write_text(json.dumps({'variants':ALL,'license':'New project-authored geometry; no third-party model downloads'},indent=2))
print('PF_FACTION_ART_PASS',flush=True)
