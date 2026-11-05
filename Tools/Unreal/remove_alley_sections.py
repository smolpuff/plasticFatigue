"""Keep standalone large buildings and gameplay; remove street/facade clutter."""
import json
from pathlib import Path
import unreal as u

root = Path(u.Paths.project_dir()).resolve()
folder = '/Game/Environment/Buildings'
ea = u.EditorAssetLibrary
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level('/Game/Maps/DevelopmentMatch')
source = json.loads((root/'Evidence/Tests/building-restoration.json').read_text())
keep = set()
remove = set()
for row in source['placed_buildings_and_facade_sections']:
    name = row['mesh'].rsplit('/', 1)[-1]
    # Only these five complete background towers are the huge buildings.
    # The misleadingly named worldspace_building meshes are the alley walls.
    big = name.startswith('Building_BG_building_')
    (keep if big else remove).add(row['mesh'])
removed_actors = []
kept_actors = []
for actor in actors.get_all_level_actors():
    if not isinstance(actor, u.StaticMeshActor):
        continue
    mesh = actor.static_mesh_component.static_mesh
    package = mesh.get_path_name().split('.')[0] if mesh else ''
    if package in remove or actor.get_actor_label().startswith('ALLEY_'):
        removed_actors.append(actor.get_actor_label())
        assert actors.destroy_actor(actor)
    elif package in keep:
        actor.set_actor_label(mesh.get_name())
        actor.set_folder_path('Environment/LargeBuildings')
        kept_actors.append(package)
assert len(set(kept_actors)) == len(keep), 'Standalone buildings must remain placed'
assert levels.save_current_level()

registry = u.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
options = u.AssetRegistryDependencyOptions(include_soft_package_references=True,
    include_hard_package_references=True, include_searchable_names=False,
    include_soft_management_references=False, include_hard_management_references=False)
needed = set()
pending = list(keep)
while pending:
    package = pending.pop()
    if package in needed or not package.startswith(folder+'/'):
        continue
    needed.add(package)
    pending.extend(str(p) for p in registry.get_dependencies(package, options))
all_assets = {str(a.package_name) for a in registry.get_assets_by_path(folder, recursive=True)}
discarded = sorted(all_assets-needed)
report = {'kept_large_buildings': sorted(keep), 'removed_alley_actors': removed_actors,
          'keep_packages': sorted(needed), 'delete_files': [
              'Content/'+p.removeprefix('/Game/')+'.uasset' for p in discarded]}
(root/'Evidence/Tests/alley-section-removal.json').write_text(json.dumps(report, indent=2)+'\n')
u.log('PF_ALLEY_SECTIONS_REMOVED large_buildings=%d removed_actors=%d unused_assets=%d' % (len(keep), len(removed_actors), len(discarded)))
