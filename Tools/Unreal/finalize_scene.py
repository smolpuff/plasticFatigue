from pathlib import Path
import runpy,unreal as u
r=Path(u.Paths.project_dir()).resolve()
for name in ['build_combat_assets.py','import_projectile.py','refine_environment.py','finish_materials.py','import_scene_props.py','fix_imported_materials.py','build_fluid_effect.py','build_yard_scene.py','import_alley.py','finalize_runtime_rendering.py']:
 runpy.run_path(str(r/'Tools'/'Unreal'/name),run_name='__main__')
u.log('PF_FINALIZE_SCENE_PASS')
