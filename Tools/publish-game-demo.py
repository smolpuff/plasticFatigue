"""Publish the tested newly authored Candidate to the existing development/demo paths.
Never deletes files, touches Saved, closes processes, or copies original-game data.
"""
import argparse,hashlib,json,shutil
from pathlib import Path
from datetime import datetime,timezone
root=Path(__file__).resolve().parents[1]
source=root/'Builds/Candidate/Windows'
parser=argparse.ArgumentParser();parser.add_argument('--test',choices=['recon','recovery','field-recovery','lan'],default='recon');parser.add_argument('--eos',action='store_true');args=parser.parse_args()
report=root/f'Evidence/Tests/{args.test}-runtime.json'
result_data=json.loads(report.read_text(encoding='utf-8-sig'))
required=['passed','menu_host_join','both_players_build_and_produce','three_layer_movement','foreign_arm_recovery_and_combat','ownership_enforced'] if args.test=='lan' else ['passed','actual_combat_foreign_sever','explicit_eject_and_rmb_field_pickup','no_truck_bay_or_research_needed','captured_arm_fires_and_hits','condition_and_origin_preserved'] if args.test=='field-recovery' else ['passed','permanent_discovery','actual_pickup_delivery','existing_combot_foreign_refit_before_research','installed_sample_research_and_manufacture'] if args.test=='recovery' else ['passed','surface_fog','ordered_imaging_pole','hidden_render_pick_minimap','underground_shroud_and_fog','assembled_recon_parts_and_loss']
assert all(result_data.get(k) for k in required), 'Requested gameplay runtime must pass before publication'
if args.test=='lan':
 connection=json.loads((root/'Evidence/Tests/lan-connections-runtime.json').read_text(encoding='utf-8-sig'))
 assert connection['passed'] and connection['inner_exe_sha256']==result_data['inner_exe_sha256'], 'Matching LAN disconnect qualification required'
if args.eos:
 online=json.loads((root/'Evidence/Tests/eos-connection-runtime.json').read_text(encoding='utf-8-sig'))
 assert online['passed'] and online['inner_exe_sha256']==result_data['inner_exe_sha256'], 'Matching packaged EOS sign-in/lobby qualification required'
 assert (source/'PlasticFatigue/.local/EOS.ini').is_file(), 'Private friend-test client settings missing'
files=[p for p in source.rglob('*') if p.is_file() and 'Saved' not in p.relative_to(source).parts]
runtime=[p for p in files if p.suffix.lower() in {'.exe','.dll','.pak','.utoc','.ucas'}]
assert runtime and (source/'PlasticFatigue.exe').is_file()
assert report.stat().st_mtime >= (source/'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe').stat().st_mtime, 'Stale recon report'
def sha(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
 return h.hexdigest()
expected={p.relative_to(source).as_posix():sha(p) for p in runtime}
assert expected['PlasticFatigue/Binaries/Win64/PlasticFatigue.exe']==result_data.get('inner_exe_sha256',expected['PlasticFatigue/Binaries/Win64/PlasticFatigue.exe']), 'Runtime acceptance executable differs'
archives=['Candidate','Development','Combined','CombatHUDCandidate']
saved_before={}
for name in archives[1:]:
 dest=root/'Builds'/name/'Windows'
 assert dest.resolve().is_relative_to((root/'Builds').resolve())
 saved_before[name]={p.relative_to(dest).as_posix():sha(p) for p in dest.rglob('*') if p.is_file() and 'Saved' in p.relative_to(dest).parts}
 for p in files:
  q=dest/p.relative_to(source);q.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,q)
 for rel,digest in expected.items():assert sha(dest/rel)==digest, f'Package mismatch: {name}/{rel}'
 for rel,digest in saved_before[name].items():assert sha(dest/rel)==digest, f'Saved changed: {name}/{rel}'
result={'passed':True,'recorded_utc':datetime.now(timezone.utc).isoformat(),'scope':f'Tested {args.test} gameplay; provisional existing art, no art pipeline regeneration. Saved preserved.','eos_signin_and_lobby_tested':args.eos,'eos_remote_gameplay_tested':False,'archives':archives,'inner_exe_sha256':expected['PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'],'files':[{'path':p,'sha256':h} for p,h in sorted(expected.items())],'saved_files_preserved':{n:len(v) for n,v in saved_before.items()}}
(root/f'Evidence/Tests/{args.test}-package-parity.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'passed':True,'runtime_files':len(runtime),'inner_exe_sha256':result['inner_exe_sha256'],'archives':archives}))
