"""Boundary tests use synthetic JSON only, never original game files."""
import importlib.util,json,unittest
from pathlib import Path
p=Path(__file__).resolve().parents[1]/'Tools/VM/import_inventory.py'
s=importlib.util.spec_from_file_location('intake',p);m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
class Intake(unittest.TestCase):
 def sample(self):return {'schema':'mf.file-inventory.v1','collected_utc':'2026-11-01T06:00:00.000Z','vm_product':'VirtualBox','files':[{'relative_path':'sample.exe','bytes':123,'sha256':'a'*64}]}
 def reject(self,j):
  with self.assertRaises((ValueError,UnicodeError)):m.validate(json.dumps(j).encode())
 def test_metadata(self):self.assertEqual(m.validate(json.dumps(self.sample()).encode())['files'][0]['bytes'],123)
 def test_payload(self):
  with self.assertRaises((ValueError,UnicodeError)):m.validate(b'MZ'+b'\0'*1024)
 def test_embedded_payload(self):j=self.sample();j['files'][0]['payload']='TVqQ';self.reject(j)
 def test_traversal(self):j=self.sample();j['files'][0]['relative_path']='../game.exe';self.reject(j)
 def test_absolute(self):j=self.sample();j['files'][0]['relative_path']='C:/game.exe';self.reject(j)
 def test_duplicate(self):j=self.sample();j['files'].append(dict(j['files'][0]));self.reject(j)
 def test_oversize(self):
  with self.assertRaises(ValueError):m.validate(b' '* (m.MAX_BYTES+1))
if __name__=='__main__':unittest.main()
