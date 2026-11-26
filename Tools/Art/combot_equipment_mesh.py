"""Editable Combot arm equipment, in metres about hand/forearm sockets."""
import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
materials = {}
for name, color, metal, rough in [
    ('Steel', (.43,.50,.53), .91,.28), ('Gunmetal', (.075,.097,.105), .84,.33),
    ('Paint_Blue', (.10,.22,.34), .42,.38), ('Paint_White', (.66,.71,.73), .32,.42),
    ('Warning', (.80,.43,.10), .34,.42), ('Rubber', (.018,.023,.025), .02,.73),
    ('MilAgroPaint', (.40,.045,.02), .42,.40), ('NeuropaShell', (.24,.105,.22), .14,.40),
    ('Bone', (.59,.56,.40), .05,.45), ('FieldLight', (.07,.66,.9), .18,.20),
    ('Optics', (.025,.36,.32), .35,.23), ('Shield', (.22,.055,.58), .10,.21),
]:
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, .26 if name == 'Shield' else 1)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    for prop, val in [('Base Color', (*color,1)),('Metallic', metal),('Roughness',rough)]:
        bsdf.inputs[prop].default_value = val
    if name == 'Shield':
        bsdf.inputs['Alpha'].default_value = .26
        bsdf.inputs['Emission Color'].default_value = (*color,1)
        bsdf.inputs['Emission Strength'].default_value = .55
    materials[name] = mat

kits = {}
def start(name, display_y):
    global collection, offset
    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    offset = Vector((0,display_y,0))
    kits[name] = (collection, offset)

def finish(obj, name, material, bevel=0):
    obj.name = name
    for previous in list(obj.users_collection):
        previous.objects.unlink(obj)
    collection.objects.link(obj)
    obj.location += offset
    obj.data.materials.append(materials[material])
    if bevel:
        mod = obj.modifiers.new('Machined edge radius','BEVEL')
        mod.width = bevel
        mod.segments = 3
        normals = obj.modifiers.new('Face-weighted normals','WEIGHTED_NORMAL')
        normals.keep_sharp = True
    return obj

def cyl(name, a, b, radius, material, bevel=.005, sides=40):
    a,b = Vector(a),Vector(b)
    bpy.ops.mesh.primitive_cylinder_add(vertices=sides, radius=radius, depth=(b-a).length, location=(a+b)/2)
    obj=bpy.context.object
    obj.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler()
    for face in obj.data.polygons:
        face.use_smooth=len(face.vertices)==4
    return finish(obj,name,material,bevel)

def custom(name, vertices, faces, material, bevel=0):
    data=bpy.data.meshes.new(name)
    data.from_pydata(vertices,[],faces)
    data.update()
    obj=bpy.data.objects.new(name,data)
    return finish(obj,name,material,bevel)

def plate(name, outline, y, depth, material, bevel=.018):
    n=len(outline)
    points=[(x,face,z) for face in (y-depth/2,y+depth/2) for x,z in outline]
    faces=[tuple(range(n)),tuple(reversed(range(n,2*n)))]
    faces.extend((j,(j+1)%n,(j+1)%n+n,j+n) for j in range(n))
    return custom(name,points,faces,material,bevel)

def bolt(x,y,z):
    cyl('Countersunk washer',(x,y-.008,z),(x,y+.008,z),.042,'Gunmetal')
    cyl('Hexagonal fastener',(x,y,z),(x,y+.021,z),.028,'Steel',.002,6)

def collar(x, r, w, material):
    cyl('Grip ferrule',(x-w/2,0,0),(x+w/2,0,0),r,material)

def grip():
    cyl('Shock isolated grip',(-.58,0,0),(.42,0,0),.087,'Rubber')
    for i in range(13):
        collar(-.50+i*.061,.095,.021,'Gunmetal')
    collar(-.55,.125,.09,'Steel')
    collar(.38,.12,.12,'Steel')
    for i in range(3):
        collar(-.58+i*.028,.127,.010,'Warning')


def export(source_name):
    OUT=ROOT/'Art/Generated'/source_name
    OUT.mkdir(parents=True,exist_ok=True)
    # UV coordinates in metres with the production four-repeat-per-metre convention.
    deps=bpy.context.evaluated_depsgraph_get()
    for group, translation in kits.values():
        for obj in group.objects:
            data=obj.data
            for uv in list(data.uv_layers): data.uv_layers.remove(uv)
            uv=data.uv_layers.new(name='PhysicalSurfaceUV')
            for face in data.polygons:
                normal=obj.rotation_euler.to_matrix()@face.normal
                axis=max(range(3),key=lambda i:abs(normal[i]))
                a,b=[i for i in range(3) if i!=axis]
                for idx in face.loop_indices:
                    point=obj.matrix_world@data.vertices[data.loops[idx].vertex_index].co-translation
                    uv.data[idx].uv=(4*point[a],4*point[b])
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Art/Source'/(source_name+'.blend')))
    manifest={'license':'Project-authored geometry; uses existing project finishes','units':'cm','parts':[]}
    for name,(group, translation) in kits.items():
        bpy.ops.object.select_all(action='DESELECT')
        objects=list(group.objects)
        for obj in objects:
            bpy.context.view_layer.objects.active=obj
            for mod in list(obj.modifiers): bpy.ops.object.modifier_apply(modifier=mod.name)
            obj.select_set(True)
        bpy.context.view_layer.objects.active=objects[0]
        bpy.ops.object.join()
        obj=bpy.context.object
        scene.cursor.location=translation
        bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
        obj.location=(0,0,0)
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
        bpy.context.view_layer.update()
        bounds=[[fun(v[i] for v in obj.bound_box)*100 for i in range(3)] for fun in [min,max]]
        obj.name=name
        obj.data.transform(Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1))))
        bm=bmesh.new();bm.from_mesh(obj.data)
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        bm.to_mesh(obj.data);bm.free()
        bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},
            apply_unit_scale=False,axis_forward='X',axis_up='Z',bake_space_transform=True,
            use_mesh_modifiers=True,mesh_smooth_type='FACE',use_tspace=True,use_triangles=True,bake_anim=False,path_mode='STRIP')
        manifest['parts'].append(dict(name=name,expected_bounds_cm=bounds,
            triangles=sum(len(face.vertices)-2 for face in obj.data.polygons)))
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2))
    print('PF_ARM_EQUIPMENT_EXPORTED',flush=True)
