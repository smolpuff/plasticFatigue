"""Publish only the qualified HUD/gameplay stage to the existing demo; preserve local state."""
import argparse
import hashlib
import json
import shutil
from datetime import datetime, timezone
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
checks = parser.add_mutually_exclusive_group()
checks.add_argument('--crew', action='store_true', help='Publish the crew presentation and survivor qualification')
checks.add_argument('--arms', action='store_true', help='Publish the faction arms and two-player friend build')
args = parser.parse_args()
crew = args.crew
source = root / 'Builds/HUDRefreshCandidate/Windows'
dest = root / 'Builds/CombatHUDCandidate/Windows'
assert source.resolve().is_relative_to((root / 'Builds').resolve())
assert dest.resolve().is_relative_to((root / 'Builds').resolve())

def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()

exe = source / 'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'
digest = sha(exe)
reports = {}
runtime_checks = ['crew-presentation-packaged', 'lan-runtime'] if crew else ['mechanical-hud-1920x1080-packaged', 'mechanical-hud-1280x720-packaged',
             'gameplay-functions-runtime', 'wall-turrets-runtime', 'rail-recon-runtime',
             'rail-payload-runtime', 'unit-combat-runtime', 'components-runtime', 'lan-runtime']
if args.arms:
    runtime_checks = ['faction-arms-runtime', 'lan-runtime', 'lan-mirror-runtime', 'eos-connection-runtime']
for name in runtime_checks:
    path = root / f'Evidence/Tests/{name}.json'
    report = json.loads(path.read_text(encoding='utf-8-sig'))
    assert report['passed'] and path.stat().st_mtime >= exe.stat().st_mtime, f'Stale/failed {name}'
    assert report.get('binary_sha256', report.get('inner_exe_sha256')) == digest, f'Binary mismatch {name}'
    assert name in ('lan-runtime', 'lan-mirror-runtime', 'eos-connection-runtime') or report.get('packaged'), f'Not packaged: {name}'
    reports[name] = report

focused = {}
for name in (['workshop', 'part_weapons', 'lan_gameplay'] if args.arms else ['assembly','lan_gameplay'] if crew else ['jet_pack', 'hud_layout', 'part_weapons', 'unit_combat', 'passive_parts', 'lan_gameplay', 'layer_world', 'rail_payload', 'wall_turret', 'return_fire']):
    log_name = {'part_weapons':'part-weapons','layer_world':'layer-world'}.get(name,name)
    path = root / f'Evidence/Tests/{log_name}.log'
    text = path.read_text(encoding='utf-8-sig')
    assert 'PASS' in text and 'FAIL' not in text, f'Failed focused check: {name}'
    focused[name] = dict(log=str(path.relative_to(root)), sha256=sha(path))

preserved = {p.relative_to(dest).as_posix(): sha(p) for p in dest.rglob('*')
             if p.is_file() and any(x in p.relative_to(dest).parts for x in ('Saved', '.local'))}
files = [p for p in source.rglob('*') if p.is_file()
         and not any(x in p.relative_to(source).parts for x in ('Saved', '.local'))]
expected = {p.relative_to(source).as_posix(): sha(p) for p in files}
assert 'PlasticFatigue.exe' in expected and expected['PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'] == digest
# Copy the binary first: a running/locked user's game fails before any other runtime file changes.
files.sort(key=lambda p: p != exe)
for p in files:
    target = dest / p.relative_to(source)
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(p, target)
for name, value in expected.items():
    assert sha(dest / name) == value, f'Copy mismatch: {name}'
for name, value in preserved.items():
    assert sha(dest / name) == value, f'Local state changed: {name}'
result = dict(focused_cpp_checks=focused, passed=True, recorded_utc=datetime.now(timezone.utc).isoformat(),
              source=str(source), destination=str(dest), inner_exe_sha256=digest,
              copied_files=len(files), preserved_local_files=len(preserved),
              file_hashes=expected, runtime_reports=reports,
              scope='Qualified package synchronized to same local demo. Saved/private settings preserved. No new EOS or original-game parity qualification.')
report_name = 'crew-demo-acceptance.json' if crew else 'hud-demo-acceptance.json'
if args.arms:
    report_name = 'faction-arms-demo-acceptance.json'
    result['scope'] = 'Faction arms package, two-process LAN gameplay and two-seat EOS lobby. Separate internet peers unverified.'
(root / 'Evidence/Tests' / report_name).write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
print(json.dumps({k: result[k] for k in ('passed', 'destination', 'inner_exe_sha256', 'copied_files', 'preserved_local_files')}))
