"""Validate the actual packaged autonomous fight, including renderer failures."""
import argparse,json,hashlib,re
from pathlib import Path
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('--saved',type=Path,required=True);p.add_argument('--width',type=int,default=2560);p.add_argument('--height',type=int,default=1440);a=p.parse_args()
r=json.loads((a.saved/'combat-smoke.json').read_text(encoding='utf-8-sig'));assert r['passed']
log=(a.saved/'runtime.log').read_text(encoding='utf-8-sig')
for bad in ['LogMaterial: Error:','Failed to compile Material','missing usage flag','Failed to find object','Fatal error:','LogNiagara: Error:','Invalid material [']:
 assert bad not in log,bad
active=[int(n) for n in re.findall(r'HeavyFluidExplosion active=(\d+)',log)]
assert active and max(active)<=2,'Heavy explosion runtime budget violated or effect not exercised'
for check in ['duel_projectile_melee_severs','damage_driven_arm_physical','left_arm_physical','legs_torso_separate_physics','no_walking_without_legs','movement_command_moves_blue']:
 assert 'RuntimeCheck '+check+'=PASS' in log,check
captures=[]
for name in ['combat_01_ranged','combat_02_melee','combat_03_severed','combat_04_both_arms','combat_05_legs','combat_06_walk']:
 path=a.saved/'ProofCaptures'/(name+'.png');im=Image.open(path);assert im.size==(a.width,a.height)
 captures.append({'path':str(path),'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
result={'passed':True,'scope':'Packaged autonomous combat, physical severing, movement commands and clean runtime shader loading; no original parity or artistic acceptance','captures':captures}
(a.saved/'verification.json').write_text(json.dumps(result,indent=2));print(json.dumps({'passed':True,'captures':len(captures)}))
