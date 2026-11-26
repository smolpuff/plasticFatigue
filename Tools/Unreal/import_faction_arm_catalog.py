"""Import authored faction-specific arm modules, preserving the original four assets."""
import sys
from pathlib import Path
import unreal as u

scripts = Path(u.Paths.project_dir()).resolve() / 'Tools/Unreal'
sys.path.insert(0, str(scripts))
from import_arm_equipment import import_set

dest='/Game/Combots/ArmEquipment/Materials'
library=u.EditorAssetLibrary
library.make_directory(dest)
assets=u.AssetToolsHelpers.get_asset_tools()
materials=u.MaterialEditingLibrary
for name,parent,color,metallic,roughness in [
    ('MilAgroPaint','Paint_Blue',(.40,.045,.02),.42,.40),
    ('NeuropaShell','Paint_Blue',(.24,.105,.22),.14,.40),
    ('FieldLight','Optics',(.07,.66,.90),.18,.20),
]:
    path=dest+'/'+name
    inst=(u.load_asset(path) if library.does_asset_exist(path) else
          assets.create_asset(name,dest,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew()))
    materials.set_material_instance_parent(inst,u.load_asset('/Game/Combots/Materials/'+parent))
    materials.set_material_instance_vector_parameter_value(inst,'PaintColor',u.LinearColor(*color,1))
    for parameter,value in [('EdgeWear',.12),('SurfaceMetallic',metallic),('SurfaceRoughness',roughness)]:
        materials.set_material_instance_scalar_parameter_value(inst,parameter,value)
    materials.update_material_instance(inst)
    library.save_loaded_asset(inst)
import_set('FactionArmCatalog','faction-arm-catalog-import.json')
