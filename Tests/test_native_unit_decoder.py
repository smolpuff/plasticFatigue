import importlib.util
from pathlib import Path
import struct
import unittest

path=Path(__file__).resolve().parents[1]/'Tools/Research/decode_unit_params.py'
spec=importlib.util.spec_from_file_location('decode_unit_params',path)
decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)

class NativeDecoderTests(unittest.TestCase):
    def test_crc_vectors(self):
        self.assertEqual(decoder.native_crc('CTbdValidate'),0x016b79b8)
        self.assertEqual(decoder.native_crc('GunTank_UnitParams'),0x3c853995)

    def test_three_factions_and_offsets(self):
        data=bytearray(3*decoder.STRIDE)
        for faction in range(3):
            for index,(field, (offset,proof)) in enumerate(decoder.FIELDS.items()):
                fmt='<I' if field in decoder.INTEGER_FIELDS else '<f'
                value=faction*100+index if fmt=='<I' else faction*100+index+0.5
                struct.pack_into(fmt,data,faction*decoder.STRIDE+offset,value)
        key=decoder.native_crc('Synthetic_UnitParams')
        records,missing=decoder.decode_records(data,[{'key':key,'data_offset':0}],['Synthetic_UnitParams','Absent_UnitParams'])
        self.assertEqual(len(records),3);self.assertEqual(missing,['Absent_UnitParams'])
        for faction,record in enumerate(records):
            self.assertEqual(record['faction_slot'],faction)
            self.assertEqual(record['fields']['initial_health'],faction*100+1.5)
            self.assertEqual(record['fields']['base_manpower'],faction*100+7.5)
            self.assertEqual(record['fields']['pointer_capabilities'],faction*100+9)

    def test_reject_short_array_and_ambiguous_binding(self):
        binding={'key':decoder.native_crc('Synthetic_UnitParams'),'data_offset':0}
        with self.assertRaises(ValueError):decoder.decode_records(bytes(3*decoder.STRIDE-1),[binding],['Synthetic_UnitParams'])
        with self.assertRaises(ValueError):decoder.decode_records(bytes(3*decoder.STRIDE),[binding,binding],['Synthetic_UnitParams'])

    def test_reject_nonfinite_fields(self):
        data=bytearray(3*decoder.STRIDE);struct.pack_into('<f',data,0,float('nan'))
        with self.assertRaises(ValueError):decoder.decode_records(data,[{'key':decoder.native_crc('Synthetic_UnitParams'),'data_offset':0}],['Synthetic_UnitParams'])

if __name__=='__main__':unittest.main()
