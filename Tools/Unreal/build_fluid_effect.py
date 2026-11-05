import unreal as u
path='/Game/VisualProof/Effects/HeavyExplosion'
system=u.load_asset(path) or u.EditorAssetLibrary.duplicate_asset('/NiagaraFluids/Templates/Gas/3D/Systems/Grid3D_Gas_Explosion',path)
assert isinstance(system,u.NiagaraSystem),system
u.EditorAssetLibrary.save_loaded_asset(system)
u.log('PF_FLUID_TEMPLATE_PASS')
