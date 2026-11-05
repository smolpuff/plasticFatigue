"""New sculpted modular models from the director's four supplied design sheets.
No surfaces from either rejected generator are reused. Units are metres, X forward.
Editable shells, inset fields, mechanisms, hands and reverse-side armor are modeled.
"""
import bpy,bmesh,math,json,hashlib,array,sys
from pathlib import Path
from mathutils import Vector,Matrix
R=Path(__file__).resolve().parents[2]
PI=math.pi
ALL=[]
OLD_PATH=R/'Art/Generated/DirectorCombots/manifest.json'
OLD_MANIFEST=json.loads(OLD_PATH.read_text()) if OLD_PATH.exists() else {'variants':[]}
OLD={(v['name'],p['name']):p for v in OLD_MANIFEST['variants'] for p in v['parts']}
ONLY=sys.argv[sys.argv.index('--faction')+1].split(',') if '--faction' in sys.argv else None
for STYLE,NAME in [(1,'RimTech'),(2,'MilAgro'),(3,'Neuropa')]:
 if ONLY and NAME not in ONLY:
  ALL.append(next(v for v in OLD_MANIFEST['variants'] if v['name']==NAME));continue
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
 for m in list(bpy.data.materials):bpy.data.materials.remove(m)
 S=bpy.context.scene;S.unit_settings.system='METRIC';S.unit_settings.scale_length=1
 KNEE={1:2.55,2:2.45,3:2.30}[STYLE]
 PIV={'Torso':(0,0,4.70),'Arm_L':(0,-1.40,5.70),'Arm_R':(0,1.40,5.70),'Forearm_L':(.02,-1.40,4.77),'Forearm_R':(.02,1.40,4.77),'Pelvis':(0,0,3.73),'Thigh_L':(0,-.64,3.60),'Thigh_R':(0,.64,3.60),'Shin_L':(.05,-.64,KNEE),'Shin_R':(.05,.64,KNEE),'Foot_L':(.13,-.64,.50),'Foot_R':(.13,.64,.50)}
 PARTS={n:[] for n in PIV};part='Torso';mats=[];ARM_ANATOMY={}
 COLORS=[(.10,.19,.29,1),(.62,.67,.68,1),(.055,.069,.074,1),(.30,.34,.36,1),(.015,.022,.024,1),(.52,.37,.13,1),(.05,.30,.26,1)]
 if STYLE==2:COLORS[0]=(.40,.025,.012,1);COLORS[1]=(.39,.36,.29,1)
 elif STYLE==3:COLORS[0]=(.24,.105,.22,1);COLORS[1]=(.18,.25,.12,1)
 for n,c in zip(['Paint_Blue','Paint_White','Gunmetal','Steel','Rubber','Warning','Optics'],COLORS):
  m=bpy.data.materials.new(n);m.diffuse_color=c;m.use_nodes=True;b=m.node_tree.nodes.get('Principled BSDF');b.inputs['Base Color'].default_value=c;b.inputs['Metallic'].default_value=.08 if STYLE==3 and n.startswith('Paint') else .42 if n.startswith('Paint') else .86 if n in ['Gunmetal','Steel'] else .05;b.inputs['Roughness'].default_value=.42;mats.append(m)
 for n,c in [('Shield',(.24,.06,.65,1)),('Bone',(.59,.56,.40,1))]:
  m=bpy.data.materials.new(n);m.diffuse_color=c;m.use_nodes=True;bsdf=m.node_tree.nodes.get('Principled BSDF');bsdf.inputs['Base Color'].default_value=c;bsdf.inputs['Roughness'].default_value=.40
  if n=='Shield':
   bsdf.inputs['Alpha'].default_value=.12
   if bsdf.inputs.get('Emission Color'):bsdf.inputs['Emission Color'].default_value=(.24,.03,.65,1);bsdf.inputs['Emission Strength'].default_value=1.2
  mats.append(m)
 def finish(o,mat=0,bevel=0,smooth=True):
  o.data.materials.append(mats[mat]);o['AssemblyPart']=part
  if bevel:
   b=o.modifiers.new('Machined edge radius','BEVEL');b.width=bevel;b.segments=3;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=b.name)
  for f in o.data.polygons:f.use_smooth=smooth
  PARTS[part].append(o);return o
 def mesh(n,v,f,mat=0,bevel=0,smooth=True):
  d=bpy.data.meshes.new(n);d.from_pydata(v,[],f);d.update();o=bpy.data.objects.new(n,d);S.collection.objects.link(o);return finish(o,mat,bevel,smooth)
 def ell(n,p,r,mat=2):
  bpy.ops.mesh.primitive_uv_sphere_add(segments=48,ring_count=28,location=p);o=bpy.context.object;o.name=n;o.scale=r;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);return finish(o,mat)
 def cyl(n,a,b,r,mat=2,sides=48):
  a,b=Vector(a),Vector(b);v=b-a;bpy.ops.mesh.primitive_cylinder_add(vertices=sides,radius=r,depth=v.length,location=(a+b)/2);o=bpy.context.object;o.name=n;o.rotation_euler=v.to_track_quat('Z','Y').to_euler();return finish(o,mat,.008)
 def ring(n,p,r,t=.018,mat=3,axis='Y'):
  bpy.ops.mesh.primitive_torus_add(major_segments=64,minor_segments=12,major_radius=r,minor_radius=t,location=p,rotation={'X':(0,PI/2,0),'Y':(PI/2,0,0),'Z':(0,0,0)}[axis]);o=bpy.context.object;o.name=n;return finish(o,mat)
 def curve(n,points,r=.018,mat=2):
  d=bpy.data.curves.new(n,'CURVE');d.dimensions='3D';d.resolution_u=8;d.bevel_depth=r;d.bevel_resolution=3
  spl=d.splines.new('BEZIER');spl.bezier_points.add(len(points)-1)
  for p,co in zip(spl.bezier_points,points):p.co=co;p.handle_left_type=p.handle_right_type='AUTO'
  o=bpy.data.objects.new(n,d);S.collection.objects.link(o);bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o;bpy.ops.object.convert(target='MESH');return finish(bpy.context.object,mat)
 def outline_spline(points,steps=6):
  pts=[Vector(p) for p in points];out=[]
  for i,b in enumerate(pts):
   a,c,d=pts[(i-1)%len(pts)],pts[(i+1)%len(pts)],pts[(i+2)%len(pts)]
   for j in range(steps):
    t=j/steps;curved=.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t)
    out.append((b+(c-b)*t).lerp(curved,.7 if STYLE==3 else .35))
  return out
 def shell(n,outline,x,crown=.10,mat=0,trim=None):
  # Real closed curved armor shell with rolled boundary and recessed rim.
  # Outline is in Y/Z, optionally X/Y/Z for shaped breast/cheek transitions.
  points=[(x,*q) if len(q)==2 else q for q in outline];edge=outline_spline(points);N=len(edge);C=sum(edge,Vector())/N
  rings=[0,.20,.40,.60,.76,.88,.94,.975,1.];v=[]
  for r in rings:
   for p in edge:
    q=C+(p-C)*r
    shape=max(0,1-r*r)**.55 if STYLE==3 or (STYLE==1 and 'shoulder' in n.lower()) else (.10*(1-r*r)+.90*math.sin(min(1,(1-r)/.12)*PI/2))
    q.x+=crown*shape;v.append(tuple(q))
  f=[]
  for j in range(len(rings)-1):
   for k in range(N):f.append((j*N+k,j*N+(k+1)%N,(j+1)*N+(k+1)%N,(j+1)*N+k))
  back=len(v)
  for p in edge:v.append(tuple(p-Vector((.065,0,0))))
  for k in range(N):f.append(((len(rings)-1)*N+k,(len(rings)-1)*N+(k+1)%N,back+(k+1)%N,back+k))
  f.append(tuple(range(back,back+N)));o=mesh(n,v,f,mat)
  if trim is not None:curve(n+' fitted perimeter', [tuple(p+Vector((.008,0,0))) for p in edge[::3]]+[tuple(edge[0]+Vector((.008,0,0)))],.006,trim)
  # Engraved armor seams follow the actual crowned surface, not floating decals.
  # Different manufacturing language: machined channels vs layered chitin striae.
  detailed=any(k in n.lower() for k in ['cuirass','breast plate','shoulder cap','shoulder armor','shin greave','forearm gauntlet','rear scapular','rear chitin','wraparound thigh','rear calf'])
  if detailed:
   def on_surface(p,r):
    q=C+(p-C)*r
    h=max(0,1-r*r)**.55 if STYLE==3 or (STYLE==1 and 'shoulder' in n.lower()) else (.10*(1-r*r)+.90*math.sin(min(1,(1-r)/.12)*PI/2))
    q.x+=crown*h+.003;return tuple(q)
   if STYLE!=3:
    seam=[on_surface(p,.89) for p in edge[::2]];curve(n+' engraved gasket channel',seam+[seam[0]],.004,4)
    # Quarter-turn captive mounting screws with recessed dark seats.
    for k in [int(N*.12),int(N*.37),int(N*.62),int(N*.87)]:
     p=Vector(on_surface(edge[k],.80));cyl(n+' countersunk mounting well',p-Vector((.006,0,0)),p+Vector((.002,0,0)),.024,4,24);fastener(p+Vector((.003,0,0)),r=.013)
   else:
    for k in range(3):
     start=int(N*(.15+k*.25));pts=[]
     for j in range(9):pts.append(on_surface(edge[(start+j*2)%N],.81-j*.013))
     curve(n+' fine growth lamination',pts,.0035,2)
  return o
 def rear_shell(*args,**kwargs):
  start=len(PARTS[part]);shell(*args,**kwargs)
  T=Matrix.Rotation(PI,4,'Z')
  for o in PARTS[part][start:]:o.matrix_world=T@o.matrix_world
 def lateral_shell(n,outline,y,sg,crown=.10,mat=0):
  start=len(PARTS[part]);shell(n,[(-sg*x,z) for x,z in outline],sg*y,crown,mat,2)
  T=Matrix.Rotation(sg*PI/2,4,'Z')
  for o in PARTS[part][start:]:o.matrix_world=T@o.matrix_world
 def loft(n,rings,mat=0,power=.75,sides=64):
  source=rings;rings=[]
  for j in range(len(source)-1):
   a,b,c,d=source[max(0,j-1)],source[j],source[j+1],source[min(len(source)-1,j+2)]
   for step in range(4):
    t=step/4;row=[b[0]+(c[0]-b[0])*t]
    for k in range(1,5):row.append(.5*(2*b[k]+(-a[k]+c[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+(-a[k]+3*b[k]-3*c[k]+d[k])*t*t*t))
    row[3]=max(.001,row[3]);row[4]=max(.001,row[4]);rings.append(row)
  rings.append(source[-1])
  v=[]
  for z,x,y,rx,ry in rings:
   for i in range(sides):
    a=math.tau*i/sides;c,s=math.cos(a),math.sin(a);v.append((x+rx*math.copysign(abs(c)**power,c),y+ry*math.copysign(abs(s)**power,s),z))
  f=[tuple(range(sides-1,-1,-1)),tuple((len(rings)-1)*sides+i for i in range(sides))]
  for j in range(len(rings)-1):
   for i in range(sides):f.append((j*sides+i,j*sides+(i+1)%sides,(j+1)*sides+(i+1)%sides,(j+1)*sides+i))
  return mesh(n,v,f,mat)
 def fastener(p,axis='X',r=.018):
  d=Vector({'X':(1,0,0),'Y':(0,1,0),'Z':(0,0,1)}[axis]);p=Vector(p);cyl('Recessed hexagonal service fastener',p-d*.009,p+d*.012,r,3,6)
  if axis=='X':curve('Fastener tool socket',[tuple(p+d*.013+Vector((0,-r*.40,0))),tuple(p+d*.013+Vector((0,r*.40,0)))],r*.10,4)
 def bearing(p,r=.20):
  x,y,z=p;half=r*.50;cyl('Articulation bearing body',(x,y-half,z),(x,y+half,z),r,1 if STYLE==3 else 2)
  for sign in [-1,1]:
   ring('Bearing lip',(x,y+sign*(half+.01),z),r*.90,min(.016,r*.10),8 if STYLE==3 else 3)
   cyl('Bearing recessed center',(x,y+sign*(half+.015),z),(x,y+sign*(half+.027),z),r*.65,1 if STYLE==3 else 4)
   for j in range(8):
    a=j*math.tau/8;fastener((x+math.sin(a)*r*.8,y+sign*(half+.03),z+math.cos(a)*r*.8),'Y',min(.012,r*.06))
 def vent(n,x,y,z,w,h,count=8,organic=False):
  shell(n+' inset shadow',[(y-w/2,z-h/2),(y+w/2,z-h/2),(y+w/2,z+h/2),(y-w/2,z+h/2)],x,.015,4)
  for j in range(count):
   zz=z-h*.40+j*h*.8/max(1,count-1)
   curve(n+' recessed rib',[(x+.025,y-w*.40,zz),(x+.045,y,zz+.008),(x+.025,y+w*.40,zz)],.015,1 if organic else 2)
 def hydraulic(a,b):
  a,b=Vector(a),Vector(b);c=a+(b-a)*.54;cyl('Hydraulic outer casing',a,c,.065,2);cyl('Polished ram shaft',c,b,.035,3)
  for p in [a,c,b]:ell('Ram spherical attachment',p,(.075,.075,.075),2)
 def horn(n,points,r=.08,mat=0,sharp=False,flat=1.):
  pts=[Vector(p) for p in points];v=[];N=4 if sharp else 12;count=(len(pts)-1)*6+1
  for j in range(count):
   t=j/(count-1);q=t*(len(pts)-1);k=min(len(pts)-2,int(q));p=pts[k].lerp(pts[k+1],q-k);direction=(pts[k+1]-pts[k]).normalized();axis=direction.cross(Vector((0,1,0))).normalized();other=direction.cross(axis).normalized();radius=max(.001,r*(1-t)**.75)
   for a in range(N):v.append(tuple(p+(axis*math.cos(a*math.tau/N)+other*math.sin(a*math.tau/N)*flat)*radius))
  fs=[]
  for j in range(count-1):
   for a in range(N):fs.append((j*N+a,j*N+(a+1)%N,(j+1)*N+(a+1)%N,(j+1)*N+a))
  mesh(n,v,fs,mat,smooth=not sharp)
 def perforated_sleeve(y):
  v=[];f=[];rows=4;cols=8;step=(6.32-5.55)/rows
  for row in range(rows):
   for col in range(cols):
    start=len(v);phi=(col+.5)*math.tau/cols;zz=5.55+(row+.5)*step
    for radius in [.16,.148]:
     for inner in [False,True]:
      for j in range(8):
       a=j*math.tau/8;c,s=math.cos(a),math.sin(a)
       if inner:u=c*.15;z=zz+s*.042
       else:q=max(abs(c),abs(s));u=c/q*math.pi/cols;z=zz+s/q*step*.5
       angle=phi+u;x=-.64-(z-5.55)*.14/.77
       v.append((x+radius*math.cos(angle),y+radius*math.sin(angle),z))
    for j in range(8):
     k=(j+1)%8
     f.extend([(start+j,start+k,start+8+k,start+8+j),(start+16+j,start+24+j,start+24+k,start+16+k),(start+8+j,start+8+k,start+24+k,start+24+j)])
  mesh('Through-perforated double-wall exhaust heat shield',v,f,1)
 def muscle(n,x,y,z,w,h):
  boundary=[(y+w*.50*math.sin(j*math.tau/24),z+h*.50*math.cos(j*math.tau/24)) for j in range(24)]
  shell(n+' green muscle body',boundary,x,.075,1)
  for j in range(15):
   t=(j+.5)/15;zz=z+h*(t-.5);half=w*.48*math.sqrt(max(0,1-(2*t-1)**2))
   curve(n+' deep curved muscular rib',[(x+.025,y-half,zz),(x+.091,y,zz+.008),(x+.025,y+half,zz)],.014,1)
 def tissue(n,a,b,width=.20,count=12):
  a,b=Vector(a),Vector(b);direction=(b-a).normalized();axis=direction.cross(Vector((0,1,0)))
  if axis.length<.01:axis=direction.cross(Vector((1,0,0)))
  axis.normalize();other=direction.cross(axis).normalized();v=[];sections=count*6;N=40
  for j in range(sections+1):
   t=j/sections;q=a+(b-a)*t;radius=width*(.89+.11*math.cos(t*count*math.tau))*(.88+.12*math.sin(t*PI))
   for k in range(N):
    angle=k*math.tau/N;v.append(tuple(q+axis*radius*math.cos(angle)+other*radius*.78*math.sin(angle)))
  f=[]
  for j in range(sections):
   for k in range(N):f.append((j*N+k,j*N+(k+1)%N,(j+1)*N+(k+1)%N,(j+1)*N+k))
  f.extend([tuple(range(N-1,-1,-1)),tuple(sections*N+k for k in range(N))]);mesh(n+' continuous corrugated tissue',v,f,1)
 def hand(y,z=3.77,claw=False):
  # Palm, four two-joint fingers and opposed thumb are actual geometry.
  if claw:
   shell('Chitin dorsal metacarpal',[(y-.26,z+.10),(y+.26,z+.10),(y+.20,z-.29),(y-.20,z-.29)],.26,.12,0)
   for j in [-1,0,1]:
    yy=y+j*.19
    bearing((.26,yy,z-.24),.065)
    curve('Segmented proximal claw tendon',[(.25,yy,z-.20),(.44,yy,z-.39),(.52,yy,z-.56)],.063,1)
    horn('Armored proximal claw segment',[(.24,yy,z-.21),(.43,yy,z-.39),(.52,yy,z-.55)],.105,0)
    ell('Armored claw interphalangeal knuckle',(.51,yy,z-.53),(.095,.085,.10),0)
    horn('Hooked pointed talon',[(.51,yy,z-.53),(.70,yy,z-.72),(.65,yy,z-.91),(.30,yy,z-.98)],.11,8,False,.72)
   return
  loft('Mechanical palm',[(z-.28,.21,y,.12,.23),(z-.05,.20,y,.16,.26),(z+.12,.16,y,.13,.22)],2,power=.45)
  shell('Dorsal gauntlet knuckle armor',[(y-.23,z+.03),(y+.23,z+.03),(y+.20,z-.22),(y-.20,z-.22)],.35,.045,0)
  for j in range(4):
   yy=y-.18+j*.12
   cyl('Finger proximal segment',(.22,yy,z-.22),(.32,yy,z-.39),.047,2,20)
   cyl('Finger intermediate segment',(.32,yy,z-.39),(.44,yy,z-.41),.043,2,20)
   cyl('Finger curled distal segment',(.44,yy,z-.41),(.47,yy,z-.31),.036,3,20)
   for xx,zz in [(.32,z-.39),(.44,z-.41)]:ring('Finger knuckle bearing',(xx,yy,zz),.041,.009,3)
  curve('Opposed segmented thumb',[(.12,y-.27,z-.02),(.32,y-.34,z-.15),(.47,y-.24,z-.24)],.067,2)
 def blade(y,axe=False):
  cyl('Grip held inside fingers',(.35,y,3.79),(.35,y,3.04 if axe else 3.21),.065,4,32)
  for j in range(9):ring('Grip binding',(.35,y,3.25+j*.055),.069,.007,2,'Z')
  if axe:
   cyl('Axe haft',(.35,y,3.15),(.35,y,1.95),.071,2)
   # Two sweeping sharpened cutting lobes, concave neck, raised forged ridge.
   for sg in [-1,1]:
    shape=[(.36,y+sg*.06,2.77),(.36,y+sg*.43,2.94),(.36,y+sg*.85,3.30),(.36,y+sg*.91,2.85),(.36,y+sg*.76,2.36),(.36,y+sg*.27,2.23),(.36,y+sg*.44,2.58)]
    shell('Forged swept axe cutting sweep',shape,.36,.065,3)
    curve('Raised axe forging spine',[(.44,y+sg*.08,2.70),(.45,y+sg*.43,2.76),(.44,y+sg*.79,3.13)],.025,2)
    curve('Sharpened sweeping axe bevel',[(.40,y+sg*.85,3.30),(.43,y+sg*.91,2.85),(.43,y+sg*.76,2.36),(.40,y+sg*.27,2.23)],.014,1)
   cyl('Reinforced axe head socket',(.35,y,2.43),(.35,y,2.88),.13,2)
   for zz in [2.48,2.80]:ring('Axe socket machined collar',(.35,y,zz),.14,.018,3,'Z')
   for yy in [-.22,.22]:fastener((.45,y+yy,2.73),r=.025)
  else:
   curve('Sword shaped cross guard',[(.14,y-.23,3.20),(.29,y,3.17),(.54,y+.23,3.20)],.035,3)
   v=[];rings=[(3.16,.36,.15),(2.96,.38,.15),(2.0,.43,.13),(1.06,.54,.08),(.90,.57,.001)]
   for zz,xx,w in rings:v.extend([(xx-.025,y,zz),(xx,y-w,zz),(xx+.025,y,zz),(xx,y+w,zz)])
   f=[]
   for i in range(len(rings)-1):
    for k in range(4):f.append((i*4+k,i*4+(k+1)%4,(i+1)*4+(k+1)%4,(i+1)*4+k))
   mesh('Long tapered diamond-section sword blade',v,f,3,0,False)
   curve('Inset longitudinal sword fuller',[(.392,y,3.0),(.445,y,2.2),(.50,y,1.4)],.008,2)

 # TORSO: new anatomy, explicit separate head, collar, front and rear armor.
 part='Torso'
 loft('Internal load-bearing torso',[(4.20,-.09,0,.30,.50),(4.55,-.09,0,.43,.68),(5.10,-.12,0,.49,.85),(5.63,-.18,0,.40,.82)],1 if STYLE==3 else 2)
 for sg in [-1,1]:
  lateral_shell('Wrapped thoracic side armor' if STYLE!=3 else 'Overlapping lateral chitin',[(.37,4.68),(-.20,4.43),(-.58,4.69),(-.66,5.20),(-.40,5.57),(.25,5.46)],sg*.63,sg,.15,0)
  if STYLE!=3:
   for j in range(5):curve('Rib housing recessed lateral louver',[(-.40,sg*.81,4.76+j*.09),(-.08,sg*.84,4.80+j*.09),(.20,sg*.80,4.88+j*.09)],.016,2)
   hydraulic((-.45,sg*.61,4.43),(-.43,sg*.84,5.18))
 if STYLE in [1,2]:
  if STYLE==1:
   outline=[(-.98,5.55),(-.64,5.73),(-.40,5.67),(-.23,5.39),(.23,5.39),(.40,5.67),(.64,5.73),(.98,5.55),(.89,5.04),(.66,4.80),(0,4.86),(-.66,4.80),(-.89,5.04)]
   shell('Integrated pale edged RimTech cuirass',outline,.44,.11,1)
   cy=sum(q[0] for q in outline)/len(outline);cz=sum(q[1] for q in outline)/len(outline)
   shell('RimTech fitted blue breast plate',[(cy+(y-cy)*.93,cz+(z-cz)*.93) for y,z in outline],.465,.115,0)
   for sg in [-1,1]:shell('RimTech angular lower breast insert',[(sg*.07,4.47),(sg*.54,4.50),(sg*.64,4.77),(sg*.09,4.82)],.46,.035,0,3)
   shell('Raised RimTech sternum keel',[(-.13,4.87),(.13,4.87),(.18,5.13),(.29,5.39),(-.29,5.39),(-.18,5.13)],.58,.035,0,2)
   for sg in [-1,1]:
    curve('RimTech collar to sternum armored ridge',[(.56,sg*.67,5.63),(.62,sg*.47,5.46),(.61,sg*.29,5.16)],.022,1)
    vent('RimTech small upper chest intake',.59,sg*.55,5.51,.12,.12,3)
  else:
   shell('MilAgro one-piece industrial cuirass',[(-.99,5.52),(-.56,5.75),(-.30,5.55),(.30,5.55),(.56,5.75),(.99,5.52),(.90,5.00),(.52,4.73),(-.52,4.73),(-.90,5.00)],.44,.12,0,2)
   shell('MilAgro central bolted breast reinforcement',[(-.35,5.14),(.35,5.14),(.39,5.42),(-.39,5.42)],.565,.035,0,3)
   shell('MilAgro lower sternum armor',[(-.35,4.72),(.35,4.72),(.46,4.96),(-.46,4.96)],.47,.075,0,2)
  for sg in [-1,1]:
   bearing((0,sg*1.12,5.70),.27)
   # Smooth crowned trapezoid halves with fitted pale edge, rather than boxes.
   if STYLE==2:vent('Chest recessed side louver',.61,sg*.67,5.28,.24,.34,7)
   else:curve('Chest inset split seam',[(.60,sg*.30,5.50),(.64,sg*.24,5.22),(.56,sg*.10,5.02)],.012,4)
   for yy,zz in [(sg*.78,5.57),(sg*.73,4.98),(sg*.38,4.59)]:fastener((.59,yy,zz))
  # Armored collar and separate helmet, cheeks and jaw/grille.
  loft('Recessed neck flexure',[(5.61,-.10,0,.23,.25),(5.98,-.10,0,.24,.25)],2)
  shell('Close-fitting armored collar',[(-.32,5.57),(.32,5.57),(.37,5.76),(.23,5.91),(-.23,5.91),(-.37,5.76)],.15,.025,1 if STYLE==1 else 0,2)
  if STYLE==1:
   for sg in [-1,1]:curve('Inset collar flanking joint',[(.21,sg*.27,5.61),(.23,sg*.25,5.73),(.20,sg*.19,5.83)],.008,2)
  for zz in [5.69,5.76,5.83]:ring('Neck articulation',( -.10,0,zz),.25,.013,3,'Z')
  loft('Helmet compound crown',[(5.86,.01,0,.25,.29),(6.04,-.03,0,.34,.34),(6.35,-.10,0,.33,.35),(6.52,-.14,0,.23,.25),(6.57,-.14,0,.10,.12)],0,power=.67)
  shell('Pale articulated jaw', [(-.20,5.91),(.20,5.91),(.23,6.13),(.18,6.20),(-.18,6.20),(-.23,6.13)],.335,.025,1,2)
  shell('Recessed horizontal visor',[(-.27,6.17),(.27,6.17),(.28,6.29),(-.28,6.29)],.32,.025,4)
  curve('Thin illuminated visor',[(.36,-.24,6.23),(.38,0,6.24),(.36,.24,6.23)],.017,6)
  for j in range(4):curve('Jaw recessed horizontal mouth slot',[(.365,-.10,5.97+j*.035),(.365,.10,5.97+j*.035)],.006,4)
  if STYLE==2:
   curve('Raised central red helmet ridge',[(-.34,0,6.29),(-.28,0,6.51),(-.07,0,6.59),(.18,0,6.46)],.052,0)
   shell('MilAgro jaw center plate',[(-.055,5.92),(.055,5.92),(.065,6.14),(-.065,6.14)],.36,.025,1,2)
  else:
   shell('RimTech forehead access insert',[(-.12,6.37),(.12,6.37),(.10,6.51),(-.10,6.51)],.23,.035,0,3)
  for sg in [-1,1]:
   ring('Helmet lateral sensor',(-.11,sg*.35,6.22),.12,.02,2)
   shell('Armored temple',[(sg*.22,6.00),(sg*.37,6.09),(sg*.36,6.32),(sg*.24,6.40)],.03,.10,0)
   shell('Helmet cheek housing',[(sg*.16,5.94),(sg*.29,6.01),(sg*.30,6.19),(sg*.22,6.23)],.31,.055,0,2)
   curve('Helmet crown panel seam',[(-.23,sg*.16,6.53),(.02,sg*.22,6.50),(.20,sg*.24,6.35)],.004,2)
  # Rear: curved mirrored scapula housings and recessed spine.
  for sg in [-1,1]:
   rear_shell('Rear scapular armored housing',[(sg*.10,4.69),(sg*.83,4.82),(sg*.90,5.47),(sg*.33,5.70),(sg*.10,5.52)],.70,.12,0,1 if STYLE==1 else 2)
   # Side plumbing seen in side view, avoiding a blank rear box.
   curve('Lower dorsal power conduit',[(-.58,sg*.30,4.48),(-.69,sg*.71,4.57),(-.56,sg*.94,4.92)],.055,2)
   for j in range(5):curve('Rear cooling fin',[(-.77,sg*.32,4.89+j*.10),(-.82,sg*.65,4.95+j*.10)],.019,2)
  for j in range(9):cyl('Central back segmented spine',(-.77,-.09,4.60+j*.105),(-.77,.09,4.60+j*.105),.027,3,20)
  if STYLE==2:
   for sg in [-1,1]:
    cyl('Diesel exhaust pipe',(-.60,sg*.69,5.27),(-.83,sg*.69,6.56),.115,2)
    perforated_sleeve(sg*.69)
    ring('Exhaust rolled outlet',(-.83,sg*.69,6.56),.115,.016,3,'Z')
    cyl('Soot-dark open pipe outlet',(-.83,sg*.69,6.561),(-.83,sg*.69,6.566),.098,4)
    rear_shell('Layered diesel engine service cover',[(sg*.18,4.75),(sg*.66,4.83),(sg*.74,5.40),(sg*.30,5.53)],.83,.11,0,2)
 else:
  # Purple split chitin cuirass with pointed insect head and exposed green ribs.
  for sg in [-1,1]:
   for j in range(7):
    zz=4.35+j*.105
    curve('Overlapping exposed oblique rib',[(.27,sg*.20,zz-.06),(.42,sg*.40,zz),(.24,sg*.66,zz+.10),(-.10,sg*.73,zz+.20)],.038,1)
  for sg in [-1,1]:
   shell('Pointed overlapping chitin breast plate',[(sg*.10,4.87),(sg*.68,4.83),(sg*.96,5.15),(sg*.89,5.58),(sg*.48,5.76),(sg*.22,5.41),(sg*.06,5.12)],.42,.115,0,2)
   tissue('Recessed organic shoulder tendons',(-.10,sg*.91,5.20),(-.14,sg*1.00,5.65),.25,12)
   curve('Chitin breast scoring',[(.62,sg*.47,4.88),(.67,sg*.64,5.10),(.59,sg*.72,5.40)],.009,2)
  loft('Green sternum',[(4.60,.34,0,.11,.16),(4.99,.33,0,.15,.20),(5.42,.16,0,.17,.21)],1,power=.8)
  curve('Arched cervical tendon',[(-.46,0,5.34),(-.40,0,5.96),(-.22,0,6.20)],.25,1)
  curve('High ribbed organic collar',[(-.10,-.42,5.72),(.18,-.32,5.59),(.28,0,5.55),(.18,.32,5.59),(-.10,.42,5.72),(-.42,.25,5.98),(-.46,0,6.07),(-.42,-.25,5.98),(-.10,-.42,5.72)],.085,1)
  cranium=loft('Predatory pointed cranial shell',[(5.79,.40,0,.07,.08),(5.99,.26,0,.25,.21),(6.28,.04,0,.35,.30),(6.52,-.17,0,.25,.24),(6.65,-.28,0,.075,.07)],0,power=.85)
  # Actual slanted orbital recesses, not black triangles pasted on the skull.
  for sg in [-1,1]:
   cutter=ell('Temporary orbital cavity cutter',(.32,sg*.17,6.245),(.16,.14,.045),2);cutter.rotation_euler.x=sg*.34
   bpy.context.view_layer.objects.active=cranium;mod=cranium.modifiers.new('Carved recessed eye socket','BOOLEAN');mod.operation='DIFFERENCE';mod.solver='EXACT';mod.object=cutter;bpy.ops.object.modifier_apply(modifier=mod.name)
   PARTS[part].remove(cutter);bpy.data.objects.remove(cutter,do_unlink=True)
  horn('Raised swept cranial sagittal crest',[(.47,0,5.92),(.42,0,6.22),(.08,0,6.54),(-.29,0,6.68),(-.46,0,6.66)],.038,0,False,.75)
  for sg in [-1,1]:
   shell('Segmented insect cheek mandible',[(sg*.04,5.83),(sg*.21,5.96),(sg*.28,6.13),(sg*.12,6.07)],.40,.055,0,2)
   lens=ell('Dark recessed ocular membrane',(.245,sg*.17,6.245),(.055,.127,.038),2);lens.rotation_euler.x=sg*.34
   curve('Layered slanted orbital brow',[(.38,sg*.08,6.27),(.34,sg*.17,6.30),(.25,sg*.28,6.34)],.026,0)
   curve('Narrow luminous inset eye',[(.31,sg*.10,6.22),(.30,sg*.17,6.245),(.28,sg*.235,6.267)],.009,6)
   for j in range(3):curve('Mandible segmented inset groove',[(.465,sg*(.09+j*.025),5.89+j*.05),(.46,sg*(.16+j*.025),5.95+j*.05)],.004,2)
   tissue('Curved cervical flexor',(-.18,sg*.28,5.78),(-.38,sg*.30,6.18),.12,12)
   horn('Swept pointed cranial horn',[(-.26,sg*.18,6.36),(-.48,sg*.24,6.63),(-.72,sg*.28,6.73)],.065,1)
   rear_shell('Layered rear chitin scapula',[(sg*.11,4.72),(sg*.83,4.88),(sg*1.0,5.40),(sg*.49,5.76),(sg*.16,5.47)],.64,.17,0,2)
   horn('Swept dorsal horn',[(-.60,sg*.38,5.70),(-.90,sg*.39,6.14),(-1.15,sg*.45,6.30)],.10,1)
  tissue('Organic dorsal spine',(-.76,0,4.43),(-.83,0,5.78),.14,22)

 # Arms are authored as wrapped shells over articulated structures, not cubes.
 for side,sg in [('L',-1),('R',1)]:
  y=sg*1.40;part='Arm_'+side
  bearing((0,y,5.70),.27)
  if STYLE in [1,2]:
   shape=[(y-.49,5.49),(y+.49,5.46),(y+.56,5.94),(y+.31,6.12),(y-.36,6.08)] if STYLE==1 else [(y-.46,5.48),(y+.57,5.46),(y+.60,5.82),(y+.42,6.08),(y-.38,6.00)]
   shoulder_cap=shell('Swept rounded shoulder cap' if STYLE==1 else 'MilAgro reinforced sloping shoulder armor',shape,.04,.48 if STYLE==1 else .36,0,1)
   rear_shell('Shoulder rear cap', [(-y-.49,5.49),(-y+.49,5.46),(-y+.56,5.94),(-y+.31,6.12),(-y-.36,6.08)],.06,.43,0,2)
   shell('Shoulder lower rolled reinforcement',[(y-.48,5.49),(y+.49,5.46),(y+.49,5.54 if STYLE==1 else 5.61),(y-.48,5.57 if STYLE==1 else 5.64)],.04,.38,1,2)
   loft('Pale upper-arm wrap',[(4.94,.02,y,.21 if STYLE==2 else .19,.25),(5.16,-.03,y,.34 if STYLE==2 else .27,.33 if STYLE==2 else .31),(5.48,-.02,y,.30 if STYLE==2 else .25,.31 if STYLE==2 else .29)],1,power=.45 if STYLE==2 else .6)
   if STYLE==2:
    vent('Recessed exposed upper-arm ram',.28,y,5.21,.13,.40,3)
    cyl('Upper-arm visible piston rod',(.31,y,5.03),(.31,y,5.39),.026,3,24)
   for j in [-1,1]:hydraulic((-.17,y+j*.21,5.39),(-.12,y+j*.20,4.91))
   for j in [-1,1]:fastener((.36,y+j*.32,5.64))
   if STYLE==2:
    for j in range(5):fastener((.35,y-.36+j*.18,5.57),r=.027)
   # A genuine service aperture prevents the grille from intersecting a solid cap.
   bpy.ops.mesh.primitive_cube_add(size=1,location=(.43,y+sg*.26,5.88));cutter=bpy.context.object;cutter.data.materials.append(mats[0]);cutter.scale=(.50,.155,.195);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
   bpy.context.view_layer.objects.active=shoulder_cap;mod=shoulder_cap.modifiers.new('Recessed service grille opening','BOOLEAN');mod.operation='DIFFERENCE';mod.solver='EXACT';mod.object=cutter;bpy.ops.object.modifier_apply(modifier=mod.name);bpy.data.objects.remove(cutter,do_unlink=True)
   vent('Shoulder inset service grille',.39,y+sg*.26,5.88,.15,.19,5)
  else:
   shell('Outer chitin shoulder lobe',[(y-sg*.31,5.53),(y+sg*.39,5.34),(y+sg*.61,5.72),(y+sg*.53,6.00),(y+sg*.15,6.09),(y-sg*.40,5.93)],.02,.40,0,2)
   rear_shell('Rear chitin shoulder lobe',[(-y-sg*.43,5.42),(-y+sg*.45,5.47),(-y+sg*.57,5.86),(-y+sg*.31,6.11),(-y-sg*.37,6.04)],.12,.38,0,2)
   shell('Overlapping shoulder crown',[(y-sg*.40,5.84),(y-sg*.13,5.92),(y+sg*.40,5.90),(y+sg*.47,6.10),(y+sg*.12,6.24),(y-sg*.27,6.16)],.08,.43,0,2)
   curve('Raised chitin shoulder crest',[(.42,y-sg*.27,6.05),(.54,y,6.10),(.44,y+sg*.31,6.04)],.018,0)
   horn('Pointed shoulder shell lower spur',[(.04,y+sg*.37,5.75),(.03,y+sg*.49,5.49),(-.05,y+sg*.43,5.31)],.09,0,False,.65)
   loft('Organic purple upper arm',[(4.98,.02,y,.18,.21),(5.20,-.03,y,.26,.25),(5.47,-.06,y,.24,.23)],0,power=.9)
   tissue('Organic elbow flexor',(.10,y,4.91),(.05,y,5.14),.17,8)
  bearing((.02,y,4.77),.19)
  part='Forearm_'+side
  if STYLE in [1,2]:
   loft('Forearm anatomical inner frame',[(3.91,.13,y,.15,.21),(4.23,.08,y,.20,.25),(4.63,.02,y,.17,.22)],2,power=.6)
   gauntlet=[(y-.23,3.98),(y+.23,3.98),(y+.34,4.39),(y+.27,4.61),(y-.27,4.61),(y-.35,4.31)]
   shell('Curved armored forearm gauntlet',[(y+(yy-y)*(1.22 if STYLE==2 else 1),zz) for yy,zz in gauntlet],.20 if STYLE==2 else .16,.34 if STYLE==2 else .23,0,2)
   if STYLE==2:
    for ss in [-1,1]:lateral_shell('MilAgro deep gauntlet side casing',[(.38,4.02),(-.22,4.02),(-.31,4.38),(-.15,4.57),(.37,4.55),(.47,4.31)],y+ss*.25,ss,.08,0)
   rear_shell('Forearm rear wrap shell',[(-y-.20,4.02),(-y+.20,4.02),(-y+.25,4.43),(-y+.18,4.61),(-y-.20,4.59),(-y-.27,4.30)],.11,.15,0 if STYLE==2 else 1,2)
   if STYLE==1:shell('Pale forearm inlay',[(y-.15,4.03),(y+.15,4.03),(y+.20,4.32),(y-.20,4.32)],.40,.025,1)
   else:
    shell('MilAgro bolted wrist reinforcement',[(y-.25,3.97),(y+.25,3.97),(y+.29,4.10),(y-.29,4.10)],.36,.065,1,2)
    for j in [-1,1]:fastener((.44,y+j*.20,4.04),r=.022)
   for j in range(4):curve('Forearm recessed cooling slot',[(.40,y-.12,4.40+j*.035),(.40,y+.12,4.40+j*.035)],.009,4)
   for j in [-1,1]:hydraulic((-.16,y+j*.18,4.59),(-.10,y+j*.16,4.03))
   bearing((.15,y,3.92),.14);ARM_ANATOMY[side]=list(PARTS[part]);hand(y)
   if STYLE==2 or side=='R':
    start=len(PARTS[part]);blade(y,STYLE==2)
    pivot=Vector((.35,y,3.55));angle=sg*(.48 if STYLE==2 else .23);T=Matrix.Translation(pivot)@Matrix.Rotation(angle,4,'X')@Matrix.Translation(-pivot)
    for weapon in PARTS[part][start:]:weapon.matrix_world=T@weapon.matrix_world
   else:
    # A real curved translucent shield surface and physical emitter assembly.
    arm_part=part;part='Shield';PARTS[part]=[];PIV[part]=PIV[arm_part]
    center=(.58,y,4.45)
    pts=[(.62,y+.65*math.sin(j*math.tau/64),4.70+1.50*math.cos(j*math.tau/64)) for j in range(65)]
    curve('Shield perimeter emitter trace',pts,.008,7)
    shell('Projected curved energy shield',[(y+.65*math.sin(j*math.tau/40),4.70+1.50*math.cos(j*math.tau/40)) for j in range(40)],.60,.10,7)
    for scale in [.74,.88]:curve('Projected concentric field trace',[(.715,y+.65*scale*math.sin(j*math.tau/48),4.70+1.50*scale*math.cos(j*math.tau/48)) for j in range(49)],.005,7)
    for j in [-1,1]:
     curve('Shield physical projector prong',[(.26,y+j*.18,3.97),(.52,y+j*.35,4.20),(.59,y+j*.43,4.47)],.035,0)
     ell('Shield field emitter',(.59,y+j*.43,4.47),(.05,.07,.07),6)
    part=arm_part
  else:
   loft('Organic tapered forearm core',[(3.90,.16,y,.14,.19),(4.22,.08,y,.24,.29),(4.61,.02,y,.18,.23)],1,power=.8)
   shell('Hooked forearm chitin shell',[(y-.19,3.94),(y+.20,3.94),(y+.35,4.23),(y+.27,4.63),(y+.08,4.75),(y-.28,4.49),(y-.31,4.17)],.21,.18,0,2)
   muscle('Recessed forearm sinew',.39,y-.08,4.22,.19,.38)
   curve('Forearm lateral blade spur',[(-.12,y+sg*.25,4.42),(-.22,y+sg*.34,4.06),(-.32,y+sg*.37,3.76)],.045,0)
   ARM_ANATOMY[side]=list(PARTS[part]);hand(y,3.87,True)

 # Covered articulated abdomen/pelvis, individualized in all3 designs.
 part='Pelvis'
 loft('Nested flexible abdomen',[(3.74,-.05,0,.28,.39),(4.08,-.08,0,.31,.45),(4.42,-.08,0,.30,.43)],1 if STYLE==3 else 2)
 for j in range(3):
  zz=3.85+j*.16;w=.20+j*.035
  shell('Overlapping anatomical abdominal plate',[(-w,zz),(w,zz),(w+.035,zz+.14),(-w-.035,zz+.14)],.28,.035,1 if STYLE==3 else 1,2)
 for sg in [-1,1]:
  shell('Angled hip belt plate',[(sg*.12,3.48),(sg*.76,3.55),(sg*.83,3.80),(sg*.34,3.94),(sg*.11,3.78)],.20,.17,0,2)
  bearing((-.14,sg*.65,3.62),.22)
  hydraulic((-.37,sg*.16,3.98),(-.39,sg*.64,3.63))
 shell('Central pointed groin armor',[(-.23,3.64),(.23,3.64),(.25,3.38),(.09,3.18),(-.09,3.18),(-.25,3.38)],.32,.13,0,2)
 if STYLE==3:
  for sg in [-1,1]:horn('Paired tapered tail balance blade',[(-.39,sg*.26,3.60),(-.76,sg*.38,3.16),(-.78,sg*.50,2.60),(-.50,sg*.60,2.27)],.15,0,True,.25)

 # Legs: rebuilt long sculpted greaves, actual calf backs and ankle interfaces.
 for side,sg in [('L',-1),('R',1)]:
  y=sg*.64;part='Thigh_'+side
  bearing((0,y,3.60),.21)
  loft('Anatomical thigh structure',[(KNEE+.15,.05,y,.19,.22),(KNEE+.44,-.03,y,.27,.30),(3.41,-.08,y,.25,.28),(3.55,-.06,y,.18,.21)],1 if STYLE==3 else 2)
  shell('Wraparound thigh armor',[(y-.27,KNEE+.18),(y+.28,KNEE+.18),(y+.35,3.32),(y+.24,3.48),(y-.27,3.43),(y-.36,3.15)],.11,.24,0 if STYLE==3 else 1,2)
  if STYLE==3:muscle('Thigh organic rib field',.37,y,(KNEE+3.42)/2,.40,3.30-KNEE)
  else:
   for j in [-1,1]:hydraulic((-.22,y+j*.25,3.40),(-.13,y+j*.23,KNEE+.21))
   shell('Inset thigh service panel',[(y-.14,KNEE+.32),(y+.14,KNEE+.32),(y+.17,3.26),(y-.17,3.26)],.35,.018,1,2)
  bearing((.05,y,KNEE),.21)
  part='Shin_'+side
  loft('Calf load-bearing core',[(.61,.10,y,.19,.24),(1.25,-.15,y,.34,.29),(KNEE-.52,-.20,y,.36,.30),(KNEE-.26,-.02,y,.25,.29),(KNEE,.05,y,.18,.22)],1 if STYLE==3 else 2)
  for ss in [-1,1]:lateral_shell('Wrapped calf side armor' if STYLE!=3 else 'Swept lateral calf chitin',[(.22,.72),(-.23,.66),(-.51,1.02),(-.59,KNEE-.63),(-.30,KNEE-.18),(.18,KNEE-.16),(.30,1.18)],y+ss*.25,ss,.09,0 if STYLE!=1 else 1)
  shell('Long contoured shin greave',[(y-.26,.66),(y+.28,.66),(y+.43,1.22),(y+.39,KNEE-.48),(y+.27,KNEE-.08),(y+.16,KNEE+.10),(y-.19,KNEE+.10),(y-.31,KNEE-.19),(y-.44,1.32),(y-.35,.95)],.18,.26 if STYLE==2 else .24,0 if STYLE in [2,3] else 1,2)
  knee_shape=[(y-.26,KNEE-.16),(y+.26,KNEE-.16),(y+.29,KNEE+.17),(y-.24,KNEE+.25)] if STYLE!=2 else [(y-.30,KNEE-.18),(y+.30,KNEE-.18),(y+.33,KNEE+.10),(y+.23,KNEE+.27),(y-.24,KNEE+.23),(y-.33,KNEE+.06)]
  shell('Separate knee shield',knee_shape,.29,.09 if STYLE==2 else .14,0,2)
  if STYLE==3:
   muscle('Green muscular tibial field',.44,y,1.48,.52,1.05)
   shell('Overlapping pointed outer tibial chitin',[(y+.19,.77),(y+.42,1.02),(y+.47,1.55),(y+.30,KNEE-.20),(y+.18,KNEE-.28),(y+.31,1.40)],.29,.15,0,2)
  elif STYLE==1:
   vent('Kneecap recessed grille',.45,y,KNEE-.08,.23,.16,5)
   for j in range(2):shell('Calf small inset insignia',[(y-.07,1.70-j*.22),(y+.07,1.70-j*.22),(y+.06,1.81-j*.22),(y-.06,1.81-j*.22)],.43,.006,0)
  else:
   shell('Pale ankle reinforcement',[(y-.32,.66),(y+.33,.66),(y+.31,.92),(y-.31,.92)],.32,.08,1,2)
   for j in [-1,1]:fastener((.44,y+j*.24,1.33));fastener((.40,y+j*.26,.82))
  # Reverse calf armor and exposed rear knee/ankle mechanisms.
  rear_shell('Rear calf wrapping shell',[(-y-.29,.76),(-y+.29,.76),(-y+.34,1.42),(-y+.25,KNEE-.15),(-y-.25,KNEE-.15),(-y-.35,1.40)],.31,.15,0 if STYLE in [2,3] else 1,2)
  for j in [-1,1]:hydraulic((-.20,y+j*.20,KNEE-.20),(-.15,y+j*.17,.69))
  bearing((.13,y,.50),.19)
  if STYLE!=3:
   for ss in [-1,1]:
    ring('Ankle visible outer hinge',(.13,y+ss*.29,.50),.145,.022,3)
    hydraulic((-.32,y+ss*.22,1.24),(-.20,y+ss*.25,.48))
  part='Foot_'+side
  if STYLE==3:
   loft('Organic ankle foot',[(.09,.27,y,.43,.28),(.23,.23,y,.42,.30),(.44,.08,y,.23,.23),(.59,.04,y,.16,.18)],0,power=.75)
   for j in [-1,0,1]:
    ell('Separate armored toe root',(.43,y+j*.23,.21),(.26,.125,.15),0)
    horn('Sharpened hooked claw toe',[(.30,y+j*.23,.25),(.64,y+j*.25,.23),(.99,y+j*.26,.06)],.14,8,True,.65)
    bearing((.49,y+j*.23,.21),.055)
  else:
   loft('Armored heel counter',[(.13,-.20,y,.21,.32),(.32,-.22,y,.19,.30),(.46,-.15,y,.13,.26)],2,power=.5)
   loft('Mechanical boot sole',[(.035,.34,y,.69,.47),(.14,.35,y,.71,.48),(.21,.30,y,.65,.44)],4,power=.48)
   loft('Boot load bearing internal frame',[(.18,.32,y,.62,.43),(.25,.31,y,.60,.42),(.32,.15,y,.39,.34),(.53,.08,y,.22,.27)],2,power=.53)
   loft('Separate armored ankle cuff',[(.40,.04,y,.23,.29),(.51,.02,y,.27,.31),(.68,-.01,y,.25,.29),(.74,0,y,.20,.24)],1 if STYLE==1 else 0,power=.5)
   for j in range(3):
    xx=.21+j*.25;zz=.49-j*.10
    loft('Separate overlapping transverse toe armor',[(zz-.07,xx,y,.18,.38),(zz,xx,y,.19,.40),(zz+.055,xx-.025,y,.14,.36)],1 if STYLE==1 else 3,power=.5,sides=32)
   for j in [-1,0,1]:loft('Segmented armored toe bumper',[(.10,.87,y+j*.25,.11,.10),(.20,.88,y+j*.25,.12,.10),(.27,.82,y+j*.25,.08,.09)],1 if STYLE==1 else 3,power=.30,sides=24)
   for j in range(7):
    xx=-.18+j*.17
    for ss in [-1,1]:cyl('Separate tread lug',(xx,y+ss*.42,.09),(xx+.08,y+ss*.42,.09),.041,2,16)
    cyl('Undersole transverse tread bar',(xx,y-.40,.065),(xx,y+.40,.065),.035,2,16)
   fastener((.81,y-.22,.25));fastener((.81,y+.22,.25))

 # Ranged modules preserve the same detailed anatomy. Gameplay energy/Gatling
 # arms use these real emitters; reference swords/axes never magically fire.
 for side,sg in [('L',-1),('R',1)]:
  part='Forearm_'+side+'_Basic';PARTS[part]=[];PIV[part]=PIV['Forearm_'+side]
  for source in ARM_ANATOMY[side]:
   o=source.copy();o.data=source.data.copy();o.name='Basic '+source.name;S.collection.objects.link(o);PARTS[part].append(o)
  hand(sg*1.40,3.87 if STYLE==3 else 3.77,STYLE==3)
  part='Forearm_'+side+'_Ranged';PARTS[part]=[];PIV[part]=PIV['Forearm_'+side]
  for source in ARM_ANATOMY[side]:
   o=source.copy();o.data=source.data.copy();o.name='Ranged '+source.name;S.collection.objects.link(o);PARTS[part].append(o)
  y=sg*1.74
  loft('Integrated weapon receiver',[(3.89,.35,sg*1.48,.18,.23),(4.12,.42,sg*1.53,.31,.32),(4.43,.24,sg*1.48,.26,.27)],0,power=.58)
  cyl('Weapon chamber',(.62,y,4.21),(1.01,y,4.21),.24,2)
  if STYLE==2:
   for j in range(6):
    a=j*math.tau/6;dy=math.cos(a)*.16;dz=math.sin(a)*.16
    cyl('Long separate rotary barrel',(.90,y+dy,4.21+dz),(2.04,y+dy,4.21+dz),.047,3,32)
    cyl('Recessed barrel bore',(2.041,y+dy,4.21+dz),(2.047,y+dy,4.21+dz),.031,4,32)
   for xx in [1.02,1.62,1.96]:ring('Machined barrel cluster brace',(xx,y,4.21),.22,.025,2,'X')
  else:
   cyl('Energy arm barrel',(.87,y,4.21),(2.02,y,4.21),.14,2)
   for j in range(8):ring('Energy focusing stack',(1.01+j*.13,y,4.21),.18,.024,1 if STYLE==3 else 3,'X')
   cyl('Recessed energy aperture',(2.02,y,4.21),(2.04,y,4.21),.115,6)
   for sign in [-1,1]:curve('Shielded emitter power conduit',[(.37,y+sign*.19,4.15),(.67,y+sign*.21,4.11),(1.00,y+sign*.16,4.21)],.024,2)
 # Save editable sources with the separate detailed subassemblies intact.
 dest=R/'Art/Generated/DirectorCombots'/NAME;dest.mkdir(parents=True,exist_ok=True)
 reference_collection=bpy.data.collections.new('REFERENCE ASSEMBLY');S.collection.children.link(reference_collection)
 variants_collection=bpy.data.collections.new('INTERCHANGEABLE WEAPON MODULES');S.collection.children.link(variants_collection)
 for n,objects in PARTS.items():
  col=variants_collection if n.endswith(('_Ranged','_Basic')) else reference_collection
  for ob in objects:
   for previous in list(ob.users_collection):previous.objects.unlink(ob)
   col.objects.link(ob)
 # Editable sources have the same physical UV density and correct faction finish.
 for objects in PARTS.values():
  for ob in objects:
   for old_uv in list(ob.data.uv_layers):ob.data.uv_layers.remove(old_uv)
   physical=ob.data.uv_layers.new(name='PhysicalSurfaceUV')
   for face in ob.data.polygons:
    axis=max(range(3),key=lambda i:abs(face.normal[i]));axes=[i for i in range(3) if i!=axis]
    for li in face.loop_indices:
     q=ob.matrix_world@ob.data.vertices[ob.data.loops[li].vertex_index].co;physical.data[li].uv=(q[axes[0]]*.75,q[axes[1]]*.75)
 normal_path=R/'Art/External/PolyHaven/rusty_metal_02/rusty_metal_02_nor_dx_4k.png'
 if normal_path.exists():
  image=bpy.data.images.load(str(normal_path),check_existing=True);image.colorspace_settings.name='Non-Color'
  for material in mats[:7]:
   nodes=material.node_tree.nodes;links=material.node_tree.links;tex=nodes.new('ShaderNodeTexImage');tex.image=image;normal=nodes.new('ShaderNodeNormalMap');normal.inputs['Strength'].default_value=.20
   flip=nodes.new('ShaderNodeVectorMath');flip.operation='MULTIPLY_ADD';flip.inputs[1].default_value=(1,-1,1);flip.inputs[2].default_value=(0,1,0);links.new(tex.outputs['Color'],flip.inputs[0]);links.new(flip.outputs['Vector'],normal.inputs['Color']);links.new(normal.outputs['Normal'],nodes.get('Principled BSDF').inputs['Normal'])
 variants_collection.hide_viewport=True;variants_collection.hide_render=True
 bpy.ops.wm.save_as_mainfile(filepath=str(R/'Art/Source'/('DirectorCombot_'+NAME+'.blend')))
 variants_collection.hide_viewport=False;variants_collection.hide_render=False
 row={'style':STYLE,'name':NAME,'reference':'Art/References/Director/'+NAME+'.png','pivots_m':PIV,'parts':[]}
 for n,objs in PARTS.items():
  bpy.ops.object.select_all(action='DESELECT')
  for o in objs:o.select_set(True)
  bpy.context.view_layer.objects.active=objs[0];bpy.ops.object.join();o=bpy.context.object;o.name=n;S.cursor.location=PIV[n];bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0);bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
  bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.000001);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
  wear=bm.loops.layers.color.new('Color')
  for f in bm.faces:
   for lp in f.loops:
    bend=max((abs(e.calc_face_angle(0.)) for e in lp.vert.link_edges),default=0.)
    strength=max(0.,min(1.,(bend-.16)*1.2));lp[wear]=(strength,strength,strength,1)
  bm.to_mesh(o.data);bm.free()
  # Physical-scale UV projection: detailed surfaces retain consistent texel density.
  for prior_uv in list(o.data.uv_layers):o.data.uv_layers.remove(prior_uv)
  uv=o.data.uv_layers.new(name='PhysicalSurfaceUV')
  for f in o.data.polygons:
   axis=max(range(3),key=lambda i:abs(f.normal[i]));axes=[i for i in range(3) if i!=axis]
   for idx in f.loop_indices:
    q=o.data.vertices[o.data.loops[idx].vertex_index].co;uv.data[idx].uv=(q[axes[0]]*.75,q[axes[1]]*.75)
  bounds=[[min(v[i] for v in o.bound_box)*100 for i in range(3)],[max(v[i] for v in o.bound_box)*100 for i in range(3)]]
  tris=sum(len(f.vertices)-2 for f in o.data.polygons)
  coords=array.array('f',[0.])* (len(o.data.vertices)*3);o.data.vertices.foreach_get('co',coords)
  indices=array.array('i',[0])*len(o.data.loops);o.data.loops.foreach_get('vertex_index',indices)
  uvs=array.array('f',[0.])*(len(uv.data)*2);uv.data.foreach_get('uv',uvs)
  colors=array.array('f',[0.])*(len(o.data.color_attributes['Color'].data)*4);o.data.color_attributes['Color'].data.foreach_get('color',colors)
  geom_hash=hashlib.sha256(coords.tobytes()+indices.tobytes()+uvs.tobytes()+colors.tobytes()+'|'.join(m.name for m in o.data.materials).encode()).hexdigest()
  cached=OLD.get((NAME,n),{}).get('authoring_sha256')==geom_hash and (dest/(n+'.fbx')).exists()
  o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))));bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free()
  if not cached:bpy.ops.export_scene.fbx(filepath=str(dest/(n+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1.,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
  row['parts'].append({'name':n,'triangles':tris,'expected_bounds_cm':bounds,'authored_subassemblies':len(objs),'authoring_sha256':geom_hash,'unchanged_export_cached':cached})
 ALL.append(row);print('PF_DIRECTOR_COMBOT_EXPORTED '+NAME,flush=True)
(R/'Art/Generated/DirectorCombots/manifest.json').write_text(json.dumps({'variants':ALL,'geometry':'New closed sculpted shells, anatomy, mechanisms and articulated digits; no rejected meshes reused'},indent=2));print('PF_DIRECTOR_COMBOT_ART_PASS',flush=True)
