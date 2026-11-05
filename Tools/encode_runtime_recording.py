"""Encode real UE capture requests with their measured variable timing."""
from pathlib import Path
import re,datetime,subprocess,json,hashlib
r=Path(__file__).resolve().parents[1];run=r/'Evidence/Runs/combat-motion';frames=run/'frames'
log=(r/'Evidence/Logs/combat-motion-record.log').read_text(encoding='utf-8-sig')
requests=[]
for stamp,index in re.findall(r'\[([0-9.:-]+)\].*?Capture=film_(\d{4})',log):
 p=frames/('film_'+index+'.png')
 if p.exists():requests.append((datetime.datetime.strptime(stamp,'%Y.%m.%d-%H.%M.%S:%f'),p))
assert len(requests)>10
lines=[]
for i,(t,p) in enumerate(requests):
 duration=(requests[i+1][0]-t).total_seconds() if i+1<len(requests) else 1/12
 assert duration>0
 lines+=['file '+"'"+p.as_posix()+"'",'duration '+str(duration)]
manifest=run/'timed-frames.txt';manifest.write_text('\n'.join(lines)+'\n',encoding='utf-8')
subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-y','-f','concat','-safe','0','-i',str(manifest),'-fps_mode','vfr','-c:v','libx264','-crf','18','-pix_fmt','yuv420p',str(run/'combat.mp4')],check=True)
result={'frames':len(requests),'request_span_seconds':(requests[-1][0]-requests[0][0]).total_seconds(),'scope':'Actual rendered UE frames; variable frame timing from engine log capture-request wall timestamps. Screenshot capture stalls included; not a performance benchmark or 60fps video. No original-game media. Audio not captured.','sha256':hashlib.sha256((run/'combat.mp4').read_bytes()).hexdigest()}
(run/'recording.json').write_text(json.dumps(result,indent=2));print(json.dumps(result))
