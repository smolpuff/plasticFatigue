"""Dedicated physically-scaled PBR finishes for new models only. Old sample intact."""
from pathlib import Path
import unreal as u
R=Path(u.Paths.project_dir()).resolve()
L=u.MaterialEditingLibrary;EA=u.EditorAssetLibrary;A=u.AssetToolsHelpers.get_asset_tools()
DEST='/Game/Combots/Materials';EA.make_directory(DEST)
def E(m,c):return L.create_material_expression(m,c)
def C(m,v):n=E(m,u.MaterialExpressionConstant);n.set_editor_property('r',v);return n
def V(m,v):n=E(m,u.MaterialExpressionConstant3Vector);n.set_editor_property('constant',u.LinearColor(*v,1));return n
def link(a,o,b,i):assert L.connect_material_expressions(a,o,b,i)
def op(m,c,a,b):n=E(m,c);link(a,'',n,'A');link(b,'',n,'B');return n
def prop(m,n,p,out=''):assert L.connect_material_property(n,out,p)
normal=u.load_asset('/Game/VisualProof/Environment/rusty_metal_02_nor_dx_1k')
rough=u.load_asset('/Game/VisualProof/Environment/rusty_metal_02_rough_1k')
micro=u.load_asset('/Game/VisualProof/Materials/Microfinish');assert normal and rough and micro
photo_path=DEST+'/rusty_metal_02_diff_1k'
if not EA.does_asset_exist(photo_path):
 task=u.AssetImportTask();task.filename=str(R/'Art/ReferenceTextures/Surfaces/rusty_metal_02_diff_1k.png');task.destination_path=DEST;task.automated=True;task.save=True;A.import_asset_tasks([task])
photo=u.load_asset(photo_path);assert photo
for name,col,metal,r in [('Paint_Blue',(.10,.19,.29),.42,.34),('Paint_White',(.64,.69,.70),.32,.39),('Gunmetal',(.055,.069,.074),.86,.32),('Steel',(.30,.34,.36),.95,.27),('Rubber',(.015,.022,.024),.02,.66),('Warning',(.52,.37,.13),.55,.32),('Optics',(.05,.30,.26),.35,.20),('Bone',(.59,.56,.40),.05,.45)]:
 path=DEST+'/'+name;m=u.load_asset(path) if EA.does_asset_exist(path) else A.create_asset(name,DEST,u.Material,u.MaterialFactoryNew())
 L.delete_all_material_expressions(m);m.set_editor_property('used_with_instanced_static_meshes',True);m.set_editor_property('used_with_nanite',True)
 uv=E(m,u.MaterialExpressionTextureCoordinate);uv.set_editor_property('u_tiling',2.);uv.set_editor_property('v_tiling',2.)
 samples=[]
 for tex,kind in [(normal,u.MaterialSamplerType.SAMPLERTYPE_NORMAL),(rough,u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),(micro,u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR),(photo,u.MaterialSamplerType.SAMPLERTYPE_COLOR)]:
  t=E(m,u.MaterialExpressionTextureSample);t.set_editor_property('texture',tex);t.set_editor_property('sampler_type',kind);link(uv,'',t,'UVs');samples.append(t)
 def channel(node,c='R'):
  mask=E(m,u.MaterialExpressionComponentMask);mask.set_editor_property('r',c=='R');mask.set_editor_property('g',c=='G');mask.set_editor_property('b',c=='B');mask.set_editor_property('a',c=='A');link(node,'',mask,'');return mask
 grain=channel(samples[2]);roughness=channel(samples[1]);vert=E(m,u.MaterialExpressionVertexColor);edge=channel(vert)
 base=E(m,u.MaterialExpressionVectorParameter);base.set_editor_property('parameter_name','PaintColor');base.set_editor_property('default_value',u.LinearColor(*col,1))
 # Matching photographic albedo/normal/roughness, neutralized before tinting.
 # Preserve faction paint rather than apply a rusty photograph as its color.
 lum=E(m,u.MaterialExpressionDotProduct);link(samples[3],'RGB',lum,'A');link(V(m,(.2126,.7152,.0722)),'',lum,'B')
 variation=op(m,u.MaterialExpressionAdd,C(m,.62),op(m,u.MaterialExpressionMultiply,lum,C(m,.55)))
 painted=op(m,u.MaterialExpressionMultiply,base,variation)
 wear_strength=E(m,u.MaterialExpressionScalarParameter);wear_strength.set_editor_property('parameter_name','EdgeWear');wear_strength.set_editor_property('default_value',.55 if name.startswith('Paint') else .10)
 wear=op(m,u.MaterialExpressionMultiply,edge,wear_strength)
 exposed=op(m,u.MaterialExpressionAdd,V(m,(.10,.115,.12)),op(m,u.MaterialExpressionMultiply,lum,C(m,.48)))
 lerp=E(m,u.MaterialExpressionLinearInterpolate);link(painted,'',lerp,'A');link(exposed,'',lerp,'B');link(wear,'',lerp,'Alpha');prop(m,lerp,u.MaterialProperty.MP_BASE_COLOR)
 metallic=E(m,u.MaterialExpressionScalarParameter);metallic.set_editor_property('parameter_name','SurfaceMetallic');metallic.set_editor_property('default_value',metal);prop(m,metallic,u.MaterialProperty.MP_METALLIC)
 base_rough=E(m,u.MaterialExpressionScalarParameter);base_rough.set_editor_property('parameter_name','SurfaceRoughness');base_rough.set_editor_property('default_value',r)
 prop(m,op(m,u.MaterialExpressionAdd,base_rough,op(m,u.MaterialExpressionMultiply,roughness,C(m,.17))),u.MaterialProperty.MP_ROUGHNESS)
 norm=E(m,u.MaterialExpressionLinearInterpolate);link(V(m,(0,0,1)),'',norm,'A');link(samples[0],'RGB',norm,'B');link(C(m,.60 if name in ['Steel','Gunmetal'] else .38),'',norm,'Alpha');prop(m,norm,u.MaterialProperty.MP_NORMAL)
 if name=='Optics':prop(m,op(m,u.MaterialExpressionMultiply,base,C(m,1.8)),u.MaterialProperty.MP_EMISSIVE_COLOR)
 L.recompile_material(m);EA.save_loaded_asset(m)
path=DEST+'/Shield';m=u.load_asset(path) if EA.does_asset_exist(path) else A.create_asset('Shield',DEST,u.Material,u.MaterialFactoryNew())
L.delete_all_material_expressions(m);m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT);m.set_editor_property('two_sided',True)
f=E(m,u.MaterialExpressionFresnel);f.set_editor_property('exponent',3.);f.set_editor_property('base_reflect_fraction',.08)
prop(m,V(m,(.13,.025,.42)),u.MaterialProperty.MP_BASE_COLOR)
prop(m,op(m,u.MaterialExpressionMultiply,V(m,(.30,.06,.9)),op(m,u.MaterialExpressionAdd,C(m,.15),f)),u.MaterialProperty.MP_EMISSIVE_COLOR)
prop(m,op(m,u.MaterialExpressionAdd,C(m,.07),op(m,u.MaterialExpressionMultiply,f,C(m,.38))),u.MaterialProperty.MP_OPACITY)
L.recompile_material(m);EA.save_loaded_asset(m)
u.log('PF_COMBOT_FINISHES_PASS')
