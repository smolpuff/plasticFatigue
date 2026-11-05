"""Read-only original installation research, explicitly authorized 2026-11-01.

Never launches, loads a DLL, imports game code, unpacks or modifies the source.
Reports contain file/PE structure metadata only. No original file is copied.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import struct
from datetime import datetime, timezone

MAX_PE = 128 * 1024 * 1024

def pe_metadata(data):
    def u16(offset):
        if offset < 0 or offset + 2 > len(data):
            raise ValueError('PE integer outside file')
        return struct.unpack_from('<H', data, offset)[0]

    def u32(offset):
        if offset < 0 or offset + 4 > len(data):
            raise ValueError('PE integer outside file')
        return struct.unpack_from('<I', data, offset)[0]

    def name(offset):
        if offset < 0 or offset >= len(data):
            raise ValueError('PE name outside file')
        end = data.find(b'\0', offset, min(len(data), offset + 513))
        if end < 0:
            raise ValueError('Unbounded PE name')
        return ''.join(chr(c) if 32 <= c <= 126 else '?' for c in data[offset:end])

    if len(data) > MAX_PE or data[:2] != b'MZ':
        raise ValueError('Not a bounded PE image')
    pe = u32(0x3c)
    if data[pe:pe+4] != b'PE\0\0':
        raise ValueError('Missing PE signature')
    machine, count, optional_bytes = u16(pe+4), u16(pe+6), u16(pe+20)
    if not 1 <= count <= 96:
        raise ValueError('Invalid PE section count')
    opt = pe + 24
    magic = u16(opt)
    if magic not in (0x10b, 0x20b):
        raise ValueError('Unsupported optional header')
    minimum = 96 if magic == 0x10b else 112
    if optional_bytes < minimum or opt+optional_bytes > len(data):
        raise ValueError('Invalid optional header size')
    sections = []
    for index in range(count):
        offset = opt + optional_bytes + index * 40
        if offset + 40 > len(data):
            raise ValueError('Truncated section table')
        s = {'name': data[offset:offset+8].split(b'\0')[0].decode('ascii', errors='replace'),
             'virtual_size': u32(offset+8), 'rva': u32(offset+12),
             'file_bytes': u32(offset+16), 'file_offset': u32(offset+20),
             'characteristics': u32(offset+36)}
        if s['file_bytes'] and s['file_offset']+s['file_bytes'] > len(data):
            raise ValueError('Section exceeds file bounds')
        sections.append(s)

    def file_offset(rva, length=1):
        if rva < u32(opt+60) and rva+length <= len(data):
            return rva
        for section in sections:
            delta = rva-section['rva']
            if 0 <= delta and delta+length <= section['file_bytes']:
                return section['file_offset']+delta
        raise ValueError('RVA is not backed by file bytes')

    directory_count = u32(opt+minimum-4)
    directory_count = min(directory_count, 16, (optional_bytes-minimum)//8)
    directories = []
    labels = ['export','import','resource','exception','certificate','relocation',
              'debug','architecture','global_pointer','tls','load_config',
              'bound_import','iat','delay_import','clr','reserved']
    for index in range(directory_count):
        rva, size = u32(opt+minimum+8*index), u32(opt+minimum+8*index+4)
        if rva or size:
            directories.append({'kind': labels[index], 'address': rva, 'bytes': size,
                                'address_kind': 'file_offset' if index == 4 else 'rva'})
    imports = []
    directory = next((d for d in directories if d['kind'] == 'import'), None)
    if directory and directory['address']:
        terminated = False
        for index in range(min(directory['bytes']//20, 4096)):
            entry = file_offset(directory['address']+20*index,20)
            fields = struct.unpack_from('<5I',data,entry)
            if not any(fields):
                terminated = True
                break
            dll = name(file_offset(fields[3]))
            table = fields[0] or fields[4]
            symbols = []
            width = 4 if magic == 0x10b else 8
            for symbol_index in range(65536):
                offset = file_offset(table+width*symbol_index,width)
                value = int.from_bytes(data[offset:offset+width], 'little')
                if value == 0:
                    break
                ordinal_flag = 1 << (8*width-1)
                symbols.append({'ordinal':value & 0xffff} if value & ordinal_flag
                               else {'name':name(file_offset(value,3)+2)})
            else:
                raise ValueError('Unbounded import thunk table')
            imports.append({'dll':dll,'symbols':symbols})
        if not terminated:
            raise ValueError('Unterminated import descriptors')
    return {'format':'PE32' if magic == 0x10b else 'PE32+', 'machine':machine,
            'coff_timestamp':u32(pe+8),'entry_rva':u32(opt+16),
            'image_bytes':u32(opt+56),'subsystem':u16(opt+68),
            'sections':sections,'directories':directories,'imports':imports}

def inventory(root):
    root = root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError('Installation must be a directory')
    # Do not follow directory junctions/symlinks out of the named installation.
    for ancestor in (root, *root.parents):
        if ancestor.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError('Installation has a reparse ancestor')
    files=[]
    for directory, dirs, names in os.walk(root, followlinks=False):
        for child in dirs+names:
            path=Path(directory)/child
            if path.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT:
                raise ValueError('Reparse entry is not inspected')
        for filename in sorted(names):
            path=Path(directory)/filename
            size=path.stat().st_size
            digest=hashlib.sha256()
            with path.open('rb') as stream:
                header=stream.read(64)
                digest.update(header)
                for chunk in iter(lambda:stream.read(1024*1024),b''):
                    digest.update(chunk)
            record={'relative_path':path.relative_to(root).as_posix(),
                    'bytes':size,'sha256':digest.hexdigest()}
            if header[:2] == b'MZ':
                try:
                    if size>MAX_PE:
                        raise ValueError('PE exceeds parser limit')
                    record['pe']=pe_metadata(path.read_bytes())
                except ValueError as error:
                    record['pe_error']=str(error)
            files.append(record)
    return {'schema':'mf.static-inventory.v1','evidence':'VERIFIED_RESOURCE',
            'collected_utc':datetime.now(timezone.utc).isoformat(),
            'access_policy':'User authorized host static reads; original execution forbidden',
            'files':sorted(files,key=lambda f:f['relative_path'].casefold())}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('installation',type=Path)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    root=args.installation.resolve(strict=True)
    output=args.output.resolve()
    if output==root or root in output.parents or output.suffix.lower()!='.json':
        raise ValueError('Report must be JSON outside installation')
    if output.exists():
        raise ValueError('Refusing to overwrite an existing report')
    report=inventory(root)
    output.parent.mkdir(parents=True,exist_ok=True)
    with output.open('x',encoding='utf-8') as stream:
        json.dump(report,stream,indent=2)
    pe_files=[f for f in report['files'] if 'pe' in f]
    print(json.dumps({'files':len(report['files']),'pe_images':len(pe_files),
                      'total_bytes':sum(f['bytes'] for f in report['files']),
                      'report':str(output)}))
    for record in pe_files:
        if record['relative_path'].lower()=='mfatigue.exe':
            print(json.dumps({'main_executable':record['relative_path'],'sha256':record['sha256'],
                              'pe':record['pe']},indent=2))

if __name__=='__main__':
    main()
