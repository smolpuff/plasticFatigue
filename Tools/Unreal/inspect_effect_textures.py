import unreal as u
from pathlib import Path
r=Path(u.Paths.project_dir()).resolve()
for n in ['T_SmokeSubUV_8X8','T_SmokeSubUV_8X8_SubUV','T_soft_smoke']:
 a=u.load_asset('/Engine/Tutorial/SubEditors/TutorialAssets/'+n)
 if not isinstance(a,u.Texture2D):continue
 t=u.AssetExportTask();t.object=a;t.filename=str(r/'Evidence'/(n+'.png'));t.automated=True;t.prompt=False;t.replace_identical=True;t.exporter=u.TextureExporterPNG();u.Exporter.run_asset_export_task(t)
 u.log('PF_TEX_EXPORT '+n)
