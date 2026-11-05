"""New projectile geometry; leaves all mech geometry untouched."""
from pathlib import Path
import bpy,math
from mathutils import Matrix
R=Path(__file__).resolve().parents[2];bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
materials=[]
for n,c in [('Paint_White',(.7,.72,.75,1)),('Gunmetal',(.035,.045,.055,1)),('Warning',(.8,.14,.015,1))]:
 m=bpy.data.materials.new(n);m.diffuse_color=c;materials.append(m)
def mat(obj,i):obj.data.materials.append(materials[i]);return obj
def cylinder(name,x,length,radius,i):
 bpy.ops.mesh.primitive_cylinder_add(vertices=32,radius=radius,depth=length,location=(x,0,0),rotation=(0,math.pi/2,0));o=bpy.context.object;o.name=name;mat(o,i)
 bevel=o.modifiers.new('Machined edges','BEVEL');bevel.width=.008;bevel.segments=2;bpy.ops.object.modifier_apply(modifier=bevel.name)
 for p in o.data.polygons:p.use_smooth=True
cylinder('Missile fuselage',0,.8,.085,0)
cylinder('Rear propulsion',-.44,.12,.095,1)
cylinder('Identification band',.18,.07,.088,2)
bpy.ops.mesh.primitive_cone_add(vertices=32,radius1=.085,radius2=.006,depth=.28,location=(.54,0,0),rotation=(0,math.pi/2,0));mat(bpy.context.object,1)
for a in range(0,360,90):
 v=[(-.42,.07,-.012),(-.42,.23,-.012),(-.15,.07,-.012),(-.42,.07,.012),(-.42,.23,.012),(-.15,.07,.012)]
 M=Matrix.Rotation(math.radians(a),4,'X');v=[M@__import__('mathutils').Vector(p) for p in v]
 mesh=bpy.data.meshes.new('Stabilizer');mesh.from_pydata(v,[],[(0,1,2),(3,5,4),(0,3,4,1),(1,4,5,2),(2,5,3,0)]);o=bpy.data.objects.new('Stabilizer',mesh);bpy.context.collection.objects.link(o);mat(o,1)
bpy.ops.object.select_all(action='SELECT');bpy.context.view_layer.objects.active=bpy.context.selected_objects[0];bpy.ops.object.join();o=bpy.context.object
bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
o.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))))
import bmesh
bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free()
bpy.ops.export_scene.fbx(filepath=str(R/'Art'/'Generated'/'CombatRocket.fbx'),use_selection=True,object_types={'MESH'},global_scale=1,apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,use_triangles=True,bake_anim=False)
