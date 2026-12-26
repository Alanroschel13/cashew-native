"""Check the 1.3.2 shadow option with the native option reader and synthetic buffers."""
import ctypes
import subprocess
import tempfile
import unittest
from pathlib import Path


class Shadows(unittest.TestCase):
    def test_profiles(self):
        root = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / 'check.so'
            subprocess.run(['cc', '-shared', '-fPIC', '-I', str(root / 'engine/host'), '-x', 'c', '-', '-o', str(lib)],
                           input=b'#include "option_patch.h"\nint run(char *s, char *id, uint8_t *p, unsigned n) {return dm_option_patch(s,id,p,n);}', check=True)
            apply = ctypes.CDLL(str(lib)).run
            for game, delta in [('0100ABF008968000', -48), ('01008DB008C2C000', 0)]:
                lines = (root / 'games' / game / 'game.tsv').read_text().splitlines()
                build = next(x.split('main=')[1].split('\t')[0] for x in lines if x.startswith('build\tv458752\t1.3.2\t'))
                rows = [x.split('\t')[2:] for x in lines if x.startswith('option_patch\tDM_CASHEW_LIGHT_SHADOWS\t')]
                spec = ';'.join(','.join([bid, 'm' + off, before, after]) for bid, off, before, after in rows).encode()
                offsets = [i + delta for i in [0xf67d38, 0xf67d40, 0xf56108, 0xf56110, 0xf52930, 0xf52934]]
                self.assertEqual([int(row[1], 16) for row in rows], offsets)
                n = max(offsets) + 4
                data = ctypes.create_string_buffer(n)
                before = [0x321603e8, 0xd2808008] * 2 + [0x7100043f, 0x5400010b]
                after = [0x52804008, 0xd2804008] * 2 + [0x52800021, 0xd503201f]
                for i, word in zip(offsets, before):
                    data[i:i+4] = word.to_bytes(4, 'little')
                self.assertEqual(apply(spec, b'0'*32, data, n), 0)
                self.assertLess(apply(spec, build.encode(), data, n-1), 0)
                data[offsets[-1]] = 0
                self.assertLess(apply(spec, build.encode(), data, n), 0)
                data[offsets[-1]] = before[-1] & 255
                self.assertEqual(apply(spec, build.encode(), data, n), 6)
                self.assertEqual([int.from_bytes(data[i:i+4], 'little') for i in offsets], after)


if __name__ == '__main__':
    unittest.main()
