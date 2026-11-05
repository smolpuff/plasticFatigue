"""Author an original editable hard-surface pipeline sample; no original-game bytes.
Run with Blender --background --python Tools/Art/build_mech.py.
All dimensions are an artistic proposal in metres, NOT recovered original stats.
"""
import bpy
import json
import math
import random
from pathlib import Path
from mathutils import Vector, Matrix

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Art" / "Generated"
OUT.mkdir(parents=True, exist_ok=True)
random.seed(41)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0
MATERIALS = []
for name, color, metal, rough in [
    ('Paint_Blue', (.023,.105,.27,1), .12,.43),
    ('Paint_White', (.69,.74,.77,1), .08,.47),
    ('Gunmetal', (.045,.057,.066,1), .85,.34),
    ('Steel', (.28,.32,.35,1), .95,.25),
    ('Rubber', (.012,.016,.021,1), .05,.69),
    ('Warning', (.82,.31,.035,1), .4,.37),
    ('Optics', (.055,.25,.30,1), .7,.18),
]:
    m = bpy.data.materials.new(name)
    m.diffuse_color=color
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=color
    bs.inputs['Metallic'].default_value=metal
    bs.inputs['Roughness'].default_value=rough
    MATERIALS.append(m)

PARTS = {}
CURRENT = None

def begin(name, pivot):
    global CURRENT
    CURRENT=name
    PARTS[name]={'pivot':pivot, 'objects':[]}

def finish_obj(obj, material, bevel=0, smooth=False):
    obj.data.materials.append(MATERIALS[material])
    if bevel:
        mod=obj.modifiers.new('Machined radiused edges', 'BEVEL')
        mod.width=bevel
        mod.segments=5
        bpy.context.view_layer.objects.active=obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
    if smooth:
        for p in obj.data.polygons: p.use_smooth=True
    if bevel:
        mod=obj.modifiers.new('Face-weighted machining normals','WEIGHTED_NORMAL')
        mod.keep_sharp=True
        bpy.context.view_layer.objects.active=obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
    PARTS[CURRENT]['objects'].append(obj)
    return obj

def box(name, p, dims, mat=2, bevel=.015, rotation=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=p)
    obj=bpy.context.object
    obj.name=name
    obj.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if rotation: obj.rotation_euler=rotation
    return finish_obj(obj,mat,bevel)

def armor(name,p,dims,mat=0,taper=.85):
    # Chamfered octagonal profile, tapered depth: not an exposed stock cube.
    dx,dy,dz=[d/2 for d in dims]
    cut=min(dy,dz)*.24
    yz=[(-dy+cut,-dz),(dy-cut,-dz),(dy,-dz+cut),(dy,dz-cut),
        (dy-cut,dz),(-dy+cut,dz),(-dy,dz-cut),(-dy,-dz+cut)]
    vertices=[(p[0]+x,p[1]+y*s,p[2]+z*s) for x,s in [(-dx,1),(dx,taper)] for y,z in yz]
    faces=[tuple(range(7,-1,-1)),tuple(range(8,16))]
    faces += [(i,(i+1)%8,(i+1)%8+8,i+8) for i in range(8)]
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces); mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    return finish_obj(obj,mat,.02)

def cylinder(name,a,b,r,mat=3,vertices=48):
    a,b=Vector(a),Vector(b)
    delta=b-a
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=r,depth=delta.length,location=(a+b)/2)
    obj=bpy.context.object; obj.name=name
    obj.rotation_euler=delta.to_track_quat('Z','Y').to_euler()
    return finish_obj(obj,mat,min(.012,r*.15),True)

def ring(name,p,r,minor=.025,mat=3,axis='Y'):
    rot={'Y':(math.pi/2,0,0),'X':(0,math.pi/2,0),'Z':(0,0,0)}[axis]
    bpy.ops.mesh.primitive_torus_add(major_segments=64,minor_segments=12,location=p,
        major_radius=r,minor_radius=minor,rotation=rot)
    obj=bpy.context.object;obj.name=name
    return finish_obj(obj,mat,0,True)

