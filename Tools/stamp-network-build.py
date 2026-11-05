"""Stamp compatible remake gameplay inputs, never original executable bytes."""
import hashlib
from pathlib import Path
root = Path(__file__).resolve().parents[1]
out = root / 'Source/PlasticFatigue/Game/NetworkBuild.h'
h = hashlib.sha256()
paths = [root / 'PlasticFatigue.uproject']
for folder in ('Source', 'Config', 'Data'):
    paths.extend(p for p in (root / folder).rglob('*') if p.is_file() and p != out)
for p in sorted(paths):
    h.update(p.relative_to(root).as_posix().encode() + b'\0')
    h.update(p.read_bytes())
body = '#pragma once\nnamespace FatigueGame {inline constexpr char NetworkBuildSha256[]="' + h.hexdigest() + '";}\n'
if not out.exists() or out.read_text() != body:
    out.write_text(body)
print('Remake network compatibility: ' + h.hexdigest())
