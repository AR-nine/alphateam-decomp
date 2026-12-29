import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from pack import members


class ArchiveTest(unittest.TestCase):
    def test_index(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'test.pac'
            for name in (b'entry', b'../escape', b'X:stream', b'bad\\name'):
                start = 45 + len(name)
                header = struct.pack('<4sIIII', b'PACK', start + 3, 0, start, 1)
                record = name + b'\0' + struct.pack('<IIIQI', 0, start, 3, 0, 0)
                path.write_bytes(header + record + b'abc')
                if name == b'entry':
                    self.assertEqual(list(members(path)), [('entry', start, b'abc')])
                else:
                    with self.assertRaises(ValueError):
                        list(members(path))
            path.write_bytes(header + record)
            with self.assertRaises(ValueError):
                list(members(path))


if __name__ == '__main__':
    unittest.main()
