"""Verify packaged camera endpoints from actual engine state and rendered captures."""
import argparse,json,hashlib
from pathlib import Path
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('--saved',type=Path,required=True);p.add_argument('--width',type=int,required=True);p.add_argument('--height',type=int,required=True);a=p.parse_args()
j=json.loads((a.saved/'camera-smoke.json').read_text(encoding='utf-8-sig'));assert j['passed'],j
log=(a.saved/'runtime.log').read_text(encoding='utf-8-sig')
for name in ['camera_high_default','distant_mech_uses_generated_lods','camera_far_limit','camera_detail_limit','close_mech_uses_full_detail','camera_reset_high']:
 assert 'RuntimeCheck '+name+'=PASS' in log,name
for bad in ['Fatal error:','Failed to compile Material','Failed to find object','Invalid material [']:assert bad not in log,bad
rows=[]
for name in ['camera_01_default','camera_02_far','camera_03_detail']:
 f=a.saved/'ProofCaptures'/(name+'.png');assert Image.open(f).size==(a.width,a.height)
 rows.append({'path':str(f.resolve()),'sha256':hashlib.sha256(f.read_bytes()).hexdigest()})
assert len(set(r['sha256'] for r in rows))==3,'Repeated camera captures'
(a.saved/'verification.json').write_text(json.dumps({'passed':True,'scope':'Real packaged camera state and captures; native wheel delivery is separate','captures':rows},indent=2))
print('Camera endpoints PASS: high default, wide zoom-out, close detail, reset')
