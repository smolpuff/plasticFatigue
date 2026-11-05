"""Index static dumpbin reports. undname processes symbol text, never game code."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inventory',type=Path,required=True)
    parser.add_argument('--exports',type=Path,required=True)
    parser.add_argument('--disassembly',type=Path,required=True)
    parser.add_argument('--undname',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    inventory=json.loads(args.inventory.read_text(encoding='utf-8'))
    original=next(f for f in inventory['files'] if f['relative_path']=='MFatigue.exe')
    records=[]
    for line in args.exports.read_text(encoding='utf-8-sig').splitlines():
        match=re.fullmatch(r'\s+(\d+)\s+([0-9A-F]+)\s+([0-9A-F]{8})\s+(\S+)\s*',line)
        if not match:continue
        ordinal,_,address,symbol=match.groups();rva=int(address,16)
        section=next((s for s in original['pe']['sections'] if s['rva']<=rva<s['rva']+max(s['virtual_size'],s['file_bytes'])),None)
        records.append({'ordinal':int(ordinal),'rva':rva,'decorated':symbol,
                        'kind':'code' if section and section['characteristics']&0x20000000 else 'data',
                        'section':section['name'] if section else None,
                        'implementation':'NOT_IMPLEMENTED','behavior_verified':False})
    expected=re.search(r'\b(\d+) number of names',args.exports.read_text(encoding='utf-8-sig'))
    if not expected or len(records)!=int(expected[1]):
        raise ValueError('Export table count did not reconcile')
    for start in range(0,len(records),40):
        batch=records[start:start+40]
        result=subprocess.run([str(args.undname),*[r['decorated'] for r in batch]],
                              check=True,capture_output=True,text=True,timeout=30)
        names=re.findall(r'^is :- "(.*)"$',result.stdout,re.MULTILINE)
        if len(names)!=len(batch):raise ValueError('Undecorator result count mismatch')
        for record,name in zip(batch,names):record['declaration']=name
    # The disassembler reports actual VAs. Derive image base from its first
    # instruction and the .text RVA; this build's verified .text starts at 0x1000.
    disassembly=args.disassembly.read_text(encoding='utf-8-sig')
    first=re.search(r'^\s+([0-9A-F]{8}):',disassembly,re.MULTILINE)
    text=next(s for s in original['pe']['sections'] if s['name']=='.text')
    image_base=int(first[1],16)-text['rva']
    by_address={image_base+r['rva'] for r in records if r['kind']=='code'}
    references=[]
    for match in re.finditer(r'^\s+([0-9A-F]{8}):\s+call\s+([0-9A-F]{8})\s*$',disassembly,re.MULTILINE):
        instruction,target=(int(value,16) for value in match.groups())
        if target in by_address:references.append({'instruction_va':instruction,'target_va':target})
    counts=Counter(r['target_va'] for r in references)
    for record in records:
        record['va']=image_base+record['rva']
        record['direct_call_sites']=counts[record['va']]
    report={'schema':'mf.native-exports.v1','evidence':'VERIFIED_BINARY',
            'source_sha256':original['sha256'],'source_relative_path':'MFatigue.exe',
            'scope':'Native export declarations, addresses and direct-call sites only; not recovered source or verified function semantics',
            'image_base_derived_from_disassembly':image_base,'exports':records,'direct_calls':references}
    if args.output.exists():raise ValueError('Refusing to overwrite existing report')
    with args.output.open('x',encoding='utf-8') as stream:json.dump(report,stream,indent=2)
    print(json.dumps({'exports':len(records),'kinds':dict(Counter(r['kind'] for r in records)),
                      'direct_calls_to_named_code':len(references),'report':str(args.output)}))

if __name__=='__main__':main()
