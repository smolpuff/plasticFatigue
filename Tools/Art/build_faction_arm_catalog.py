"""Original modular Combot arm art, based on the faction roles described on manual PDF36–40.

Coordinates are metres. +X is forward. Each socket is the grip on the basic forearm.
The rotating Neuropa energy wheel has a separate axle-centred mesh.
"""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from combot_equipment_mesh import start, finish, grip, custom, cyl, plate, export
import bpy
from mathutils import Vector

BLUE, WHITE, IRON, STEEL = 'Paint_Blue', 'Paint_White', 'Gunmetal', 'Steel'
RED, VIOLET, BONE, GLOW = 'MilAgroPaint', 'NeuropaShell', 'Bone', 'FieldLight'

def module(name):
    module.index += 1
    start(name, module.index*3.6)
module.index=-1

def oval(name, center, radii, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=12,location=center)
    obj=bpy.context.object
    obj.scale=radii
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    for poly in obj.data.polygons: poly.use_smooth=True
    return finish(obj,name,mat)

def loft(name,sections,mat,sides=8):
    """Sections perpendicular to forward axis, each with x,y,z and y/z radii."""
    points=[]
    for x,y,z,ry,rz in sections:
        for i in range(sides):
            a=math.tau*(i+.5)/sides
            points.append((x,y+ry*math.cos(a),z+rz*math.sin(a)))
    faces=[tuple(reversed(range(sides)))]
    for j in range(len(sections)-1):
        for i in range(sides):
            k=j*sides+i
            nxt=j*sides+(i+1)%sides
            faces.append((k,nxt,nxt+sides,k+sides))
    faces.append(tuple(range(len(points)-sides,len(points))))
    return custom(name,points,faces,mat,.008)

def rail(name,points,r,mat):
    for a,b in zip(points,points[1:]):
        cyl(name,a,b,r,mat,.003,16)
    for p in points[1:-1]:
        oval(name+' junction',p,(r,r,r),mat)

def rim(name,x,y,z,r,wall,depth,mat):
    # A hollow mechanical ring whose through-hole is visible from the front.
    sides=32
    ring=[]
    for xx,rr in [(x-depth/2,r),(x+depth/2,r),(x+depth/2,r-wall),(x-depth/2,r-wall)]:
        ring.extend((xx,y+rr*math.cos(i*math.tau/sides),z+rr*math.sin(i*math.tau/sides)) for i in range(sides))
    faces=[]
    for j in range(4):
        for i in range(sides):
            k=(i+1)%sides
            faces.append((j*sides+i,j*sides+k,(j+1)%4*sides+k,(j+1)%4*sides+i))
    return custom(name,ring,faces,mat,.004)

def shell(name,x0,x1,ry,rz,mat):
    return loft(name,[(x0,0,0,ry*.76,rz*.75),(x0+.16,0,0,ry,rz),
                      (x1-.13,0,0,ry,rz),(x1,0,0,ry*.83,rz*.80)],mat)

def ribs(x0,count,step,y,z,r,material):
    for i in range(count):
        rim('Machined collar',x0+i*step,y,z,r,.032,.045,material)

def curved_tine(name,path,mat):
    # Section radii narrow towards the hooked fingertip.
    return loft(name,path,mat,10)

def pad(y,z,x=.18,mat=WHITE):
    oval('Knuckle impact tile',(x,y,z),(.17,.101,.125),mat)
    cyl('Pin through joint',(x,y-.092,z-.045),(x,y+.092,z-.045),.047,STEEL,.003,16)

module('RimTechBasic')
# A dorsal knuckle yoke leaves the articulated fingers of the base hand visible.
plate('Standard segmented dorsal guard',[(-.28,.03),(-.23,.27),(.07,.29),(.22,.10),(.13,.02)],0,.38,BLUE)
for y in [-.145,-.048,.048,.145]:
    oval('Separate knuckle protector',(.15,y,.025),(.10,.044,.083),WHITE)

module('MilAgroBasic')
loft('Industrial cuff casting',[(-.34,0,.13,.22,.12),(-.23,0,.12,.29,.18),(-.08,0,.11,.26,.14)],RED)
for sg in [-1,1]:
    rail('Exposed wrist linkage',[(-.23,sg*.22,.11),(.06,sg*.22,.04),(.15,sg*.17,-.03)],.045,STEEL)
    cyl('Lateral knuckle pin',(.04,sg*.20,.04),(.04,sg*.30,.04),.09,IRON,.008,12)

