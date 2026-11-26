"""Build the four original named equipment attachments."""
import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from combot_equipment_mesh import start, grip, custom, cyl, collar, plate, bolt, export

start('Katana',-5)
grip()
# Distinct spine, shinogi ridge and bevel. The swept tip closes with its own faces.
sections=[(.48,.02,-.15,.055),(.7,.025,-.17,.052),(1.54,.082,-.14,.046),
          (2.22,.18,-.055,.039),(2.73,.29,.07,.030),(3.04,.39,.21,.018)]
rings=[]
for x,back,edge,t in sections:
    ridge=edge+(back-edge)*.65
    rings.extend([(x,-t*.60,back),(x,-t,ridge),(x,0,edge),(x,t,ridge),(x,t*.60,back)])
faces=[tuple(range(5))]
for j in range(len(sections)-1):
    for i in range(5):
        faces.append((j*5+i,j*5+(i+1)%5,(j+1)*5+(i+1)%5,(j+1)*5+i))
tip=len(rings)
rings.append((3.35,0,.505))
for i in range(5):
    faces.append((tip-5+i,tip-5+(i+1)%5,tip))
custom('Curved forged blade',rings,faces,'Steel')
for sign in [-1,1]:
    for i in range(1,len(sections)-1):
        x,z,_,t=sections[i]
        xx,zz,_,tt=sections[i+1]
        cyl('Recessed spine inlay',(x,sign*t*.9,z-.035),(xx,sign*tt*.9,zz-.035),.009,'Gunmetal',.001,12)
cyl('Oval disc guard',(.38,0,0),(.46,0,0),.285,'Gunmetal',.015,48)
for i in range(8):
    a=i*math.tau/8
    y,z=.21*math.cos(a),.21*math.sin(a)
    cyl('Guard inset',(.459,y,z),(.47,y,z),.027,'Warning',.002,12)
collar(.495,.126,.12,'Warning')

start('Axe',-2.5)
grip()
cyl('Armored haft',(.42,0,0),(2.04,0,.06),.12,'Gunmetal',.012,12)
for i in range(5):
    x=.62+i*.22
    cyl('Haft reinforcing band',(x,0,.02),(x+.065,0,.02),.13,'Steel',.006,12)
plate('Drop forged crescent',[(1.66,.08),(1.71,.38),(1.50,.63),(1.21,.78),
      (1.71,.86),(2.18,.78),(2.56,.53),(2.80,.20),(2.67,.30),
      (2.39,.31),(2.21,.15),(2.12,-.14),(1.89,-.18)],0,.18,'Steel',.025)
for sg in [-1,1]:
    plate('Raised cheek and socket',[(1.69,.04),(1.73,.37),(1.63,.56),(1.88,.64),
        (2.14,.58),(2.41,.42),(2.19,.34),(2.05,.14),(1.94,-.10)],sg*.102,.054,'Paint_Blue')
    for x,z in [(1.83,.13),(1.86,.44),(2.12,.44)]:
        cyl('Cheek retaining stud',(x,sg*.12,z),(x,sg*.151,z),.045,'Gunmetal',.004,6)
plate('Counterweight pick',[(1.76,-.05),(1.84,-.41),(2.12,-.78),(2.08,-.36),(2.17,-.06)],0,.16,'Gunmetal')
plate('Hardened pick cap',[(1.96,-.54),(2.12,-.78),(2.085,-.52),(2.045,-.39)],0,.172,'Steel',.009)

def shield_mount():
    for x in [-.23,.23]:
        cyl('Articulated knuckle pin',(x,.10,0),(x,.42,0),.144,'Steel')
        cyl('Isolating boot',(x,.15,0),(x,.33,0),.17,'Rubber')
        cyl('Arm attachment pad',(x,0,0),(x,.10,0),.19,'Gunmetal')
        for sign in [-1,1]:
            cyl('Triangular load brace',(x,.36,0),(x*1.7,.49,sign*.43),.075,'Gunmetal')

start('KShield',.5)
shield_mount()
# Shield outline sits beside the arm. The outer plates form a split center ridge.
outline=[(-.77,.77),(-.51,1.17),(.46,1.17),(.78,.86),(.71,-.41),(.40,-.94),(.03,-1.21),(-.54,-.91),(-.74,-.45)]
plate('Forged shield rim',outline,.49,.16,'Steel',.045)
plate('Shock absorbing perimeter gasket',[(x*.965,z*.966) for x,z in outline],.585,.07,'Rubber')
for sign in [-1,1]:
    plate('Ceramic outer wing',[(sign*x,z) for x,z in [(.04,1.07),(.46,1.07),(.68,.80),
        (.61,-.40),(.34,-.82),(.04,-1.05)]],.641,.13,'Paint_Blue',.04)
    plate('Raised shoulder cap',[(sign*x,z) for x,z in [(.045,.99),(.43,.99),(.59,.77),
        (.56,.60),(.045,.76)]],.724,.055,'Paint_White')
    for z in [.49,.32,.15]:
        plate('Slanted cooling recess',[(sign*.29,z),(sign*.56,z-.08),(sign*.56,z-.12),(sign*.29,z-.04)],.709,.025,'Gunmetal',.005)
    for x,z in [(.52,.86),(.55,-.34),(.31,-.68)]:
        bolt(sign*x,.71,z)
plate('Central impact ridge',[(-.075,1.07),(.075,1.07),(.096,-.57),(0,-1.11),(-.096,-.57)],.76,.12,'Gunmetal')
for z in [.04,-.11,-.26]:
    plate('Impact ridge marker',[(-.067,z),(.066,z),(.066,z-.045),(-.067,z-.045)],.83,.022,'Warning',.004)

start('EnergyShield',3.5)
shield_mount()
plate('Reactor backbone',[(-.29,.68),(-.17,.84),(.20,.84),(.30,.68),(.27,-.55),(0,-.80),(-.27,-.55)],.51,.25,'Gunmetal',.045)
for i in range(7):
    z=-.39+i*.12
    cyl('Exposed reactor coil',(0,.61,z),(0,.78,z),.123,'Optics',.008)
    for sg in [-1,1]:
        cyl('Cooling manifold',(sg*.14,.52,z),(sg*.24,.59,z),.043,'Steel')
for sign in [-1,1]:
    for up in [-1,1]:
        x,z=sign*.68,up*.78
        cyl('Projector strut',(sign*.16,.51,up*.35),(x,.53,z),.095,'Paint_Blue',.016,8)
        cyl('Lens collar',(x,.47,z),(x,.71,z),.17,'Gunmetal',.012,12)
        cyl('Emitter element',(x,.71,z),(x,.75,z),.125,'Optics',.008,24)
# Tightly spaced curved hex cells leave fine seams so a real silhouette remains
# legible on light or dark terrain. Each cell is a separate editable element.
radius=.208
for row in range(-4,5):
    for col in range(-3,4):
        x=radius*math.sqrt(3)*(col+(row%2)*.5)
        z=row*1.5*radius
        if (x/.96)**2+(z/1.40)**2>1: continue
        vertices=[]
        for i in range(6):
            a=i*math.tau/6+math.pi/6
            px=x+.975*radius*math.cos(a)
            pz=z+.975*radius*math.sin(a)
            vertices.append((px,1.04-.16*px**2-.075*pz**2,pz))
        custom('Hex field cell',vertices,[tuple(reversed(range(6)))],'Shield')

export('ArmEquipment')
