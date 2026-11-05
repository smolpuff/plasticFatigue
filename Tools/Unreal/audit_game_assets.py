"""Audit game asset closure, including dynamically loaded runtime asset folders."""
import json
from pathlib import Path
import unreal as u

root = Path(u.Paths.project_dir()).resolve()
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level('/Game/Maps/DevelopmentMatch')
scene = []
removed = []
strip_alley = u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(), 'StripAlley')
for actor in actors.get_all_level_actors():
    label = actor.get_actor_label()
    scene.append({'label': label, 'class': actor.get_class().get_name()})
    if strip_alley and label.startswith('ALLEY_'):
        assert actors.destroy_actor(actor)
        removed.append(label)
if removed:
    assert levels.save_current_level()

registry = u.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
assets = registry.get_assets_by_path('/Game', recursive=True)
all_packages = {str(a.package_name) for a in assets}
# These directories contain runtime-generated path names (faction/part/fixture
# selection); asset-registry map dependencies alone cannot detect those loads.
dynamic = ['/Game/Combots/', '/Game/VisualProof/Mech/',
           '/Game/VisualProof/Materials/', '/Game/VisualProof/Effects/',
           '/Game/VisualProof/WorldFixtures/', '/Game/VisualProof/Layers/',
           '/Game/VisualProof/Audio/']
roots = {'/Game/Maps/DevelopmentMatch'} | {p for p in all_packages if any(p.startswith(d) for d in dynamic)}
options = u.AssetRegistryDependencyOptions(include_soft_package_references=True,
    include_hard_package_references=True, include_searchable_names=False,
    include_soft_management_references=True, include_hard_management_references=True)
kept = set()
pending = list(roots)
edges = {}
while pending:
    package = pending.pop()
    if package in kept or not package.startswith('/Game/'):
        continue
    kept.add(package)
    deps = [str(p) for p in registry.get_dependencies(package, options) if str(p).startswith('/Game/')]
    edges[package] = deps
    pending.extend(deps)
unused = sorted(all_packages - kept)
rows = []
for package in sorted(all_packages):
    base = root / 'Content' / package.removeprefix('/Game/')
    paths = [p for suffix in ('.uasset', '.umap', '.uexp', '.ubulk') if (p := base.with_suffix(suffix)).is_file()]
    rows.append(dict(package=package, used=package in kept,
                     files=[str(p.relative_to(root)).replace('\\', '/') for p in paths],
                     bytes=sum(p.stat().st_size for p in paths)))
report = dict(roots=sorted(roots), scene=scene, removed_alley_actors=removed,
              kept=sorted(kept), unused=unused, dependencies=edges, assets=rows)
(root / 'Evidence/Tests/game-asset-audit.json').write_text(json.dumps(report, indent=2) + '\n')
u.log('PF_ASSET_AUDIT_PASS used=%d unused=%d stripped_alley_actors=%d' % (len(kept), len(unused), len(removed)))