def bolt(p,axis='X',r=.026):
    d=Vector({'X':(1,0,0),'Y':(0,1,0),'Z':(0,0,1)}[axis])
    p=Vector(p)
    cylinder('Recessed fastener washer',p-d*.005,p+d*.008,r*1.4,2,24)
    cylinder('Hex fastener',p+d*.008,p+d*.027,r,3,6)

def piston(a,b,r=.055):
    a,b=Vector(a),Vector(b)
    c=a+(b-a)*.62
    cylinder('Hydraulic sleeve',a,c,r,2)
    cylinder('Polished piston rod',c,b,r*.53,3)
    for q in (a,b):
        cylinder('Actuator clevis pin',q+Vector((0,-r*1.4,0)),q+Vector((0,r*1.4,0)),r*1.2,3)

def hose(points,r=.022):
    curve=bpy.data.curves.new('Protected cable','CURVE')
    curve.dimensions='3D';curve.bevel_depth=r;curve.bevel_resolution=3
    spline=curve.splines.new('BEZIER');spline.bezier_points.add(len(points)-1)
    for bp,p in zip(spline.bezier_points,points):
        bp.co=p;bp.handle_left_type='AUTO';bp.handle_right_type='AUTO'
    obj=bpy.data.objects.new('Cable harness',curve);scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj;obj.select_set(True)
    bpy.ops.object.convert(target='MESH')
    return finish_obj(bpy.context.object,4)

def label(text,p,size=.12):
    curve=bpy.data.curves.new('Manufacturing stencil','FONT')
    curve.body=text;curve.size=size;curve.extrude=.001;curve.align_x='CENTER'
    obj=bpy.data.objects.new('Stencil '+text,curve);scene.collection.objects.link(obj)
    obj.location=p;obj.rotation_euler=(math.pi/2,0,math.pi/2)
    obj.scale.x=-1
    bpy.ops.object.select_all(action='DESELECT');obj.select_set(True)
    bpy.context.view_layer.objects.active=obj;bpy.ops.object.convert(target='MESH')
    return finish_obj(bpy.context.object,1)

def fastener_ring(p,r,count=10,axis='Y'):
    for i in range(count):
        a=i*math.tau/count
        v={'X':(0,math.cos(a)*r,math.sin(a)*r),
           'Y':(math.cos(a)*r,0,math.sin(a)*r),
           'Z':(math.cos(a)*r,math.sin(a)*r,0)}[axis]
        bolt(Vector(p)+Vector(v),axis,.018)

begin('Torso',(0,0,4.70))
armor('Tapered central pressure hull',(0,0,4.95),(1.30,2.35,1.80),2,.7)
armor('Recessed armored chest',(0.67,0,5.28),(.24,2.30,1.00),2,.89)
armor('Lower chest plastron',(.68,0,4.53),(.22,1.68,.48),1,.88)
armor('Low integrated command cowl',(.43,0,5.85),(.80,1.02,.32),1,.68)
armor('Armored panoramic sight',(.86,0,5.86),(.065,.73,.115),4,.90)
box('Recessed panoramic glass',(.90,0,5.86),(.018,.55,.055),6,.008)
for yy in [-.34,.34]: bolt((.91,yy,5.86),r=.014)
box('Dorsal central spine',(-.75,0,5.1),(.30,.48,1.76),2)
for s in [-1,1]:
    armor('White shoulder collar',(.2,s*1.23,5.45),(1.26,.45,.94),1,.8)
    chest=armor('Floating sloped breastplate',(.83,s*.63,5.30),(.25,1.08,.79),0,.75)
    chest.rotation_euler.x=s*math.radians(9)
    armor('Breastplate top bevel strip',(.99,s*.64,5.65),(.08,.89,.09),1,.8)
    armor('Lower chest stacked plate',(.91,s*.60,4.99),(.10,.75,.15),1,.8)
    for yy in [.34,.83]:
        bolt((1.01,s*yy,5.47),r=.018)
        bolt((1.01,s*yy,5.16),r=.018)
    cylinder('Shoulder bearing', (0,s*1.1,5.75),(0,s*1.76,5.75),.34,2)
    ring('Shoulder interface seal',(0,s*1.50,5.75),.29,.035,3)
    fastener_ring((0,s*1.57,5.75),.25,10,'Y')
    for x in [-.32,-.14,.04,.22]: box('Collar rib',(x,s*1.17,5.98),(.045,.30,.08),2,.008)
    armor('Angled reactor pack',(-.85,s*.76,5.12),(.55,.65,1.42),0,.84)
    for z in range(9): box('Recessed radiator fin',(-1.15,s*.76,4.59+z*.115),(.09,.49,.033),3,.007)
    cylinder('Backpack exhaust',(-.83,s*.76,5.7),(-.83,s*.76,6.02),.14,2)
    ring('Exhaust rim',(-.83,s*.76,6.02),.14,.025,3,'Z')
    for z in [4.68,5.0,5.53]: bolt((.84,s*.90,z))
    for y in [.45,.7,.95]: box('Chest cooling slot',(.84,s*y,5.20),(.02,.13,.20),4,.004)
    hose([(-.60,s*.95,4.55),(-.72,s*1.13,4.2),(-.27,s*.76,4.05)])
