"""Acceptance checks against actual packaged UE artifacts, never fabricated fixtures."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument('--saved',type=Path,required=True)
p.add_argument('--log',type=Path,required=True)
p.add_argument('--models',type=int,default=1)
p.add_argument('--width',type=int,default=2560)
p.add_argument('--height',type=int,default=1440)
p.add_argument('--output',type=Path,required=True)
args=p.parse_args()
result=json.loads((args.saved/'proof-smoke.json').read_text(encoding='utf-8-sig'))
assert result['passed'] is True, result
assert result['models']==args.models, result
assert result['frame_count']>100, result
for key in ['mean_frame_ms','average_fps','one_percent_low_fps']:
    assert math.isfinite(result[key]) and result[key]>0, (key,result)
assert abs(result['average_fps']*result['mean_frame_ms']-1000)<1, result
log=args.log.read_text(encoding='utf-8-sig',errors='replace')
for forbidden in ['Missing required mesh','Fatal error:','Assertion failed:']:
    assert forbidden not in log, forbidden
required=['ViewerStarted','SmokeResult']
if args.models==1 and not result.get('benchmark',False):
    required += ['Exploded=1','ArmDetached physics=1','AssemblyRestored','Finish=2','Finish=3']
for event in required:
    assert event in log, ('Missing runtime event',event)
names=['01_strategic','02_medium','03_exploded','04_detached','05_macro'] if args.models==1 and not result.get('benchmark',False) else ['06_stress' if args.models>1 else '06_benchmark']
captures=[]
for name in names:
    path=args.saved/'ProofCaptures'/(name+'.png')
    blob=path.read_bytes()
    assert blob[:8]==b'\x89PNG\r\n\x1a\n' and len(blob)>1024,path
    dimensions=struct.unpack('>II',blob[16:24])
    assert dimensions==(args.width,args.height),(path,dimensions)
    captures.append({'path':str(path.resolve()),'dimensions':dimensions,'sha256':hashlib.sha256(blob).hexdigest()})
verified={'result':'PASS','models':args.models,'scope':'Packaged artifacts, scripted control-state assertions, captures and performance sample validity. Physical keyboard/mouse delivery and artistic approval are separate checks.',
          'runtime':result,'captures':captures}
args.output.parent.mkdir(parents=True,exist_ok=True)
args.output.write_text(json.dumps(verified,indent=2),encoding='utf-8')
print(json.dumps(verified,indent=2))
