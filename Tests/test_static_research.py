"""Parser tests use synthetic fixtures only, never execute an original image."""
import importlib.util
from pathlib import Path
import struct
import unittest

def load(name):
    path=Path(__file__).resolve().parents[1]/'Tools/Research'/f'{name}.py'
    spec=importlib.util.spec_from_file_location(name,path)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

tbd=load('tbd_structure')
pe=load('static_inventory')

def fixture():
    chunks=[]
    for tag in ('TYPE','IMPT','EXPT','OFFS'):
        body=struct.pack('<II',1,0) if tag=='OFFS' else struct.pack('<III',1,123,0)
        body+=bytes(32)
        chunks.append(tag.encode()+struct.pack('<I',len(body))+body)
    chunks.append(b'DATA'+struct.pack('<I',4)+bytes(4))
    body=b'TBDF'+b''.join(chunks)
    return b'RIFF'+struct.pack('<I',len(body))+body

class ResearchTests(unittest.TestCase):
    def test_decode_tables(self):
        result=tbd.decode(fixture())
        self.assertEqual(result['chunks'][0]['records'],[{'key':123,'data_offset':0}])
        self.assertEqual(result['chunks'][3]['record_count'],1)

    def test_truncations(self):
        data=fixture()
        for length in range(len(data)):
            with self.assertRaises(ValueError):tbd.decode(data[:length])

    def test_bad_counts_offsets_and_padding(self):
        for offset in (20,28,32):
            data=bytearray(fixture());data[offset]=255
            with self.assertRaises(ValueError):tbd.decode(data)

    def test_reject_non_pe_and_truncations(self):
        for data in (b'',b'MZ',bytes(200),b'MZ'+bytes(198)):
            with self.assertRaises(ValueError):pe.pe_metadata(data)

    def test_minimal_pe32(self):
        data=bytearray(1024);data[:2]=b'MZ';struct.pack_into('<I',data,0x3c,64)
        data[64:68]=b'PE\0\0';struct.pack_into('<H',data,68,332)
        struct.pack_into('<H',data,70,1);struct.pack_into('<H',data,84,96)
        struct.pack_into('<H',data,88,0x10b)
        section=88+96;data[section:section+5]=b'.text'
        struct.pack_into('<IIII',data,section+8,16,4096,16,512)
        result=pe.pe_metadata(data)
        self.assertEqual(result['machine'],332)
        self.assertEqual(result['sections'][0]['file_offset'],512)
        struct.pack_into('<I',data,section+16,9999)
        with self.assertRaises(ValueError):pe.pe_metadata(data)

if __name__=='__main__':unittest.main()
