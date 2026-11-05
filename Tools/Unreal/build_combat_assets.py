"""Author engine-rendered flipbook blast/smoke materials and project-owned sounds."""
from pathlib import Path
import unreal as u
R=Path(u.Paths.project_dir()).resolve();L=u.MaterialEditingLibrary;A=u.AssetToolsHelpers.get_asset_tools()
def connect(*args):
 assert L.connect_material_expressions(*args), str(args[-1])
def expr(m,c): return L.create_material_expression(m,c)
def const(m,v):
 e=expr(m,u.MaterialExpressionConstant);e.set_editor_property('r',v);return e
def op(m,c,a,b,ai='A',bi='B'):
 e=expr(m,c);connect(a,'',e,ai);connect(b,'',e,bi);return e
def make(name,fire):
 path='/Game/VisualProof/Materials/'+name
 m=u.load_asset(path) or A.create_asset(name,'/Game/VisualProof/Materials',u.Material,u.MaterialFactoryNew())
 L.delete_all_material_expressions(m)
 m.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE if fire else u.BlendMode.BLEND_TRANSLUCENT)
 m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
 m.set_editor_property('two_sided',True)
 m.set_editor_property('used_with_instanced_static_meshes',True)
 age=expr(m,u.MaterialExpressionPerInstanceCustomData);age.set_editor_property('data_index',0)
 uv=expr(m,u.MaterialExpressionTextureCoordinate)
 frame=op(m,u.MaterialExpressionMultiply,age,const(m,63))
 floor=expr(m,u.MaterialExpressionFloor);connect(frame,'',floor,'')
 # Atlas tile X=frame%8, Y=floor(frame/8).
 x=op(m,u.MaterialExpressionFmod,floor,const(m,8))
 ydiv=op(m,u.MaterialExpressionDivide,floor,const(m,8))
 y=expr(m,u.MaterialExpressionFloor);connect(ydiv,'',y,'')
 pair=op(m,u.MaterialExpressionAppendVector,x,y)
 coord=op(m,u.MaterialExpressionDivide,op(m,u.MaterialExpressionAdd,uv,pair),const(m,8))
 tex=expr(m,u.MaterialExpressionTextureSample)
 tex.set_editor_property('texture',u.load_asset('/Engine/Tutorial/SubEditors/TutorialAssets/T_SmokeSubUV_8X8'))
 connect(coord,'',tex,'UVs')
 mask=expr(m,u.MaterialExpressionComponentMask);mask.set_editor_property('r',True);mask.set_editor_property('g',False);mask.set_editor_property('b',False);mask.set_editor_property('a',False);connect(tex,'A',mask,'')
 fade=expr(m,u.MaterialExpressionOneMinus);connect(age,'',fade,'')
 alpha=op(m,u.MaterialExpressionMultiply,mask,fade)
 color=expr(m,u.MaterialExpressionVectorParameter);color.set_editor_property('parameter_name','BlastColor');color.set_editor_property('default_value',u.LinearColor(40000,7000,400,1) if fire else u.LinearColor(.075,.08,.085,1))
 emission=op(m,u.MaterialExpressionMultiply,color,alpha) if fire else color
 L.connect_material_property(emission,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
 L.connect_material_property(op(m,u.MaterialExpressionMultiply,alpha,const(m,.7 if fire else .42)),'',u.MaterialProperty.MP_OPACITY)
 L.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m)
make('BattleFire',True);make('BattleSmoke',False)
for name in ['Weapon','Impact']:
 t=u.AssetImportTask();t.set_editor_property('filename',str(R/'Art'/'Generated'/(name+'.wav')));t.set_editor_property('destination_path','/Game/VisualProof/Audio');t.set_editor_property('automated',True);t.set_editor_property('replace_existing',True);t.set_editor_property('save',True);A.import_asset_tasks([t])


for name in ['Spark','Paint_White','Gunmetal','Warning']:
 m=u.load_asset('/Game/VisualProof/Materials/'+name)
 m.set_editor_property('used_with_instanced_static_meshes',True)
 L.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m)

u.log('PF_BATTLE_ASSETS_PASS')

m=u.load_asset('/Game/VisualProof/Materials/Spark');L.delete_all_material_expressions(m)
e=expr(m,u.MaterialExpressionVectorParameter);e.set_editor_property('parameter_name','SparkColor');e.set_editor_property('default_value',u.LinearColor(50000,12000,800,1))
assert L.connect_material_property(e,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(m);u.EditorAssetLibrary.save_loaded_asset(m)
u.log('PF_BATTLE_ASSETS_PASS')
