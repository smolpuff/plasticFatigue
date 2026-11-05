"""Static RIFF/TBDF structure decoder. No native payload execution or extraction.

TYPE/IMPT/EXPT currently expose opaque 32-bit keys and DATA-relative offsets.
Their semantic identifiers, field layouts and linking rules remain unverified.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

def decode(data):
    if len(data)<12 or data[:4]!=b'RIFF' or data[8:12]!=b'TBDF':
        raise ValueError('Not RIFF/TBDF')
    if struct.unpack_from('<I',data,4)[0]+8 != len(data):
        raise ValueError('RIFF size mismatch')
    chunks=[]
    offset=12
    while offset<len(data):
        if offset+8>len(data):
            raise ValueError('Truncated chunk header')
        tag=data[offset:offset+4].decode('ascii',errors='strict')
        size=struct.unpack_from('<I',data,offset+4)[0]
        end=offset+8+size
        if end+(size&1)>len(data):
            raise ValueError('Chunk exceeds RIFF')
        chunks.append({'tag':tag,'offset':offset,'bytes':size})
        offset=end+(size&1)
    if [c['tag'] for c in chunks]!=['TYPE','IMPT','EXPT','OFFS','DATA']:
        raise ValueError('Unrecognized TBDF chunk layout')
    data_size=chunks[-1]['bytes']
    for chunk in chunks[:-1]:
        body=chunk['offset']+8
        if chunk['bytes']<36:
            raise ValueError('Table too short')
        count=struct.unpack_from('<I',data,body)[0]
        width=4 if chunk['tag']=='OFFS' else 8
        if chunk['bytes']!=36+count*width:
            raise ValueError('Table count/size mismatch')
        padding=data[body+4+count*width:body+chunk['bytes']]
        if any(padding):
            raise ValueError('Table trailer is not zero padding')
        chunk['record_count']=count
        if width==8:
            chunk['records']=[{'key':key,'data_offset':position} for key,position in
                              struct.iter_unpack('<II',data[body+4:body+4+count*8])]
            offsets=[record['data_offset'] for record in chunk['records']]
        else:
            offsets=[value[0] for value in struct.iter_unpack('<I',data[body+4:body+4+count*4])]
            chunk['offset_min']=min(offsets,default=None)
            chunk['offset_max']=max(offsets,default=None)
        if any(position>=data_size for position in offsets):
            raise ValueError('Table offset exceeds DATA')
    return {'container':'RIFF/TBDF','chunks':chunks}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('installation',type=Path)
    parser.add_argument('--inventory',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    root=args.installation.resolve(strict=True)
    if args.output.exists() or root in args.output.resolve().parents:
        raise ValueError('New report must be outside installation')
    inventory=json.loads(args.inventory.read_text(encoding='utf-8'))
    records=[]
    for file in inventory['files']:
        if not file['relative_path'].lower().endswith('.tbd'):
            continue
        path=(root/file['relative_path']).resolve(strict=True)
        if root not in path.parents or path.is_symlink() or path.stat().st_size>128*1024*1024:
            raise ValueError('Unsafe input path or size')
        data=path.read_bytes()
        digest=hashlib.sha256(data).hexdigest()
        if digest!=file['sha256']:
            raise ValueError('Installation changed since inventory')
        record={'relative_path':file['relative_path'],'sha256':digest}
        try:
            record.update(decode(data))
        except (ValueError,UnicodeError) as error:
            record['error']=str(error)
        records.append(record)
    report={'schema':'mf.tbdf-structure.v1','evidence':'VERIFIED_RESOURCE',
            'scope':'Chunk structure and opaque table entries only; no gameplay semantics or function parity',
            'files':records}
    with args.output.open('x',encoding='utf-8') as stream:
        json.dump(report,stream,indent=2)
    print(json.dumps({'files':len(records),'decoded':sum('chunks' in r for r in records),
                      'errors':[{k:r[k] for k in ('relative_path','error')} for r in records if 'error' in r]}))

if __name__=='__main__':
    main()
