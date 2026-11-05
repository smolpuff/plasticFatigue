"""Ground-up original-game silhouette reconstruction, independent of rejected chassis.
New authored surfaces. 12 export pivots retain game integration, not old geometry.
Reference: original-faction-cg-comparison.jpg + actual gameplay screenshots.
"""
import bpy,math,json,bmesh,sys
from pathlib import Path
from mathutils import Vector,Matrix
R=Path(__file__).resolve().parents[2]
PIVOTS={'Torso':(0,0,4.70),'Arm_L':(0,-1.74,5.75),'Arm_R':(0,1.74,5.75),'Forearm_L':(.12,-1.74,4.72),'Forearm_R':(.12,1.74,4.72),'Pelvis':(0,0,3.35),'Thigh_L':(0,-.69,3.22),'Thigh_R':(0,.69,3.22),'Shin_L':(.10,-.69,1.85),'Shin_R':(.10,.69,1.85),'Foot_L':(.06,-.69,.42),'Foot_R':(.06,.69,.42)}
variants=[]
for STYLE,NAME in [(1,'RimTech'),(2,'MilAgro'),(3,'Neuropa')]:
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
 for m in list(bpy.data.materials):bpy.data.materials.remove(m)
 scene=bpy.context.scene;scene.unit_settings.system='METRIC';scene.unit_settings.scale_length=1.
 mats=[]
 for n,col,metal,rough in [('Paint_Blue',(.025,.08,.18,1),.25,.36),('Paint_White',(.52,.55,.49,1),.25,.42),('Gunmetal',(.045,.055,.05,1),.85,.32),('Steel',(.26,.29,.26,1),.95,.28),('Rubber',(.012,.018,.013,1),.05,.6),('Warning',(.55,.37,.04,1),.6,.34),('Optics',(.04,.25,.10,1),.5,.2)]:
  m=bpy.data.materials.new(n);m.diffuse_color=col;mats.append(m)
 parts={k:[] for k in PIVOTS};current='Torso'
 def part(n):
  global current
  current=n
 def done(o,mat=0,bevel=0,smooth=True):
  o.data.materials.append(mats[mat])
  if bevel:
   q=o.modifiers.new('Armor edge radius','BEVEL');q.width=bevel;q.segments=3;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=q.name)
  for f in o.data.polygons:f.use_smooth=smooth
  o['CombotPart']=current;parts[current].append(o);return o
 def ell(n,p,scale,mat=0):
  bpy.ops.mesh.primitive_uv_sphere_add(segments=40,ring_count=24,location=p);o=bpy.context.object;o.name=n;o.scale=scale;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);return done(o,mat)
 def loft(n,rings,mat=0,sides=40,flat=False,power=1.):
  # Rings are z,cx,cy,fore-aft radius,lateral radius; compound curved surfaces.
  vs=[]
  for z,x,y,rx,ry in rings:
   for i in range(sides):
    a=math.tau*i/sides;c,s=math.cos(a),math.sin(a);vs.append((x+rx*math.copysign(abs(c)**power,c),y+ry*math.copysign(abs(s)**power,s),z))
  fs=[tuple(range(sides-1,-1,-1)),tuple((len(rings)-1)*sides+i for i in range(sides))]
  for j in range(len(rings)-1):
   for i in range(sides):fs.append((j*sides+i,j*sides+(i+1)%sides,(j+1)*sides+(i+1)%sides,(j+1)*sides+i))
  me=bpy.data.meshes.new(n);me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new(n,me);scene.collection.objects.link(o);return done(o,mat,.018 if flat else 0,not flat)
 def rod(n,a,b,r,mat=2,sides=32):
  a,b=Vector(a),Vector(b);v=b-a;bpy.ops.mesh.primitive_cylinder_add(vertices=sides,radius=r,depth=v.length,location=(a+b)/2);o=bpy.context.object;o.name=n;o.rotation_euler=v.to_track_quat('Z','Y').to_euler();return done(o,mat,.008)
 def torus(n,p,r,t=.025,mat=3,axis='Y'):
  bpy.ops.mesh.primitive_torus_add(major_segments=48,minor_segments=10,major_radius=r,minor_radius=t,location=p,rotation={'X':(0,math.pi/2,0),'Y':(math.pi/2,0,0),'Z':(0,0,0)}[axis]);o=bpy.context.object;o.name=n;return done(o,mat)
 def panel(n,outline,x,thick,mat=0):
  # Y/Z outline; sculpted trapezoids only for the actual angular MilAgro design.
  vs=[(x,y,z) for y,z in outline]+[(x+thick,y,z) for y,z in outline];k=len(outline);fs=[tuple(range(k-1,-1,-1)),tuple(range(k,2*k))]+[(i,(i+1)%k,(i+1)%k+k,i+k) for i in range(k)]
  me=bpy.data.meshes.new(n);me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new(n,me);scene.collection.objects.link(o);return done(o,mat,.025,False)
 def bolt(p,axis='X'):
  d=Vector({'X':(1,0,0),'Y':(0,1,0),'Z':(0,0,1)}[axis]);v=Vector(p);rod('Flush recessed fastener',v-d*.01,v+d*.02,.028,3,6)
 def ribs(a,b,count,r,mat=2):
  a,b=Vector(a),Vector(b)
  for i in range(count):
   q=a+(b-a)*i/max(1,count-1);ell('Segmented flexible conduit',q,(r,r*.8,r*.45),mat)
 def stripe(a,b,r=.022,mat=1):rod('Inlaid identification trim',a,b,r,mat,20)
 def seam(a,b):stripe(a,b,.012,4)
 def shoulder_cap(n,y,mat=0):
  # A cut-away armored hood with a flat lower lip, not a spherical ball.
  loft(n,[(5.55,-.03,y,.54,.51),(5.61,-.05,y,.65,.58),(5.97,-.15,y,.67,.60),(6.11,-.19,y,.52,.51),(6.14,-.20,y,.35,.39)],mat,power=.72)
  loft(n+' undercut gasket',[(5.51,-.03,y,.51,.48),(5.57,-.03,y,.55,.52)],2,power=.72)
 def vent(n,x,y,z,w,h,mat=2):
  panel(n,[(y-w/2,z-h/2),(y+w/2,z-h/2),(y+w/2,z+h/2),(y-w/2,z+h/2)],x,.025,mat)
  for j in range(7):stripe((x+.03,y-w*.40+j*w*.13,z-h*.40),(x+.03,y-w*.40+j*w*.13,z+h*.40),.012,3 if mat==2 else 2)
 def canopy(n,sign):
  # Swept arch-shaped Neuropa armor: two overlapping shell plates, not
  # separate vertical ellipsoids. The gap exposes the recessed dorsal ribs.
  vs=[];rows=17;cols=13
  for j in range(rows):
   angle=sign*(.07+1.52*j/(rows-1));q=abs(math.sin(angle))
   for k in range(cols):
    t=k/(cols-1);x=(-1.02+.28*q)*(1-t)+(.40+.12*q)*t
    z=5.19+.94*math.cos(angle)+.16*math.sin(t*math.pi)
    vs.append((x,1.28*math.sin(angle),z))
  fs=[(j*cols+k,j*cols+k+1,(j+1)*cols+k+1,(j+1)*cols+k) for j in range(rows-1) for k in range(cols-1)]
  me=bpy.data.meshes.new(n);me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new(n,me);scene.collection.objects.link(o)
  q=o.modifiers.new('Real overlapping shell thickness','SOLIDIFY');q.thickness=.075;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=q.name);done(o,1,.012)
 # TORSO. Each faction is authored separately; no inherited old chassis parts.
 part('Torso')
 if STYLE==1:
  loft('Rimtech contoured armored breast',[(4.05,-.10,0,.38,.54),(4.28,-.08,0,.49,.66),(4.67,-.08,0,.65,.88),(5.12,-.10,0,.73,1.03),(5.43,-.15,0,.66,1.09),(5.59,-.22,0,.46,.91)],0,power=.57)
  # The original has a low elongated sensor pod, not a human helmet on a neck.
  loft('Low flattened lateral sensor cockpit',[(5.63,.15,0,.52,.63),(5.69,.21,0,.64,.73),(5.88,.17,0,.65,.72),(5.98,.06,0,.43,.51)],0,power=.62)
  panel('Recessed cockpit visor',[(-.55,5.73),(.55,5.73),(.49,5.83),(-.49,5.83)],.83,.025,4)
  stripe((.864,-.45,5.785),(.864,.45,5.785),.018,6)
  for sign in [-1,1]:
   torus('Cockpit lateral sensor race',(.20,sign*.71,5.78),.13,.028,3,'Y')
   ell('Amber lateral sensor',(.20,sign*.733,5.78),(.085,.018,.085),5)
  for sign in [-1,1]:
   panel('Rimtech ivory chest piping',[(sign*.18,5.32),(sign*.96,5.42),(sign*.89,5.30),(sign*.18,5.19)],.665,.025,1)
   panel('Separate inset lower chest armor',[(sign*.13,5.15),(sign*.85,5.25),(sign*.72,4.62),(sign*.16,4.41)],.59,.075,0)
   seam((.67,sign*.15,4.48),(.69,sign*.15,5.14))
   torus('Lower torso recessed socket',(.47,sign*.73,4.20),.13,.035,2,'X')
   vent('Recessed chest thermal field',.635,sign*.72,5.16,.26,.25)
  loft('Rounded dorsal reactor spine',[(4.3,-.75,0,.30,.35),(5.3,-.88,0,.37,.41),(5.65,-.78,0,.24,.32)],2)
 elif STYLE==2:
  panel('MilAgro tapered angular hull',[(-.99,5.60),(-.73,5.83),(.73,5.83),(.99,5.60),(1.07,5.03),(.47,4.31),(-.47,4.31),(-1.07,5.03)],-.60,1.17,0)
  panel('Forward sloped attack breast',[(-.96,5.52),(-.66,5.64),(.66,5.64),(.96,5.52),(.63,4.79),(-.63,4.79)],.58,.16,2)
  for sign in [-1,1]:
   panel('Raised red chest chevron',[(sign*.12,5.48),(sign*.95,5.60),(sign*.80,5.30),(sign*.20,5.07)],.76,.07,0)
   panel('Inset diagonal thermal vent',[(sign*.68,5.08),(sign*.90,5.31),(sign*.95,4.99),(sign*.73,4.76)],.77,.025,2)
   for j in range(4):stripe((.81,sign*.73,4.82+j*.075),(.81,sign*.90,5.00+j*.075),.013,3)
  # Small recessed red wedge face protected by torso/shoulder cowl.
  panel('Integrated recessed head cowl',[(-.32,5.91),(-.20,6.09),(.20,6.09),(.32,5.91),(.23,5.61),(-.23,5.61)],-.15,.51,0)
  panel('Angular recessed face',[(-.17,5.91),(0,6.01),(.17,5.91),(.11,5.70),(-.11,5.70)],.37,.025,2)
  stripe((.405,-.12,5.91),(.405,.12,5.91),.018,5)
 else:
  # Neuropa's defining insectoid arched carapace; no separate humanoid head.
  loft('Neuropa narrow recessed thorax',[(4.01,-.32,0,.30,.38),(4.38,-.36,0,.44,.57),(4.91,-.40,0,.56,.75),(5.43,-.61,0,.61,.86),(5.89,-.70,0,.53,.65),(6.10,-.66,0,.24,.29)],0)
  canopy('Left swept overlapping carapace canopy',-1);canopy('Right swept overlapping carapace canopy',1)
  loft('Compact head recessed beneath hood',[(4.73,.24,0,.10,.13),(4.95,.26,0,.23,.27),(5.17,.10,0,.28,.30),(5.30,-.04,0,.19,.24)],1,power=.48)
  for sign in [-1,1]:
   loft('Lateral overlapping low carapace lip',[(4.85,-.04,sign*.80,.20,.17),(5.05,-.10,sign*.92,.31,.26),(5.32,-.24,sign*1.03,.38,.29),(5.55,-.36,sign*1.04,.33,.25)],1,power=.52)
   for j in range(9):
    yy=sign*(.31+j*.075);z=5.19+.94*math.sqrt(max(0,1-(yy/1.28)**2))-.08
    rod('Recessed green front carapace gill',(.46,yy,z),(.48,yy,z-.22),.021,6,20)
   ribs((.12,sign*.47,4.29),(.13,sign*.60,4.74),7,.085,2)
  for y in [-.11,.11]:ell('Deep set alien sensor',(.50,y,4.98),(.018,.045,.025),6)
 for sign in [-1,1]:
  # All have real rounded bearings rather than empty rectangular upper-arm tubes.
  rod('Shoulder spindle',(0,sign*1.12,5.75),(0,sign*1.73,5.75),.26,3)
 # ARMS: isolated upper arm and forearm at existing physical joints.
 for side,sign in [('L',-1),('R',1)]:
  y=sign*1.74;part('Arm_'+side)
  if STYLE==1:
   shoulder_cap('Rimtech cutaway shoulder casing',y)
   panel('Ivory shoulder rim',[(y-.50,5.63),(y+.50,5.63),(y+.51,5.71),(y-.51,5.71)],.52,.025,1)
   vent('Shoulder slotted inset',.53,y,5.88,.47,.20)
   rod('Exposed upper arm actuator',(0,y,5.55),(.12,y,4.85),.19,3)
   loft('Curved pale bicep shell',[(4.89,.10,y,.23,.26),(5.15,.04,y,.34,.31),(5.48,-.02,y,.30,.27)],1)
  elif STYLE==2:
   panel('MilAgro broad outward-sloped shoulder',[(y-sign*.53,6.23),(y+sign*.61,6.35),(y+sign*.82,5.83),(y+sign*.57,5.49),(y-sign*.38,5.62)],-.58,1.16,0)
   for z in [5.60,6.18]:stripe((.61,y-sign*.37,z),(.61,y+sign*.57,z+.05),.025,1)
   panel('MilAgro inset shoulder face',[(y-sign*.36,6.12),(y+sign*.48,6.20),(y+sign*.61,5.88),(y+sign*.42,5.68),(y-sign*.29,5.76)],.605,.03,2)
   panel('Red armored shoulder face',[(y-sign*.29,6.07),(y+sign*.41,6.13),(y+sign*.50,5.90),(y+sign*.35,5.77),(y-sign*.23,5.82)],.645,.035,0)
   for j in range(5):vent('Shoulder cooling slit',.684,y+sign*(.04+j*.075),5.89,.035,.13,2)
   rod('MilAgro thick shoulder piston',(-.12,y,5.52),(.12,y,4.83),.29,2)
   for z in [4.95,5.31]:torus('Recessed bicep articulation collar',(.05,y,z),.30,.018,3,'Z')
   panel('MilAgro angular upper arm sleeve',[(y-.34,5.58),(y+.34,5.58),(y+.39,5.05),(y+.25,4.89),(y-.25,4.89),(y-.39,5.05)],-.20,.73,1)
   panel('Red upper arm insert',[(y-.23,5.48),(y+.23,5.48),(y+.25,5.07),(y-.25,5.07)],.54,.035,0)
  else:
   loft('Neuropa outward swept shoulder carapace',[(5.12,.04,y+sign*.25,.26,.25),(5.35,-.04,y+sign*.18,.39,.41),(5.67,-.23,y,.48,.52),(5.95,-.41,y-sign*.12,.45,.48),(6.10,-.52,y-sign*.22,.27,.29)],1,power=.48)
   ell('Purple lower shoulder exoshell',(.02,y,5.25),(.38,.32,.31),0)
   ribs((-.18,y,5.41),(.12,y,4.78),9,.20,2)
   vent('Recessed shoulder gill field',.455,y,5.65,.49,.33,2)
   for j in range(7):rod('Green shoulder gill',(.49,y-.21+j*.07,5.78),(.49,y-.21+j*.07,5.50),.018,6,20)
  rod('Elbow transverse axle',(.12,y-.33,4.72),(.12,y+.33,4.72),.23,3)
  for t in [-1,1]:torus('Elbow bearing race',(.12,y+t*.34,4.72),.22,.025,2)
  part('Forearm_'+side)
  if STYLE==1:
   loft('Rimtech tapered rounded forearm',[(3.81,.22,y,.23,.25),(4.10,.27,y,.38,.39),(4.47,.19,y,.37,.38),(4.65,.12,y,.23,.26)],0)
   stripe((.52,y-.25,4.14),(.47,y+.25,4.14),.035,1)
  elif STYLE==2:
   panel('MilAgro angular armored forearm',[(y-.40,4.52),(y+.40,4.52),(y+.48,3.91),(y+.24,3.73),(y-.24,3.73),(y-.48,3.91)],-.26,1.0,0)
   for z in [3.85,4.40]:stripe((.76,y-.35,z),(.76,y+.35,z),.04,1)
  else:
   loft('Neuropa curved swollen forearm',[(3.74,.29,y,.18,.20),(4.04,.30,y,.43,.38),(4.40,.16,y,.42,.35),(4.65,.12,y,.22,.24)],1)
   ribs((.61,y-.22,3.96),(.61,y+.22,4.31),6,.095,2)
  if side=='R':
   if STYLE==2:
    rod('Gatling receiver',(.65,y,4.21),(1.10,y,4.21),.35,2)
    for j in range(6):
     a=j*math.tau/6;dy=math.cos(a)*.22;dz=math.sin(a)*.22;rod('Functional six barrel cluster',(1.,y+dy,4.21+dz),(2.04,y+dy,4.21+dz),.068,3);rod('Barrel bore',(2.04,y+dy,4.21+dz),(2.055,y+dy,4.21+dz),.045,4)
    for x in [1.04,1.68,1.99]:torus('Gatling retaining ring',(x,y,4.21),.30,.035,2,'X')
   else:
    rod('Energy arm emitter',(.62,y,4.21),(2.04,y,4.21),.17 if STYLE==1 else .13,2)
    for j in range(6):torus('Energy focusing coils',(.85+j*.19,y,4.21),.24 if STYLE==1 else .20,.035,3 if STYLE==1 else 6,'X')
    ell('Optical emitter face',(2.045,y,4.21),(.025,.12,.12),6)
  elif STYLE==1:
   # Actual original-style long katana-arm silhouette rather than a toy fist.
   rod('Sword wrist tang',(.28,y,3.98),(.28,y,3.48),.11,2)
   rod('Katana guard',(.08,y,3.48),(.61,y,3.48),.055,5)
   # Thin, tapered, curved blade in sagittal plane.
   vs=[(.22,y-.045,3.48),(.42,y-.045,3.48),(.72,y-.018,1.16),(.65,y,1.02),(.22,y+.045,3.48),(.42,y+.045,3.48),(.72,y+.018,1.16)]
   fs=[(0,1,2,3),(4,6,5),(0,4,5,1),(1,5,6,2),(2,6,3),(3,6,4,0)];me=bpy.data.meshes.new('Katana');me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new('Rimtech long tapered katana',me);scene.collection.objects.link(o);done(o,3,.003,False)
  elif STYLE==2:
   rod('Battleaxe long haft',(.30,y,3.96),(.30,y,2.15),.105,2)
   # Sweeping crescent blade with sharpened rim, not a hammer block.
   outline=[(-.10,3.08),(.26,3.18),(.92,2.98),(1.20,2.62),(.95,2.16),(.36,1.98),(.51,2.39),(.39,2.74),(.12,2.89)]
   vs=[(x,y+t,z) for t in [-.075,.075] for x,z in outline];n=len(outline);fs=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)];me=bpy.data.meshes.new('Axe');me.from_pydata(vs,[],fs);me.update();o=bpy.data.objects.new('MilAgro curved axe arm',me);scene.collection.objects.link(o);done(o,3,.015,False)
  else:
   # Three alien talons with curved taper, based on original Neuropa claw imagery.
   for j in [-1,0,1]:
    yy=y+j*.22
    loft('Neuropa articulated claw root',[(3.25,.52,yy,.11,.09),(3.56,.30,yy,.15,.12),(3.85,.25,yy,.13,.11)],1,sides=24,power=.7)
    rod('Claw knuckle',(.57,yy-.12,3.30),(.57,yy+.12,3.30),.11,2)
    loft('Neuropa curved distal talon',[(2.72,.91,yy,.012,.015),(2.94,.86,yy,.07,.055),(3.22,.63,yy,.11,.085),(3.30,.57,yy,.09,.09)],1,sides=24,power=.7)
 # HIPS/LEGS: independent faction geometry with real anatomical negative space.
 part('Pelvis')
 rod('Waist structural swivel',(0,0,3.4),(0,0,4.17),.43,2)
 for z in [3.49,3.82]:torus('Recessed waist bearing',(0,0,z),.44,.018,3,'Z')
 if STYLE==1:
  loft('Rimtech pelvic saddle',[(3.02,.03,0,.36,.68),(3.20,.05,0,.51,.84),(3.50,.02,0,.47,.78),(3.64,0,0,.33,.57)],0,power=.6)
  for sign in [-1,1]:panel('Separate hip armor',[(sign*.18,3.53),(sign*.79,3.53),(sign*.69,3.13),(sign*.21,3.10)],.51,.035,0)
  loft('Nested armored lower abdomen',[(3.46,-.04,0,.36,.49),(3.73,-.04,0,.46,.60),(4.05,-.10,0,.36,.52)],0,power=.65)
 elif STYLE==2:
  panel('MilAgro pelvis wedge',[(-.93,3.63),(.93,3.63),(.82,3.03),(.30,2.82),(-.30,2.82),(-.82,3.03)],-.42,1.05,0)
  panel('Nested angular abdominal armor',[(-.53,4.23),(.53,4.23),(.46,3.54),(-.46,3.54)],-.22,.66,2)
  for sign in [-1,1]:panel('Red abdominal overlap',[(sign*.08,4.18),(sign*.42,4.18),(sign*.35,3.72),(sign*.10,3.62)],.45,.035,0)
 else:
  loft('Neuropa segmented hip carapace',[(3.04,-.12,0,.29,.56),(3.30,-.13,0,.42,.72),(3.55,-.23,0,.37,.65),(3.65,-.27,0,.26,.45)],0,power=.7)
  loft('Neuropa nested segmented abdomen',[(3.43,-.18,0,.30,.44),(3.73,-.23,0,.34,.48),(4.13,-.28,0,.29,.41)],0,power=.65)
  for j in range(3):panel('Overlapping abdominal shell', [(-.26+j*.035,3.97-j*.18),(.26-j*.035,3.97-j*.18),(.22-j*.035,3.80-j*.18),(-.22+j*.035,3.80-j*.18)],.40-j*.025,.055,1)
 for side,sign in [('L',-1),('R',1)]:
  y=sign*.69;part('Thigh_'+side);rod('Hip joint axle',(0,y-.25,3.22),(0,y+.25,3.22),.27,2)
  if STYLE==1:loft('Rimtech compact ivory thigh',[(2.13,.1,y,.19,.21),(2.40,.07,y,.28,.27),(2.87,-.03,y,.29,.28),(3.10,0,y,.22,.23)],1,power=.75)
  elif STYLE==2:
   loft('MilAgro armored thigh',[(1.98,.1,y,.29,.32),(2.40,.05,y,.43,.42),(2.90,-.06,y,.40,.40),(3.18,0,y,.28,.32)],1,sides=8,flat=True)
   panel('MilAgro inset thigh plate',[(y-.25,2.92),(y+.25,2.92),(y+.23,2.24),(y-.23,2.24)],.43,.065,0)
  else:
   loft('Neuropa bowed organic thigh',[(1.97,.1,y,.24,.26),(2.26,-.13,y,.36,.37),(2.71,-.27,y,.37,.38),(3.15,-.03,y,.24,.26)],0)
   for j in range(8):ell('Thigh flexible rib',(.20,y,2.18+j*.10),(.19,.31,.025),2)
  rod('Knee joint',( .10,y-.32,1.85),(.10,y+.32,1.85),.25,2)
  part('Shin_'+side)
  if STYLE==1:
   loft('Rimtech flared tall wraparound calf greave',[(.30,.04,y,.50,.54),(.47,.02,y,.54,.57),(.98,-.02,y,.48,.48),(1.53,-.02,y,.39,.40),(1.99,.10,y,.29,.31),(2.15,.11,y,.24,.26)],1,power=.66)
   loft('Blue knee cap with cutaway rim',[(1.70,.27,y,.19,.29),(1.89,.29,y,.25,.32),(2.06,.23,y,.18,.26)],0,power=.65)
   seam((.48,y-.28,.50),(.38,y-.28,1.58));seam((.48,y+.28,.50),(.38,y+.28,1.58))
   for j in [-1,1]:
    stripe((.49,y+j*.38,.52),(.46,y+j*.35,.80),.014,0)
    bolt((.47,y+j*.31,.62))
  elif STYLE==2:
   loft('MilAgro flared angular armored greave',[(.35,.08,y,.58,.61),(.62,.02,y,.60,.62),(1.38,-.03,y,.47,.48),(1.83,.10,y,.34,.37)],1,sides=8,flat=True)
   panel('Deep red shin inset',[(y-.29,1.65),(y+.29,1.65),(y+.31,.64),(y-.31,.64)],.50,.045,0)
   panel('MilAgro trapezoid knee',[(y-.34,2.07),(y+.34,2.07),(y+.42,1.70),(y-.42,1.70)],.31,.29,0)
  else:
   loft('Neuropa bowed alien shin',[(.48,.08,y,.27,.31),(.75,-.10,y,.37,.42),(1.14,-.32,y,.44,.45),(1.53,-.25,y,.37,.39),(1.85,.10,y,.24,.25)],0)
   for j in range(11):
    ell('Dark tibial rib',(.16-.10*math.sin(j*math.pi/10),y, .67+j*.095),(.13,.32,.025),2)
    rod('Inset green tibial rib',(.28-.10*math.sin(j*math.pi/10),y-.23,.67+j*.095),(.28-.10*math.sin(j*math.pi/10),y+.23,.67+j*.095),.014,6,20)
   loft('Curved pointed knee carapace',[(1.56,.32,y,.12,.15),(1.79,.29,y,.23,.30),(2.02,.21,y,.20,.27),(2.10,.16,y,.09,.15)],1,power=.7)
  part('Foot_'+side)
  if STYLE==1:
   loft('Rimtech low wedge skate foot',[(.05,.42,y,.80,.48),(.13,.43,y,.83,.49),(.25,.41,y,.77,.46),(.35,.20,y,.55,.37),(.47,.06,y,.32,.29)],0,sides=12,flat=True)
   loft('Boot dark separate sole',[(.025,.43,y,.82,.49),(.09,.43,y,.84,.50)],2,sides=12,flat=True)
   for j in [-1,0,1]:rod('Boot toe cleat',(.99,y+j*.22,.13),(1.24,y+j*.22,.12),.04,3)
  elif STYLE==2:
   loft('MilAgro heavy chisel foot',[(.06,.39,y,.89,.54),(.20,.38,y,.94,.55),(.43,.12,y,.61,.46),(.53,.06,y,.43,.38)],2,sides=8,flat=True)
   panel('Red toe armor',[(y-.36,.35),(y+.36,.35),(y+.43,.16),(y-.43,.16)],.92,.10,0)
  else:
   ell('Neuropa rear heel pod',(-.20,y,.29),(.56,.42,.26),0)
   for j in [-1,0,1]:
    loft('Neuropa low broad pointed toe',[(.04,.49,y+j*.24,.59,.15),(.12,.49,y+j*.24,.60,.17),(.23,.36,y+j*.24,.44,.17),(.30,.20,y+j*.24,.23,.14)],1,sides=12,flat=True)
    seam((.61,y+j*.24-.13,.21),(.61,y+j*.24+.13,.21))
 # Fine armor structure: attached inset panels, seams, hinges and hydraulic lines.
 # These follow the source design's existing armor fields, not an extra chassis.
 for side,sign in [('L',-1),('R',1)]:
  yy=sign*1.74;part('Forearm_'+side)
  if STYLE in [1,2]:
   for j in [-1,1]:
    seam((.57,yy+j*.25,3.99),(.49,yy+j*.25,4.45));bolt((.58,yy+j*.24,4.06))
   vent('Recessed forearm service vent',.61,yy,4.30,.22,.17)
  part('Thigh_'+side)
  for j in [-1,1]:rod('Leg hydraulic piston',(-.22,sign*.69+j*.25,3.05),(-.12,sign*.69+j*.25,2.15),.045,3)
  part('Shin_'+side)
  if STYLE in [1,2]:
   for j in [-1,1]:
    seam((.48,sign*.69+j*.26,.70),(.40,sign*.69+j*.26,1.44));bolt((.47,sign*.69+j*.29,.74))
 # Recessed maintenance detail follows armor, never dictates overall shape.
 for n in ['Torso','Arm_L','Arm_R']:
  part(n)
  if n=='Torso':
   for y in [-.30,.30]:bolt((.80,y,4.53))
  else:
   yy=-1.74 if n.endswith('L') else 1.74
   for j in [-1,1]:bolt((.59,yy+j*.24,5.78))
 out=R/'Art/Generated/OriginalCombots'/NAME;out.mkdir(parents=True,exist_ok=True)
 bpy.ops.wm.save_as_mainfile(filepath=str(R/'Art/Source'/('OriginalCombot_'+NAME+'.blend')))
 row={'style':STYLE,'name':NAME,'reference':'Original CG comparison and actual gameplay; authored reconstruction, native geometry parity not established','parts':[]}
 for n,objects in parts.items():
  bpy.ops.object.select_all(action='DESELECT')
  for o in objects:o.select_set(True)
  bpy.context.view_layer.objects.active=objects[0];bpy.ops.object.join();o=bpy.context.object;o.name=n;scene.cursor.location=PIVOTS[n];bpy.ops.object.origin_set(type='ORIGIN_CURSOR');o.location=(0,0,0);bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
  bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=.015);bpy.ops.object.mode_set(mode='OBJECT')
  bounds=[[min(v[i] for v in o.bound_box)*100 for i in range(3)],[max(v[i] for v in o.bound_box)*100 for i in range(3)]];tris=sum(len(f.vertices)-2 for f in o.data.polygons)
  o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))));bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free()
  bpy.ops.export_scene.fbx(filepath=str(out/(n+'.fbx')),use_selection=True,object_types={'MESH'},global_scale=1.,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,add_leaf_bones=False,bake_anim=False,path_mode='STRIP')
  row['parts'].append({'name':n,'triangles':tris,'expected_bounds_cm':bounds})
 variants.append(row);print('PF_ORIGINAL_REBUILD_EXPORTED '+NAME,flush=True)
(R/'Art/Generated/OriginalCombots/manifest.json').write_text(json.dumps({'variants':variants,'geometry':'Entirely new authored model surfaces; no rejected chassis geometry reused'},indent=2));print('PF_ORIGINAL_REBUILD_ART_PASS',flush=True)
