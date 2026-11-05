"""Bounded development-world representations, not final native catalog art.
New project-authored geometry. Does not read/change the accepted mech source.
"""
import bpy,bmesh,math,json
from pathlib import Path
from mathutils import Vector,Matrix
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'Art/Generated/WorldFixtures';OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC';bpy.context.scene.unit_settings.scale_length=1
materials=[]
for name,color in [('Paint_Blue',(.025,.12,.32,1)),('Paint_White',(.7,.76,.8,1)),('Gunmetal',(.04,.05,.06,1)),('Steel',(.32,.36,.39,1)),('Rubber',(.012,.015,.02,1)),('Optics',(.02,.3,.4,1)),('Warning',(.8,.42,.04,1))]:
 m=bpy.data.materials.new(name);m.diffuse_color=color;materials.append(m)
parts={};current=None
def finish(obj,mat=2,bevel=.025,smooth=False):
 obj.data.materials.append(materials[mat]);bpy.context.view_layer.objects.active=obj
 if bevel:
  mod=obj.modifiers.new('Machined bevels','BEVEL');mod.width=bevel;mod.segments=4;bpy.ops.object.modifier_apply(modifier=mod.name)
 if smooth:
  for p in obj.data.polygons:p.use_smooth=True
 if bevel:
  mod=obj.modifiers.new('Weighted mechanical normals','WEIGHTED_NORMAL');mod.keep_sharp=True;bpy.ops.object.modifier_apply(modifier=mod.name)
 parts[current].append(obj);return obj
def box(name,p,d,mat=2,bevel=.025,rot=None):
 bpy.ops.mesh.primitive_cube_add(size=1,location=p);o=bpy.context.object;o.name=name;o.dimensions=d;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 if rot:o.rotation_euler=rot
 return finish(o,mat,bevel)
def tube(name,a,b,r,mat=3,vertices=48):
 a,b=Vector(a),Vector(b);v=b-a;bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=r,depth=v.length,location=(a+b)/2);o=bpy.context.object;o.name=name;o.rotation_euler=v.to_track_quat('Z','Y').to_euler();return finish(o,mat,.012,True)
def panel(name,p,d,mat=0):return box(name,p,d,mat,min(.07,min(d)/5))
def vents(p,count,along='x'):
 for i in range(count):
  x,y,z=p;box('Cooling fin',(x+i*.095 if along=='x' else x,y+i*.095 if along=='y' else y,z),(.04,.36,.07) if along=='x' else (.36,.04,.07),2,.008)
def bolts(points):
 for x,y,z in points:tube('Captive fastener',(x,y,z),(x,y,z+.035),.035,3,12)
current='HoverTruck';parts[current]=[]
panel('Lower chassis',(0,0,.8),(3.7,2.1,.55),2);panel('Armored service hull',(0,0,1.15),(3.8,2.15,.55),0)
panel('Cab',(1.05,0,1.7),(1.35,1.85,.8),1);panel('Front windshield',(1.735,0,1.77),(.025,1.43,.4),5)
for side in [-1,1]:
 panel('Side window',(1.05,side*.936,1.78),(.78,.025,.36),5)
 for x in [-1.25,1.25]:
  panel('Hover suspension',(x,side*1.22,.48),(1.15,.62,.4),2);panel('Hover pad top',(x,side*1.22,.72),(.95,.56,.13),1)
  for f in range(6):box('Pad louver',(x-.38+f*.15,side*1.54,.49),(.07,.03,.17),3,.008)
  tube('Suspension ram',(x,side*.75,.9),(x,side*1.18,.58),.07,3)
 tube('Service tank',(-1.5,side*.54,1.65),(-.12,side*.54,1.65),.32,1)
 for x in [-1.36,-.31]:tube('Tank hoop',(x-.04,side*.54,1.65),(x+.04,side*.54,1.65),.34,3)
 panel('Door panel',(.8,side*1.09,1.18),(.9,.045,.43),0)
 box('Handle',(.85,side*1.13,1.35),(.24,.04,.04),3,.01)
 panel('Running light',(1.83,side*.7,1.03),(.05,.2,.12),5)
