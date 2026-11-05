"""Read project-authored FBX only; diagnostic for interchange axes and units."""
import bpy
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for name in ['Torso','Arm_L']:
    bpy.ops.import_scene.fbx(filepath=str(ROOT/'Art'/'Generated'/(name+'.fbx')))
for o in bpy.context.scene.objects:
    if o.type=='MESH':
        print('PF_FBX_INSPECTION '+json.dumps({'name':o.name,'matrix':list(map(list,o.matrix_world)),
            'local_min':[min(v.co[i] for v in o.data.vertices) for i in range(3)],
            'local_max':[max(v.co[i] for v in o.data.vertices) for i in range(3)],
            'world_min':[min((o.matrix_world@v.co)[i] for v in o.data.vertices) for i in range(3)],
            'world_max':[max((o.matrix_world@v.co)[i] for v in o.data.vertices) for i in range(3)]}))