label('01',(.99,-.6,5.25),.13)
box('Chest center seam',(.84,0,5.22),(.025,.025,.84),2,.004)
for s in [-1,1]:
    for z in [4.4,4.53,4.66]: box('Lower torso vent',(.8,s*.43,z),(.04,.34,.025),2,.004)

for side,s in [('L',-1),('R',1)]:
    y=s*1.74
    begin('Arm_'+side,(0,y,5.75))
    cylinder('Main shoulder axle',(0,y-s*.30,5.75),(0,y+s*.32,5.75),.34,3)
    armor('Floating blue shoulder armor',(.03,y,5.90),(1.22,1.05,.80),0,.88)
    armor('Shoulder layered crown',(.08,y,6.22),(.94,.86,.12),1,.88)
    for xx in [-.31,-.15,.01,.17,.33]: box('Shoulder crown intake',(xx,y,6.292),(.055,.43,.025),2,.005)
    armor('Shoulder leading armor',(.65,y,5.98),(.14,.81,.42),1,.76)
    armor('Shoulder leading inset',(.735,y,5.98),(.025,.56,.19),2,.76)
    for yy in [-.21,.21]: bolt((.76,y+yy,5.98),r=.018)
    armor('White shoulder end cap',(.08,y+s*.51,5.89),(.91,.09,.54),1,.90)
    for xx in [-.2,.30]:
        for zz in [5.7,6.08]: bolt((xx,y+s*.57,zz),'Y')
    armor('Upper arm servo casing',(.03,y,5.17),(.67,.69,.98),2,.83)
    armor('Upper arm outer plate',(.07,y+s*.37,5.22),(.53,.13,.72),1)
    cylinder('Elbow transverse bearing',(.12,y-.42,4.72),(.12,y+.42,4.72),.24,3)
    for sy in [-1,1]:
        ring('Elbow machined ring',(.12,y+sy*.43,4.72),.2,.028,2)
        fastener_ring((.12,y+sy*.45,4.72),.17,8,'Y')
    piston((.39,y-s*.30,5.34),(.55,y-s*.30,4.75),.053)
    piston((-.32,y-s*.18,5.42),(-.24,y-s*.18,4.53),.069)
    begin('Forearm_'+side,(.12,y,4.72))
    armor('Forearm core',(.26,y,4.31),(.88,.75,.93),2,.85)
    armor('Blue forearm shell',(.48,y,4.31),(.5,.89,.85),0,.8)
    armor('Forearm white panel',(.75,y,4.32),(.09,.59,.58),1,.87)
    armor('Forearm wrist reinforcement',(.80,y,4.02),(.15,.71,.12),2,.84)
    for zz in [4.18,4.31,4.44]: box('Forearm maintenance grille',(.805,y,zz),(.025,.31,.028),2,.003)
    for sy in [-1,1]:
        armor('Side braced forearm armor',(.35,y+sy*.43,4.25),(.68,.09,.52),1,.85)
        for xx in [.12,.54]: bolt((xx,y+sy*.49,4.22),'Y',.018)
    for yy in [-.22,.22]:
        for zz in [4.12,4.53]: bolt((.81,y+yy,zz))
    hose([(-.18,y+s*.30,5.24),(-.37,y+s*.40,4.91),(-.25,y+s*.34,4.4)])
    for z in range(5): box('Arm inset heat fin',(-.23,y,4.03+z*.12),(.09,.48,.035),3,.004)
    if side=='R':
        armor('Ranged weapon breech',(.84,y,4.21),(.95,.64,.62),0,.92)
        for x in [.87,1.12,1.40]:
            cylinder('Barrel reinforcement',(x,y,4.21),(x+.12,y,4.21),.27,2)
            fastener_ring((x+.13,y,4.21),.225,8,'X')
        cylinder('Weapon barrel',(1.03,y,4.21),(2.02,y,4.21),.15,3)
        for angle in range(0,360,60):
            a=math.radians(angle)
            dy,dz=math.sin(a)*.205,math.cos(a)*.205
            cylinder('Barrel longitudinal cooling rail',(1.0,y+dy,4.21+dz),(1.72,y+dy,4.21+dz),.034,2,16)
        cylinder('Muzzle dark bore',(2.0,y,4.21),(2.035,y,4.21),.126,4)
        ring('Machined muzzle',(2.04,y,4.21),.15,.026,3,'X')
        fastener_ring((2.045,y,4.21),.18,8,'X')
        for a in range(0,360,45):
            aa=math.radians(a)
            cylinder('Recessed muzzle vent',(1.81,y+math.cos(aa)*.18,4.21+math.sin(aa)*.18),
                     (1.97,y+math.cos(aa)*.18,4.21+math.sin(aa)*.18),.023,2,12)
        box('Weapon sight',(1.17,y,4.58),(.52,.12,.11),2)
        label('R-01',(.82,y,4.49),.085)
    else:
        armor('Wrist tool coupling',(.26,y,3.78),(.64,.64,.35),3)
        box('Blade guard',(.30,y,3.58),(.95,.28,.15),2)
        # A tapered machined blade with a true faceted cutting edge.
        vertices=[(.18,y-.09,3.58),(.44,y-.09,3.58),(.44,y+.09,3.58),(.18,y+.09,3.58),
                  (.27,y-.035,2.18),(.41,y,2.00),(.27,y+.035,2.18)]
        mesh=bpy.data.meshes.new('Tool blade')
        mesh.from_pydata(vertices,[],[(0,1,2,3),(0,4,5,1),(1,5,6,2),(2,6,4,3),(3,4,0),(4,6,5)])
        obj=bpy.data.objects.new('Detachable blade',mesh);scene.collection.objects.link(obj)
        finish_obj(obj,3,.006)

