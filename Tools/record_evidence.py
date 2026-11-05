"""Fingerprint only this newly authored project's inputs and packaged output."""
import hashlib
import json
from pathlib import Path
from datetime import datetime,timezone

root=Path(__file__).resolve().parents[1]
inputs=[root/'PlasticFatigue.uproject']
if (root/'metal_fatigue_manual.pdf').is_file():inputs.append(root/'metal_fatigue_manual.pdf')
for folder in ['Source','Config','Tools','Data','Art/Source','Art/ReferenceTextures','Art/Generated','Art/External','Content','Tests']:
    inputs += [p for p in (root/folder).rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix not in {'.pyc','.blend1'}]
outputs=[]
for archive in ['VisualProof','Development','Combined']:
    package=root/'Builds'/archive/'Windows'
    outputs += [p for p in package.rglob('*') if p.is_file() and p.suffix in {'.exe','.pak','.utoc','.ucas'}]
assert outputs,'No packaged output exists'
def fingerprint(paths):
    result=[]
    for p in sorted(paths):
        h=hashlib.sha256()
        with p.open('rb') as f:
            for block in iter(lambda:f.read(1024*1024),b''): h.update(block)
        result.append({'path':p.relative_to(root).as_posix(),'bytes':p.stat().st_size,'sha256':h.hexdigest()})
    return result
report={'recorded_utc':datetime.now(timezone.utc).isoformat(),
        'scope':'Remake inputs, licensed third-party art, user-provided manual and metadata from explicitly authorized original static inspection; no original executable/game-resource payload is included in the package',
        'inputs':fingerprint(inputs),'packaged_outputs':fingerprint(outputs)}
out=root/'Evidence'/'build-fingerprints.json'
out.write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps({'inputs':len(inputs),'outputs':len(outputs),'report':str(out)}))