vents((-.9,-.18,2.02),9)
box('Utility boom',(-.3,0,2.1),(1.2,.22,.24),6,.04,rot=(0,-.45,0));tube('Boom ram',(-.7,0,1.6),(.25,0,2.45),.08,3)
box('Tool head',(.3,0,2.4),(.35,.52,.35),2,.04)
bolts([(x,y,1.46) for x in [-1.5,-.6,.3,1.5] for y in [-.85,.85]])
current='HoverJet';parts[current]=[]
panel('Aerodynamic fuselage',(0,0,1),(4.6,1.25,.65),1);panel('Nose armor',(2.02,0,1),(1.05,.83,.43),0)
panel('Cockpit',(1.0,0,1.46),(1.4,.86,.36),5)
for side in [-1,1]:
 # Swept wing with actual airfoil thickness and machined leading edges.
 verts=[(1.1,side*.45,.98),(-.35,side*3.2,.85),(-1.5,side*3.4,.85),(-1.7,side*.45,.98)]
 vertices=verts+[(x,y,z-.14) for x,y,z in verts];faces=[(0,1,2,3),(7,6,5,4)]+[(i,(i+1)%4,(i+1)%4+4,i+4) for i in range(4)]
 mesh=bpy.data.meshes.new('Swept airfoil');mesh.from_pydata(vertices,[],faces);mesh.update();o=bpy.data.objects.new('Swept airfoil',mesh);bpy.context.collection.objects.link(o);finish(o,0,.025)
 tube('Turbine',(-2.35,side*1.0,.95),(-.8,side*1.0,.95),.43,2)
 for x in [-2.3,-2.16,-.9]:tube('Turbine ring',(x-.04,side*1.,.95),(x+.04,side*1.,.95),.45,3)
 tube('Exhaust glow',(-2.4,side*1.,.95),(-2.37,side*1.,.95),.28,5)
 panel('Tail stabilizer',(-1.65,side*.55,1.73),(.95,.1,1.25),1)
 panel('Wing marker',(-.65,side*2.3,.98),(.7,.3,.07),1)
vents((-.8,-.2,1.37),10);bolts([(x,y,1.36) for x in [-1.8,-1.,-.2] for y in [-.5,.5]])
current='CryoFarm';parts[current]=[]
panel('Foundation',(0,0,.2),(7.,5.2,.4),2);panel('Deck',(0,0,.45),(6.7,4.9,.18),3)
for x in [-3.2,3.2]:
 for y in [-2.3,2.3]:box('Foundation foot',(x,y,.16),(.65,.65,.32),6,.04)
panel('Control block',(2.0,0,1.95),(2.1,4.25,2.8),1)
for side in [-1,1]:
 panel('Control blue armor',(2.0,side*2.16,2.0),(1.8,.08,1.1),0);panel('Control window',(2.0,side*2.21,2.6),(1.4,.05,.35),5)
 for x in [-2.35,-.8,.75]:
  tube('Cryogenic pod',(x,side*1.42,.6),(x,side*1.42,3.45),.53,1,64)
  for z in [.72,1.05,2.9,3.35]:tube('Reinforced pod collar',(x,side*1.42,z-.06),(x,side*1.42,z+.06),.57,3)
  panel('Pod status window',(x,side*1.96,2.05),(.32,.055,1.5),5)
  tube('Pod supply',(x,side*1.42,3.52),(x,side*.42,3.52),.075,3)
  bolts([(x-.3,side*1.42,3.51),(x+.3,side*1.42,3.51)])
 tube('Cooling tower',(2.8,side*1.6,3.3),(2.8,side*1.6,4.6),.22,2)
 for z in [3.5,3.8,4.1,4.4]:tube('Tower collar',(2.8,side*1.6,z-.03),(2.8,side*1.6,z+.03),.26,3)
for y in [-.36,.36]:tube('Cryogenic distribution',(-2.8,y,3.52),(2.6,y,3.52),.11,3)
for x in [-2.5,-1.5,-.5,.5]:panel('Service walkway',(x,0,.65),(.85,.65,.12),2)
vents((1.2,-.4,3.4),17)
# World-system fixtures: explicit drill tool and working passage structures.
current='DrillTruck';parts[current]=[]
for original in parts['HoverTruck']:
 copy=original.copy();copy.data=original.data.copy();bpy.context.collection.objects.link(copy);parts[current].append(copy)
tube('Drill shaft',(1.7,0,1.15),(3.1,0,1.15),.15,3)
for n in range(12):
 x=1.85+n*.115;r=.48-n*.022;tube('Cutting disk',(x-.035,0,1.15),(x+.035,0,1.15),r,3,32)
 for side in [-1,1]:box('Carbide tooth',(x,side*r,1.15),(.1,.08,.1),2,.012)
panel('Drill ram guard',(1.8,0,1.15),(.5,.72,.75),0)
current='Elevator';parts[current]=[]
panel('Elevator foundation',(0,0,.18),(7.,7.,.36),2);panel('Lift deck',(0,0,.44),(5.6,5.6,.16),3)
for x in [-3.,3.]:
 for y in [-3.,3.]:
  panel('Lift tower',(x,y,3.8),(.5,.5,7.2),1);tube('Lift hydraulic',(x*.93,y*.93,.7),(x*.93,y*.93,6.6),.1,3)
  panel('Tower protection',(x,y,1.1),(.75,.75,1.1),0)
