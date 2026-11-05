"""Create the explicitly requested private friend-test package from tested game files."""
import hashlib
import json
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / 'Builds/Candidate/Windows'
lan = json.loads((root / 'Evidence/Tests/lan-runtime.json').read_text(encoding='utf-8-sig'))
online = json.loads((root / 'Evidence/Tests/eos-connection-runtime.json').read_text(encoding='utf-8-sig'))
parity = json.loads((root / 'Evidence/Tests/lan-package-parity.json').read_text(encoding='utf-8-sig'))
exe = source / 'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'
digest = hashlib.file_digest(exe.open('rb'), 'sha256').hexdigest()
assert all(r['passed'] and r['inner_exe_sha256'] == digest for r in (lan, online, parity))
assert parity['eos_signin_and_lobby_tested']
assert (source / 'PlasticFatigue/.local/EOS.ini').is_file()
files = sorted(p for p in source.rglob('*') if p.is_file()
               and 'Saved' not in p.relative_to(source).parts
               and p.suffix.lower() not in {'.pdb', '.log', '.obj'})
archive = root / 'Builds/plasticFatigue-friend-test.zip'
with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=1) as z:
    for p in files:
        z.write(p, 'plasticFatigue/' + p.relative_to(source).as_posix())
    z.writestr('plasticFatigue/PLAY.txt',
               'Extract the whole plasticFatigue folder, then open PlasticFatigue.exe.\r\n'
               'Both players must use this same ZIP/build.\r\n'
               'Press F4: one player chooses Host Online (EOS), then Copy online join code.\r\n'
               'Send the code to your friend. They paste it and choose Join Online by Code.\r\n'
               'Leave match returns to the local game. This test match supports two players.\r\n'
               'EOS sign-in/lobby and local two-process gameplay were tested.\r\n'
               'Gameplay across separate internet connections is still being qualified.\r\n')
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
    assert hashlib.sha256(z.read('plasticFatigue/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe')).hexdigest() == digest
    assert z.read('plasticFatigue/PlasticFatigue/.local/EOS.ini') == (source / 'PlasticFatigue/.local/EOS.ini').read_bytes()
report = dict(passed=True, archive=str(archive.relative_to(root)), bytes=archive.stat().st_size,
              sha256=hashlib.file_digest(archive.open('rb'), 'sha256').hexdigest(),
              inner_exe_sha256=digest, runtime_files=len(files), saved_data_included=False,
              private_eos_client_configuration_included=True, archive_crc_verified=True,
              internet_peer_gameplay_verified=False)
(root / 'Evidence/Tests/friend-test-package.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
