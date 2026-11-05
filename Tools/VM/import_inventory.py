"""Strict metadata-only intake. Never execute, unpack or deserialize game payloads."""
import argparse,hashlib,json,re
from pathlib import Path,PurePosixPath
MAX_BYTES=16*1024*1024
def validate(raw):
 if len(raw)>MAX_BYTES:raise ValueError('Report exceeds 16 MiB')
 j=json.loads(raw.decode('utf-8-sig'))
 if not isinstance(j,dict) or set(j)!={'schema','collected_utc','vm_product','files'}:raise ValueError('Unexpected report fields')
 if j['schema']!='mf.file-inventory.v1' or j['vm_product']!='VirtualBox':raise ValueError('Wrong schema or guest identity')
 if not isinstance(j['collected_utc'],str) or not re.fullmatch(r'\d{4}-\d\d-\d\dT[0-9:.]+Z',j['collected_utc']):raise ValueError('Invalid UTC timestamp')
 if not isinstance(j['files'],list) or not 1<=len(j['files'])<=50000:raise ValueError('Invalid file inventory count')
 seen=set()
 for f in j['files']:
  if not isinstance(f,dict) or set(f)!={'relative_path','bytes','sha256'}:raise ValueError('Only file metadata is allowed')
  s=f['relative_path']
  if not isinstance(s,str) or not 1<=len(s)<=240 or not re.fullmatch(r'[A-Za-z0-9 _./()\[\]+@,!&\x27=-]+',s):raise ValueError('Invalid relative path')
  p=PurePosixPath(s)
  if p.is_absolute() or '..' in p.parts or s.casefold() in seen:raise ValueError('Traversal or duplicate path')
  seen.add(s.casefold())
  if type(f['bytes']) is not int or not 0<=f['bytes']<2**50:raise ValueError('Invalid byte count')
  if not isinstance(f['sha256'],str) or not re.fullmatch('[a-f0-9]{64}',f['sha256']):raise ValueError('Invalid SHA256')
 return j
def main():
 p=argparse.ArgumentParser();p.add_argument('report',type=Path);a=p.parse_args()
 if a.report.suffix.lower()!='.json' or a.report.is_symlink():raise ValueError('Only regular JSON reports are accepted')
 if a.report.stat().st_size>MAX_BYTES:raise ValueError('Report exceeds size limit')
 raw=a.report.read_bytes();j=validate(raw)
 dest=Path(__file__).resolve().parents[2]/'Data/Original/Inventories';dest.mkdir(parents=True,exist_ok=True)
 out=dest/(hashlib.sha256(raw).hexdigest()+'.json');out.write_text(json.dumps(j,indent=2),encoding='utf-8')
 print(json.dumps({'accepted_metadata_only':True,'files':len(j['files']),'destination':str(out)}))
if __name__=='__main__':main()
