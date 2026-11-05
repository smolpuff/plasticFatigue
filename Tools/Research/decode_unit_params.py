"""Decode this fingerprinted build's native unit parameter arrays, read-only.

Field meanings are limited to instruction-backed findings. Unknown bytes are
not assigned guessed semantics. Generates factual JSON and remake C++ constants.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import zlib

BUILD='26d428f1ee8da3c2c499d85f2c3f002fa19e4cd63f4ae9cdc82c08d9b8547cde'
STRIDE=268
FIELDS={
    'base_cost':(0,'CBasicGobject::GetUnitParamsCost VA 0x004A6E80, fld/multiply [esi]'),
    'initial_health':(12,'CBasicGobject constructor copies params to instance+0x38; CBasicUnit::HitMe subtracts instance+0x44'),
    'maximum_health':(16,'CBasicUnit::HealMe VA 0x004A9890 caps instance+0x44 to instance+0x48'),
    'mechanical_shield':(44,'CBasicGobject::GetMechanicalShield VA 0x004A71C0 reads instance+0x64'),
    'energy_shield':(48,'CBasicGobject::GetEnergyShield VA 0x004A71F0 reads instance+0x68'),
    'mechanical_offense':(52,'CBasicGobject::GetMechanicalOffense VA 0x004A7180 reads instance+0x6C; HitMe reads attacker params+0x34'),
    'energy_offense':(56,'CBasicGobject::GetEnergyOffense VA 0x004A71A0 reads instance+0x70; HitMe reads attacker params+0x38'),
    'base_manpower':(116,'CBasicGobject::GetManPower VA 0x004A7240 uses instance+0xAC for sentinel -1; params are copied to instance+0x38'),
    'base_build_time':(24,'CStructure::BuildStructure VA 0x004AAF80 reads instance+0x50 and calls vtable+0xBC (CBasicGobject::BuildTime); params are copied to instance+0x38'),
    'pointer_capabilities':(208,'CBasicUnit::GetPointerCaps VA 0x004A8B20 reads instance+0x108; NeedManPower VA 0x0047A270 tests this value against 0x200E/1'),
}
INTEGER_FIELDS={'pointer_capabilities'}

def native_crc(text):
    return zlib.crc32(text.encode('ascii'))^0xffffffff

def decode_records(data,bindings,names):
    records=[];unresolved=[]
    for name in sorted(names):
        key=native_crc(name)
        matches=[r for r in bindings if r['key']==key]
        if not matches:
            unresolved.append(name);continue
        if len(matches)!=1:raise ValueError('Ambiguous named parameter binding')
        start=matches[0]['data_offset']
        if start<0 or start+3*STRIDE>len(data):raise ValueError('Faction parameter array outside DATA')
        for faction in range(3):
            offset=start+STRIDE*faction
            values={field:struct.unpack_from('<I' if field in INTEGER_FIELDS else '<f',data,offset+position)[0] for field,(position,_) in FIELDS.items()}
            if not all(math.isfinite(value) for value in values.values()):raise ValueError('Nonfinite recovered parameter')
            records.append({'parameter_symbol':name,'parameter_key':key,'faction_slot':faction,
                            'data_offset':offset,'fields':values})
    return sorted(records,key=lambda r:(r['parameter_key'],r['faction_slot'])),unresolved

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('installation',type=Path)
    args=parser.parse_args()
    repo=Path(__file__).resolve().parents[2]
    original=args.installation.resolve(strict=True)
    binary=(original/'MFatigue.exe').read_bytes()
    if hashlib.sha256(binary).hexdigest()!=BUILD:raise ValueError('Unrecognized original build')
    # Verify every CRC table entry used by routine VA 0x004345A0.
    inventory=json.loads((repo/'Data/Original/Inventories/desktop-static-20261101.json').read_text())
    image=next(f for f in inventory['files'] if f['relative_path']=='MFatigue.exe')
    def va_offset(va):
        rva=va-0x400000
        section=next(s for s in image['pe']['sections'] if s['rva']<=rva<s['rva']+s['file_bytes'])
        return section['file_offset']+rva-section['rva']
    table=struct.unpack_from('<256I',binary,va_offset(0x50bffc))
    for index,value in enumerate(table):
        expected=index
        for _ in range(8):expected=(expected>>1)^(0xedb88320 if expected&1 else 0)
        if value!=expected:raise ValueError('Native CRC polynomial/table differs')
    names={match.group().decode('ascii') for match in re.finditer(rb'[A-Za-z][A-Za-z0-9_]*_UnitParams\x00',binary)}
    names={name.rstrip('\x00') for name in names}
    structure=json.loads((repo/'Data/Original/Inventories/tbdf-structure-20261101.json').read_text())
    resource=next(f for f in structure['files'] if f['relative_path']=='TBD/objinfo.tbd')
    raw=(original/resource['relative_path']).read_bytes()
    if hashlib.sha256(raw).hexdigest()!=resource['sha256']:raise ValueError('Resource changed since inventory')
    chunk=resource['chunks'][-1];data=raw[chunk['offset']+8:chunk['offset']+8+chunk['bytes']]
    bindings=next(c['records'] for c in resource['chunks'] if c['tag']=='IMPT')
    records,unresolved=decode_records(data,bindings,names)
    # Native GetUnitParams at 0x004A6E50 computes base + corporation*268.
    # The parameter names bind into objinfo's IMPT table; tag semantics are not
    # renamed to match modern import/export terminology.
    report={'schema':'mf.unit-parameters.v1','source_build_sha256':BUILD,
            'resource':resource['relative_path'],'resource_sha256':resource['sha256'],
            'evidence':'VERIFIED_RESOURCE','field_mapping_evidence':'VERIFIED_BINARY',
            'record_stride':STRIDE,'faction_slots':3,'faction_name_mapping':'UNKNOWN',
            'scope':'Native named parameter arrays, not all unit classes, abilities or legal faction availability',
            'crc_routine_va':'0x004345A0','crc_polynomial':'0xEDB88320','crc_initial':'0xFFFFFFFF','crc_final_xor':0,
            'field_layout':{name:{'offset':offset,'type':'uint32' if name in INTEGER_FIELDS else 'float32','evidence':proof} for name,(offset,proof) in FIELDS.items()},
            'records':records,'unresolved_executable_parameter_symbols':sorted(unresolved),
            'unknown_field_bytes_per_record':STRIDE-4*len(FIELDS),
            'native_runtime_comparison':'NOT_RUN_ORIGINAL_EXECUTION_FORBIDDEN'}
    (repo/'Data/Original/unit-parameters.native.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    generated=repo/'Source/PlasticFatigue/Game/Generated';generated.mkdir(parents=True,exist_ok=True)
    lines=['// Generated by Tools/Research/decode_unit_params.py. Do not edit.',
           '// Factual numeric metadata only; original code/artwork is not embedded.',
           'static constexpr UnitDefinition Definitions[] = {']
    for record in records:
        values=', '.join((str(value)+'u') if field in INTEGER_FIELDS else (repr(value)+'f') for field,value in record['fields'].items())
        lines.append(f'    {{0x{record["parameter_key"]:08x}u, {record["faction_slot"]}, "{record["parameter_symbol"]}", {values}}},')
    lines.append('};\n')
    (generated/'NativeUnits.inl').write_text('\n'.join(lines),encoding='utf-8')
    print(json.dumps({'parameter_families':len(records)//3,'faction_records':len(records),
                      'unresolved_symbols':len(unresolved),'known_fields':len(FIELDS),'native_crc_table_verified':True}))
    for name in ['GunTank_UnitParams','GunTankTurret_UnitParams','TankBullet_UnitParams','BasicHandArm_UnitParams']:
        print(json.dumps(next((r for r in records if r['parameter_symbol']==name and r['faction_slot']==0),{'not_found':name})))

if __name__=='__main__':main()
