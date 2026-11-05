"""Read installed engine fluid material controls; do not modify engine assets."""
from pathlib import Path
import json,unreal as u
L=u.MaterialEditingLibrary;rows=[]
for name in ['MI_HeterogeneousVolumes_GasExplosionCine','MI_HeterogeneousVolumes_Basic','MI_3DGas_Base','MI_RayMarch_Fire_Ramps','M_RayMarch_Fire_Inst']:
 m=u.load_asset('/NiagaraFluids/Materials/Grid3D/Instances/'+name)
 if not m:continue
 rows.append({'path':m.get_path_name(),'scalar':{str(n):L.get_material_instance_scalar_parameter_value(m,n) for n in L.get_scalar_parameter_names(m)},'vector':{str(n):str(L.get_material_instance_vector_parameter_value(m,n)) for n in L.get_vector_parameter_names(m)}})
(Path(u.Paths.project_dir())/'Evidence/fluid-material-controls.json').write_text(json.dumps(rows,indent=2))
u.log('PF_FLUID_CONTROLS '+str(len(rows)))