begin('Pelvis',(0,0,3.35))
cylinder('Waist turntable',(0,0,3.45),(0,0,4.06),.65,2)
for z in [3.5,3.68,3.85,4.02]: ring('Waist bearing lip',(0,0,z),.65,.035,3,'Z')
armor('Pelvic structural yoke',(0,0,3.31),(1.14,1.98,.76),2,.86)
armor('Forward pelvis armor',(.62,0,3.31),(.23,1.20,.63),1,.85)
for s in [-1,1]:
    armor('Hip skirt',(.17,s*.9,3.35),(.93,.30,.73),0)
    cylinder('Hip ball bearing',(0,s*.42,3.22),(0,s*.84,3.22),.32,3)
    bolt((.76,s*.37,3.32))

for side,s in [('L',-1),('R',1)]:
    y=s*.69
    begin('Thigh_'+side,(0,y,3.22))
    armor('Thigh structural beam',(.02,y,2.61),(.69,.64,1.18),2,.85)
    armor('Thigh frontal armor',(.39,y,2.66),(.28,.87,.98),1,.80)
    armor('Thigh raised center plate',(.56,y,2.70),(.13,.54,.59),0,.78)
    for zz in [2.50,2.63,2.76]: box('Thigh service recess',(.64,y,zz),(.028,.27,.024),2,.003)
    armor('Thigh outer blue panel',(.05,y+s*.40,2.68),(.66,.18,1.0),0,.82)
    piston((-.35,y-.18,3.12),(-.36,y-.18,2.07),.072)
    piston((-.35,y+.18,3.12),(-.36,y+.18,2.07),.072)
    for zz in [2.3,2.88]:
        for yy in [-.25,.25]: bolt((.56,y+yy,zz))
    hose([(-.42,y+s*.26,2.92),(-.50,y+s*.37,2.5),(-.31,y+s*.35,2.02)])
    begin('Shin_'+side,(.10,y,1.85))
    cylinder('Knee axle',(.10,y-.44,1.85),(.10,y+.44,1.85),.27,3)
    for sy in [-1,1]:
        ring('Knee bearing flange',(.1,y+sy*.45,1.85),.24,.033,2)
        fastener_ring((.1,y+sy*.47,1.85),.20,10,'Y')
    armor('Raised knee armor',(.44,y,1.91),(.26,.86,.51),0)
    armor('Lower leg structural casting',(-.03,y,1.14),(.72,.70,1.34),2,.85)
    armor('Blue tapered shin armor',(.37,y,1.18),(.41,.89,1.20),0,.72)
    armor('White shin face',(.60,y,1.27),(.09,.58,.77),1,.81)
    for sy in [-1,1]:
        armor('Layered shin side protection',(.10,y+sy*.43,1.14),(.63,.13,.90),1,.85)
        for zz in [.83,1.43]: bolt((.1,y+sy*.51,zz),'Y',.023)
    for z in range(5): box('Shin radiator slot',(.65,y,1.03+z*.115),(.025,.35,.026),2,.004)
    piston((-.36,y+s*.36,1.64),(-.29,y+s*.36,.49),.065)
    for zz in [.83,1.64]:
        for yy in [-.32,.32]: bolt((.59,y+yy,zz))
    begin('Foot_'+side,(.06,y,.42))
    cylinder('Ankle axle',(.06,y-.36,.42),(.06,y+.36,.42),.2,3)
    armor('Wide articulated foot',(.30,y,.24),(1.49,.99,.40),2,.95)
    armor('White toe cap',(.88,y,.29),(.44,.97,.29),1,.9)
    for yy in [-.27,0,.27]: box('Toe articulated section',(.85,y+yy,.465),(.53,.19,.065),0,.012)
    box('Traction sole',(.29,y,.065),(1.57,1.04,.12),4,.025)
    for xx in [-.32,-.10,.12,.34,.56,.78]: box('Sole side traction lug',(xx,y+s*.52,.08),(.09,.06,.09),2,.008)
    for yy in [-.32,.32]: bolt((1.105,y+yy,.26))

