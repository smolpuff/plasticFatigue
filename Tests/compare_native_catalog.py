"""Compare every C++-compiled field with decoded native metadata at float32 precision."""
import csv,json,struct
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
native=json.loads((ROOT/'Data/Original/unit-parameters.native.json').read_text())
compiled=list(csv.reader((ROOT/'Evidence/Tests/native-compiled-fields.csv').open()))
assert len(compiled)==len(native['records'])
fields=list(native['field_layout'])
count=0
for row,record in zip(compiled,native['records']):
    assert [int(row[0]),int(row[1]),row[2]]==[record['parameter_key'],record['faction_slot'],record['parameter_symbol']]
    assert len(row)==3+len(fields)
    for column,name in enumerate(fields,3):
        if native['field_layout'][name]['type']=='uint32':
            assert int(row[column])==record['fields'][name]
        else:assert struct.pack('<f',float(row[column]))==struct.pack('<f',record['fields'][name]),(record['parameter_symbol'],name)
        count+=1
registry=json.loads((ROOT/'Data/Original/entity-registry.native.json').read_text())
types=list(csv.reader((ROOT/'Evidence/Tests/native-compiled-types.csv').open()))
assert len(types)==len(registry['entries'])
for row,record in zip(types,registry['entries']):
    binding=record['parameter_binding']
    assert [int(row[0]),row[1],int(row[2])]==[record['native_class_key'],record['native_class'],binding['key'] if binding else 0]
result={'passed':True,'records':len(compiled),'fields_compared':count,'native_types_compared':len(types),'comparison':'Compiled remake values vs static original resource metadata; not original runtime'}
(ROOT/'Evidence/Tests/native-catalog-comparison.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps(result))
