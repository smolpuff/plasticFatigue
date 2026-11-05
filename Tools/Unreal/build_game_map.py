"""Create the actual game's development level without editing the proof level."""
import unreal as u
ea=u.EditorAssetLibrary
target='/Game/Maps/DevelopmentMatch'
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
exists=ea.does_asset_exist(target)
assert levels.load_level(target if exists else '/Game/VisualProof/EnvironmentCandidate')
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('default_game_mode',u.load_class(None,'/Script/PlasticFatigue.GameMatchMode'))
if exists:assert levels.save_current_level()
else:
    ea.make_directory('/Game/Maps')
    # Use the editor's supported Save Map path. Duplicating a UWorld through
    # EditorAssetLibrary leaves a standalone world and trips UE leak checks.
    assert u.EditorLoadingAndSavingUtils.save_map(world,target)
u.log('PF_GAME_MAP_PASS')