# New environment geometry, independent of source-game terrain data.
begin('Terrain',(0,0,0))
n_grid=100
vertices=[]
for ix in range(n_grid+1):
    for iy in range(n_grid+1):
        x=(ix/n_grid-.5)*140;y=(iy/n_grid-.5)*140
        edge=max(abs(x),abs(y))
        amplitude=min(1,max(0,(edge-10.7)/8))
        h=-.30+amplitude*(.18*math.sin(x*.74)+.12*math.sin(y*.53+x*.27)+.09*math.sin(x*1.8-y*.7))
        vertices.append((x,y,h))
faces=[]
for ix in range(n_grid):
    for iy in range(n_grid):
        a=ix*(n_grid+1)+iy
        faces.append((a,a+n_grid+1,a+n_grid+2,a+1))
mesh=bpy.data.meshes.new('Rocky earth surface');mesh.from_pydata(vertices,[],faces);mesh.update()
obj=bpy.data.objects.new('Terrain',mesh);scene.collection.objects.link(obj)
finish_obj(obj,2,smooth=True)
begin('Rock',(0,0,0))
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3,radius=1.0)
rock=bpy.context.object;rock.name='Weathered stone'
for v in rock.data.vertices:
    v.co*=.86+.13*math.sin(v.co.x*12+v.co.z*8)+.09*math.cos(v.co.y*11)
    v.co.z*=.65