for y in [-3.,3.]:panel('Upper girder',(0,y,7.4),(6.5,.45,.5),0)
for x in [-3.,3.]:panel('Upper girder',(x,0,7.4),(.45,6.5,.5),0)
for x in [-2.5,2.5]:
 for n in range(12):box('Safety stripe',(x,-2.4+n*.4,.55),(.2,.18,.025),6,.004)
current='Outpost';parts[current]=[]
tube('Receiving platform',(0,0,.05),(0,0,.5),3.6,2,64);tube('Landing deck',(0,0,.5),(0,0,.64),2.9,3,64)
for n in range(8):
 angle=n*math.tau/8;x,y=math.cos(angle)*3.1,math.sin(angle)*3.1
 panel('Pad armor',(x,y,.7),(1.2,.7,.3),0)
 tube('Power column',(x,y,.65),(x,y,2.4),.17,1)
 tube('Optical pad beacon',(x,y,2.35),(x,y,2.5),.14,5)
for side in [-1,1]:
 panel('Outpost controller',(-2.7,side*1.2,1.6),(.8,1.,1.7),1);panel('Controller display',(-2.26,side*1.2,1.8),(.04,.6,.5),5)
for n in range(3):tube('Deck induction ring',(0,0,.67+n*.03),(0,0,.69+n*.03),1.2+n*.32,5,64)
# Functional break-up pieces reuse exactly the existing authored farm geometry.
# This mode does not save/re-export the intact fixtures or accepted mech/city.
import sys
if '--breakup-only' in sys.argv:
 groups={i:[] for i in range(9)}
 for original in parts['CryoFarm']:
  x,y,z=original.location;name=original.name
  if z<.71:group=0
  elif name.startswith(('Cryogenic distribution','Pod supply')):group=8
  elif x>1.1:group=1
  else:group=2+min(range(3),key=lambda n:abs(x-[-2.35,-.8,.75][n]))*2+(1 if y>0 else 0)
  copy=original.copy();copy.data=original.data.copy();bpy.context.collection.objects.link(copy);groups[group].append(copy)
 manifest={'schema':'pf.fixture-breakup.v1','provenance':'New partitions of project-authored CryoFarm geometry; no original-game assets','entities':[]}
 for index,objects in groups.items():
  bpy.ops.object.select_all(action='DESELECT')
  for o in objects:o.select_set(True)
  bpy.context.view_layer.objects.active=objects[0];bpy.ops.object.join();o=bpy.context.object;name=f'CryoFarm_Break{index}';o.name=name;bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
  lo=Vector([min(v[i] for v in o.bound_box) for i in range(3)]);hi=Vector([max(v[i] for v in o.bound_box) for i in range(3)]);pivot=(lo+hi)*.5;bpy.context.scene.cursor.location=pivot;bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0)
  bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.012);bpy.ops.object.mode_set(mode='OBJECT')
  bounds=[[round(min(v[i] for v in o.bound_box)*100,3) for i in range(3)],[round(max(v[i] for v in o.bound_box)*100,3) for i in range(3)]]
  o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))));bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free();o.data.update()
  bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,bake_anim=False,path_mode='STRIP')
  manifest['entities'].append({'name':name,'offset_cm':[round(v*100,3) for v in pivot],'bounds_cm':bounds,'triangles':sum(len(p.vertices)-2 for p in o.data.polygons)})
 (OUT/'breakup-manifest.json').write_text(json.dumps(manifest,indent=2));print('PF_BREAKUP_ART_PASS',json.dumps(manifest));sys.exit(0)
# Preserve editable authored objects, then export joined meshes with verified bounds.
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Art/Source/FixtureEntities.blend'))
manifest={'schema':'pf.fixture-art.v1','author':'Newly authored project geometry','status':'Development world representations, not final native production art','license':'Project-authored; no original-game payload used','entities':[]}
for name,objects in parts.items():
 bpy.ops.object.select_all(action='DESELECT')
 for o in objects:o.select_set(True)
 bpy.context.view_layer.objects.active=objects[0];bpy.ops.object.join();o=bpy.context.object;o.name=name;bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0);bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
 bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.012);bpy.ops.object.mode_set(mode='OBJECT')
 bounds=[[round(min(v[i] for v in o.bound_box)*100,3) for i in range(3)],[round(max(v[i] for v in o.bound_box)*100,3) for i in range(3)]]
 o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))));bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free();o.data.update()
 bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,bake_anim=False,path_mode='STRIP')
 manifest['entities'].append({'name':name,'bounds_cm':bounds,'triangles':sum(len(p.vertices)-2 for p in o.data.polygons)})
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2));print('PF_FIXTURE_ART_PASS',json.dumps(manifest))