module('NeuropaBasic')
loft('Carpal shell',[(-.40,0,.23,.13,.08),(-.28,0,.23,.24,.13),(-.07,0,.16,.21,.12),(.08,0,.06,.11,.04)],VIOLET,16)
for y in [-.15,0,.15]:
    curved_tine('Splayed ivory knuckle scute',[(-.20,y,.22,.047,.046),(-.04,y*1.15,.14,.06,.054),(.10,y*1.3,.045,.03,.031),(.15,y*1.4,-.02,.006,.008)],BONE)

module('ArmorFist')
shell('Armored wrist',-.46,.21,.39,.34,BLUE)
oval('Heavy gauntlet palm',(.25,0,-.065),(.41,.49,.32),IRON)
for y in [-.34,-.11,.11,.34]:
    pad(y,.15,.49)
    oval('Curled plated digit',(.47,y,-.118),(.235,.13,.19),BLUE)
    oval('Finger return plate',(.27,y,-.265),(.18,.11,.095),WHITE)
oval('Opposing armored thumb',(.12,-.435,-.125),(.24,.16,.18),BLUE)
for y in [-.175,.175]:
    rail('Raised metacarpal spine',[(-.27,y,.22),(.07,y,.31),(.36,y,.235)],.057,WHITE)

module('EnergyBlaster')
shell('Split ceramic emitter housing',-.46,.76,.37,.32,BLUE)
oval('Capacitor body',(.77,0,0),(.50,.23,.235),'Optics')
for sg in [-1,1]:
    loft('Emitter fork',[(.35,sg*.24,.06,.12,.17),(.75,sg*.34,.06,.125,.14),
         (1.33,sg*.24,.06,.105,.095),(1.49,sg*.19,.06,.055,.075)],WHITE)
    oval('Field contact',(1.46,sg*.19,.07),(.08,.065,.06),GLOW)
ribs(.64,4,.102,0,0,.25,IRON)

module('LaserSword')
grip()
for sg in [-1,1]:
    plate('Swept power guard',[(.27,-.08),(.37,-.24),(.69,-.37),(.57,-.10),(.59,.12),(.38,.19)],sg*.077,.09,WHITE)
    cyl('Power conductor',(.32,sg*.09,0),(.66,sg*.08,0),.047,'Optics')
loft('Shaped energy cutting field',[(.54,0,.035,.06,.093),(.78,0,.03,.087,.168),
     (1.74,0,.065,.061,.160),(2.55,0,.17,.038,.12),(3.11,0,.38,.008,.016)],GLOW,6)
for sg in [-1,1]:
    rail('Luminous spine',[(.62,sg*.056,.08),(1.45,sg*.065,.118),(2.30,sg*.04,.18),(2.94,sg*.023,.32)],.018,'Optics')

module('LongMissile')
# A single large external round, carried in a white open launch cradle.
loft('Aft mount',[(-.49,0,.01,.24,.24),(-.34,0,.01,.34,.29),(.36,0,.01,.34,.26),(.52,0,.01,.22,.20)],BLUE)
loft('Single long missile',[(.03,0,.20,.24,.24),(.18,0,.20,.31,.31),(1.52,0,.20,.31,.31),
    (1.83,0,.20,.245,.245),(2.10,0,.20,.116,.116),(2.23,0,.20,.018,.018)],WHITE,32)
for sg in [-1,1]:
    rail('Open launch skid',[(-.28,sg*.26,-.09),(.30,sg*.34,-.13),(1.44,sg*.33,-.13),(1.73,sg*.3,-.08)],.068,IRON)
    plate('Stabilizer',[(.18,.17),(.08,.70),(.40,.59),(.71,.22)],sg*.17,.058,BLUE)
rim('Nose segment band',1.48,0,.2,.323,.023,.065,'Warning')
rim('Rear hold ring',.23,0,.20,.331,.028,.085,STEEL)

module('CarpetBomb')
shell('Broad launch arm',-.47,.68,.48,.33,RED)
for left in [-1,1]:
    for up in [-1,1]:
        y,z=left*.31,up*.21
        loft('Cluster launch cup',[(.23,y*.64,z*.64,.19,.16),(.62,y,z,.217,.20),
             (1.04,y*1.16,z*1.12,.19,.18)],IRON,12)
        rim('Heavy cup rim',1.03,y*1.16,z*1.12,.192,.040,.13,STEEL)
        oval('Seated payload nose',(1.035,y*1.16,z*1.12),(.116,.126,.126),'Warning')
