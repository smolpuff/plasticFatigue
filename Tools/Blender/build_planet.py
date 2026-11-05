import bpy
from pathlib import Path
root=Path(__file__).resolve().parents[2]
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.ops.mesh.primitive_uv_sphere_add(segments=256,ring_count=128,radius=.5)
obj=bpy.context.object;obj.name='OrbitalPlanet'
for p in obj.data.polygons:p.use_smooth=True
bpy.ops.export_scene.fbx(filepath=str(root/'Art/Generated/OrbitalPlanet.fbx'),use_selection=True,apply_unit_scale=False,global_scale=100,axis_forward='-Z',axis_up='Y',bake_anim=False)
