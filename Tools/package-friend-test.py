"""Create the explicitly requested private friend-test package from tested game files."""
import configparser
import hashlib
import json
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / 'Builds/CombatHUDCandidate/Windows'
lan = json.loads((root / 'Evidence/Tests/lan-runtime.json').read_text(encoding='utf-8-sig'))
online = json.loads((root / 'Evidence/Tests/eos-connection-runtime.json').read_text(encoding='utf-8-sig'))
parity = json.loads((root / 'Evidence/Tests/faction-arms-demo-acceptance.json').read_text(encoding='utf-8-sig'))
exe = source / 'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'
digest = hashlib.file_digest(exe.open('rb'), 'sha256').hexdigest()
assert all(r['passed'] and r['inner_exe_sha256'] == digest for r in (lan, online, parity))
assert online['report']['max_players'] == 2 and online['report']['free_seats'] == 1 and online['report']['join_by_code']
assert (source / 'PlasticFatigue/.local/EOS.ini').is_file()
files = []
for name, expected in parity['file_hashes'].items():
    p = source / name
    if p.suffix.lower() in {'.pdb', '.log', '.obj'}:
        continue
    assert p.resolve().is_relative_to(source.resolve()) and not {'.local', 'Saved'}.intersection(p.relative_to(source).parts)
    with p.open('rb') as stream:
        assert hashlib.file_digest(stream,'sha256').hexdigest() == expected, name
    files.append(p)
client_config = source / 'PlasticFatigue/.local/EOS.ini'
settings = configparser.ConfigParser(interpolation=None)
settings.read(client_config, encoding='utf-8-sig')
assert not settings.defaults() and settings.sections() == ['PlasticFatigue.EOS']
assert set(settings['PlasticFatigue.EOS']) == {'productid','sandboxid','deploymentid','clientid','clientsecret'}
files.append(client_config)
archive = root / 'Builds/plasticFatigue-friend-test.zip'
staging = archive.with_suffix('.zip.tmp')
with zipfile.ZipFile(staging, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=1) as z:
    for p in files:
        z.write(p, 'plasticFatigue/' + p.relative_to(source).as_posix())
    z.writestr('plasticFatigue/PLAY.txt',
               'Extract the whole plasticFatigue folder, then open PlasticFatigue.exe.\r\n'
               'Both players must use this same ZIP/build.\r\n'
               'Both seats default to Rimtech for identical starting equipment and resources.\r\n'
               'Press F4. The host picks the factions for both seats, chooses Host Online (EOS), then Copy online join code.\r\n'
               'Send the code to your friend. They paste it and choose Join Online by Code.\r\n'
               'Leave match returns to the local game. This test match supports two players.\r\n'
               'EOS sign-in/lobby and local two-process gameplay were tested.\r\n'
               'Gameplay across separate internet connections is still being qualified.\r\n')
with zipfile.ZipFile(staging) as z:
    assert z.testzip() is None
    assert hashlib.sha256(z.read('plasticFatigue/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe')).hexdigest() == digest
    assert z.read('plasticFatigue/PlasticFatigue/.local/EOS.ini') == (source / 'PlasticFatigue/.local/EOS.ini').read_bytes()
staging.replace(archive)
report = dict(passed=True, archive=str(archive.relative_to(root)), bytes=archive.stat().st_size,
              sha256=hashlib.file_digest(archive.open('rb'), 'sha256').hexdigest(),
              inner_exe_sha256=digest, runtime_files=len(files), saved_data_included=False,
              private_eos_client_configuration_included=True, archive_crc_verified=True,
              internet_peer_gameplay_verified=False)
(root / 'Evidence/Tests/friend-test-package.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