for sg in [-1,1]:
    plate('Receiver side armor',[(-.35,.18),(-.20,.35),(.46,.38),(.75,.18),(.61,-.18),(-.30,-.23)],sg*.43,.11,RED)

module('GattlingGun')
shell('Rotary drive gearbox',-.49,.43,.40,.35,RED)
cyl('Drive drum',(.25,0,0),(.77,0,0),.36,IRON,.016,32)
for i in range(6):
    a=math.tau*i/6;y,z=.211*math.cos(a),.211*math.sin(a)
    cyl('Rotating barrel',(.50,y,z),(1.96,y,z),.087,STEEL,.006,20)
    rim('Bored muzzle',2.00,y,z,.107,.027,.16,IRON)
rim('Barrel group support',.78,0,0,.337,.079,.13,RED)
rim('Forward barrel support',1.58,0,0,.329,.079,.10,IRON)
cyl('Offset feed drum',(.04,-.48,-.08),(.04,.48,-.08),.30,IRON,.025,32)
for sg in [-1,1]:
    cyl('Feed drum cap',(.04,sg*.45,-.08),(.04,sg*.53,-.08),.31,RED,.015,12)

module('HammerHand')
shell('Impact sleeve',-.43,.51,.345,.34,RED)
cyl('Central impact ram',(.26,0,0),(.94,0,0),.22,STEEL,.02)
for y in [-.21,.21]:
    cyl('Twin hydraulic ram',(.32,y,.09),(.92,y,.09),.10,IRON)
loft('Broad flattened hammer',[(.84,0,.02,.36,.32),(.96,0,.02,.58,.50),
      (1.28,0,.02,.64,.52),(1.43,0,.02,.59,.465)],IRON,8)
for y in [-.36,-.12,.12,.36]:
    for z in [-.26,0,.26]:
        cyl('Replaceable impact stud',(1.365,y,z),(1.45,y,z),.103,STEEL,.009,8)
for sg in [-1,1]:
    plate('Hammer cheek',[ (.96,-.29),(1.12,-.36),(1.32,-.28),(1.32,.29),(1.09,.38),(.95,.23)],sg*.48,.17,RED)

module('BladeFist')
shell('Sliding blade carrier',-.44,.45,.355,.245,RED)
for i in [-1,0,1]:
    y=i*.224
    loft('Retractable claw guide',[(-.05,y,.135,.10,.10),(.49,y,.13,.10,.12),(.63,y,.11,.095,.1)],IRON)
    curved_tine('Swept steel claw',[(.58,y,.11,.064,.094),(.97,y*1.09,.125,.06,.091),
               (1.29,y*1.25,.065,.050,.08),(1.59,y*1.31,-.10,.027,.054),(1.71,y*1.31,-.22,.004,.006)],STEEL)
    rim('Blade guide seal',.58,y,.12,.108,.027,.067,'Warning')

module('HomingMissiles')
shell('Organic launch pod',-.49,.74,.43,.37,VIOLET)
for i in range(5):
    angle=math.tau*i/5+math.pi/2
    y,z=.288*math.cos(angle),.288*math.sin(angle)
    loft('Splayed seeker cell',[(.15,y*.68,z*.68,.16,.16),(.61,y,z,.177,.177),
         (1.07,y*1.31,z*1.31,.146,.146)],VIOLET,16)
    rim('Launch socket',1.05,y*1.31,z*1.31,.15,.036,.11,BONE)
    oval('Individual seeker dome',(1.085,y*1.31,z*1.31),(.122,.096,.096),'Optics')
oval('Target designator',(.94,0,0),(.17,.14,.14),GLOW)

module('PlasmaCannon')
loft('Ovoid containment vessel',[(-.55,0,0,.22,.25),(-.30,0,.03,.40,.39),(.21,0,.07,.52,.47),
     (.70,0,.06,.46,.38),(1.08,0,.04,.29,.27)],VIOLET,20)
