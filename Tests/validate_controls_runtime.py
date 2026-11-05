"""Verify integrated weapon/independent movement/camera state, not native delivery."""
import argparse,json
from pathlib import Path
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('--saved',type=Path,required=True);p.add_argument('--width',type=int,required=True);p.add_argument('--height',type=int,required=True);a=p.parse_args()
j=json.loads((a.saved/'control-smoke.json').read_text(encoding='utf-8-sig'));assert j['passed'] and j['energy_hits']>0 and j['missile_hits']>0,j
log=(a.saved/'runtime.log').read_text(encoding='utf-8-sig')
for name in ['red_hold_and_energy_damage','blue_missile_damage','upper_body_enemy_pick','camera_drag_leaves_unit_order','edge_scroll_moves_camera','independent_blue_move_red_stopped','red_resumes']:
 assert 'RuntimeCheck '+name+'=PASS' in log,name
for bad in ['Fatal error:','Failed to compile Material','Failed to find object','Invalid material [']:assert bad not in log,bad
for name in ['controls_01_energy','controls_02_missile','controls_03_independent']:
 assert Image.open(a.saved/'ProofCaptures'/(name+'.png')).size==(a.width,a.height)
(a.saved/'verification.json').write_text(json.dumps({'passed':True,'scope':'Packaged control state, distinct damage and captures; native mouse/keyboard delivery separate'},indent=2))
print('PASS integrated energy/missile damage, hold/resume red, independent blue, drag and edge camera')
