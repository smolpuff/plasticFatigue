"""Deterministic, newly authored prototype weapon and impact PCM."""
from pathlib import Path
import math,random,wave,struct
root=Path(__file__).resolve().parents[2]/'Art'/'Generated';root.mkdir(parents=True,exist_ok=True)
random.seed(301)
for name,length in [('Weapon',.22),('Impact',1.1)]:
 samples=[];lp=0
 for i in range(int(44100*length)):
  t=i/44100;n=random.uniform(-1,1);lp=lp*.92+n*.08
  if name=='Weapon':v=(math.sin(2*math.pi*(500*t+900*t*t))*.25+n*.18)*math.exp(-t*28)+math.sin(2*math.pi*80*t)*.3*math.exp(-t*18)
  else:v=(lp*1.7+math.sin(2*math.pi*(55*t-12*t*t))*.32)*math.exp(-t*4)+n*.2*math.exp(-t*35)
  samples.append(struct.pack('<h',int(max(-1,min(1,v))*.8*32767)))
 with wave.open(str(root/(name+'.wav')),'wb') as w:w.setnchannels(1);w.setsampwidth(2);w.setframerate(44100);w.writeframes(b''.join(samples))