finish_obj(rock,2,.015,smooth=True)

# Save editable source objects before joining export meshes; re-running is deterministic.
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Art'/'Source'/'PipelineMech.blend'))
manifest={'schema_version':1,'units':'centimetres','author':'New project-authored geometry',
          'reference_status':'Original-inspired pipeline sample; visual identity UNVERIFIED; artistic approval PENDING',
          'parts':[],'environment':[]}
for name,part in PARTS.items():
    bpy.ops.object.select_all(action='DESELECT')
    for obj in part['objects']: obj.select_set(True)
    bpy.context.view_layer.objects.active=part['objects'][0]
    bpy.ops.object.join()
    obj=bpy.context.object;obj.name=name
    pivot=Vector(part['pivot'])
    scene.cursor.location=pivot
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    obj.location=Vector((0,0,0))
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.015)
    bpy.ops.object.mode_set(mode='OBJECT')
    expected_bounds = [[round(min(v[i] for v in obj.bound_box)*100,4) for i in range(3)],
                       [round(max(v[i] for v in obj.bound_box)*100,4) for i in range(3)]]
    # Measured fresh legacy FBX import with this export basis maps X->Y, Y->X.
    # Swap author axes before export so the imported geometry matches pivots.
    # This is checked numerically for every imported mesh in build_scene.py.
    obj.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))))
    import bmesh
    bm=bmesh.new();bm.from_mesh(obj.data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(obj.data);bm.free()
    obj.data.update()
    bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,
        object_types={'MESH'},global_scale=1.0,apply_unit_scale=False,
        axis_forward='X',axis_up='Z',bake_space_transform=True,
        use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,
        use_triangles=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
    triangles=sum(len(p.vertices)-2 for p in obj.data.polygons)
    target=manifest['environment'] if name in {'Terrain','Rock'} else manifest['parts']
    target.append({'name':name,'pivot_cm':[round(v*100,4) for v in pivot],
        'expected_bounds_cm':expected_bounds,'vertices':len(obj.data.vertices),
        'triangles':triangles,'materials':[m.name for m in obj.data.materials]})

# Deterministic project-authored microfinish map, no downloaded texture content.
import numpy as np
rng=np.random.default_rng(813)
n=1024
grain=rng.random((n,n),dtype=np.float32)
grain=.40+.15*grain+.025*np.sin(np.arange(n,dtype=np.float32)[:,None]*1.1)
rgba=np.ones((n,n,4),dtype=np.float32)
rgba[:,:,:3]=grain[:,:,None]
img=bpy.data.images.new('Microfinish',width=n,height=n,alpha=False)
img.colorspace_settings.name='Non-Color'
img.pixels.foreach_set(rgba.ravel())
img.filepath_raw=str(OUT/'Microfinish.png');img.file_format='PNG';img.save()
dx,dy=np.gradient(grain)
norm=np.stack((-dx*.45,-dy*.45,np.ones_like(grain)),axis=-1)
norm/=np.linalg.norm(norm,axis=-1,keepdims=True)
rgba[:,:,:3]=norm*.5+.5
img=bpy.data.images.new('MicroNormal',width=n,height=n,alpha=False)
img.colorspace_settings.name='Non-Color'
img.pixels.foreach_set(rgba.ravel())
img.filepath_raw=str(OUT/'MicroNormal.png');img.file_format='PNG';img.save()
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print('PF_ART_RESULT '+json.dumps({'parts':len(manifest['parts']),
      'triangles':sum(p['triangles'] for p in manifest['parts']), 'output':str(OUT)}))