oval('Exposed plasma chamber',(1.05,0,.03),(.48,.30,.303),GLOW)
for j in range(4):
    a=math.tau*j/4+math.pi/4;y,z=math.cos(a),math.sin(a)
    curved_tine('Containment petal',[(.45,.34*y,.06+.32*z,.13,.13),(.82,.39*y,.06+.39*z,.15,.15),
      (1.28,.38*y,.06+.38*z,.10,.105),(1.60,.24*y,.06+.24*z,.038,.045)],BONE)
rim('Flux aperture',1.39,0,.06,.349,.059,.093,IRON)

module('SniperLaser')
shell('Tapered optical bench',-.47,.52,.285,.245,VIOLET)
loft('Long faceted focusing shroud',[(.38,0,.08,.235,.20),(.92,0,.08,.18,.19),
     (1.92,0,.08,.116,.14),(2.71,0,.08,.10,.118)],IRON,8)
ribs(1.84,6,.119,0,.08,.137,BONE)
rim('Precision optical hood',2.73,0,.08,.174,.031,.17,VIOLET)
oval('Front optic',(2.71,0,.08),(.056,.116,.116),'Optics')
cyl('Parallel rangefinder',(.05,0,.31),(.91,0,.31),.081,BONE,.012,20)
oval('Rangefinder lens',(.91,0,.31),(.040,.069,.069),GLOW)

module('ElectroBlade')
shell('Powered wrist bearing',-.42,.42,.31,.26,VIOLET)
for sg in [-1,1]:
    plate('Wheel support fork',[(.24,-.17),(.36,.19),(.95,.17),(1.13,.07),(1.13,-.09),(.49,-.11)],sg*.17,.086,BONE)
    cyl('Axle cap',(1.05,sg*.18,0),(1.05,sg*.25,0),.135,IRON,.008,20)
    cyl('Bearing indicator',(1.05,sg*.246,0),(1.05,sg*.256,0),.067,'Optics',.003,20)

module('ElectroBladeRotor')
cyl('Axle',(0,-.10,0),(0,.10,0),.147,STEEL)
for i in range(6):
    a=i*math.tau/6
    def polar(angle,rad): return (rad*math.cos(angle),rad*math.sin(angle))
    plate('Curved rotor spoke',[polar(a,.13),polar(a+.16,.34),polar(a+.55,.62),polar(a+.66,.58),polar(a+.42,.31),polar(a+.24,.12)],0,.078,IRON,.009)
for i in range(18):
    a=i*math.tau/18
    plate('Segmented energy saw tooth',[polar(a,.54),polar(a,.73),polar(a+.13,.78),polar(a+.29,.93),
        polar(a+.32,.62),polar(a+.34,.54)],0,.062,GLOW,.005)
    plate('Emitter on rotor rim',[polar(a,.51),polar(a,.59),polar(a+.31,.59),polar(a+.31,.51)],0,.09,VIOLET,.005)

module('ElectroGrip')
oval('Induction palm',(-.08,0,0),(.36,.34,.245),VIOLET)
for j,(y,z) in enumerate([(-.22,.09),(.22,.09),(0,-.19)]):
    curved_tine('Conductive articulated pincer',[(-.13,y*.8,z,.10,.115),(.18,y*1.45,z*1.5,.135,.13),
        (.50,y*1.9,z*1.9,.10,.11),(.83,y*1.87,z*1.78,.066,.077),(1.01,y*1.46,z*1.39,.021,.029)],BONE)
    oval('Electric contact',(.95,y*1.53,z*1.48),(.106,.07,.073),GLOW)
    rail('Insulated power lead',[(-.31,y*.76,z*1.43),(.13,y*1.50,z*1.7),(.45,y*1.86,z*2.07)],.027,'Optics')
oval('Palm discharge node',(.28,0,0),(.13,.16,.14),'Optics')

module('PowerFist')
oval('Powered glove',(.13,0,0),(.55,.43,.30),VIOLET)
for y in [-.30,-.10,.10,.30]:
    oval('Powered knuckle',(.48,y,.05),(.23,.122,.18),BONE)
    oval('Wrapped finger',(.42,y,-.13),(.188,.109,.15),VIOLET)
    rail('Glove conduit',[(-.31,y*.7,.15),(-.02,y*.93,.291),(.30,y,.234),(.53,y,.18)],.032,GLOW)
oval('Glove thumb',(.10,-.389,-.09),(.25,.15,.19),BONE)
oval('Dorsal power cell',(-.22,0,.275),(.25,.23,.097),'Optics')
export('FactionArmCatalog')
