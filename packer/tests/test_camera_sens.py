"""DM_CAMERA_SENS (engine/host/hle_hid.c cam_scale): the right stick's factor keeps the direction, stops at the stick's end and leaves 1 and a centred stick alone."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

HID = Path(__file__).resolve().parents[2] / 'engine/host/hle_hid.c'
CC = shutil.which('clang') or shutil.which('cc')


@unittest.skipUnless(CC, 'needs a C compiler')
class CameraSens(unittest.TestCase):
    def run_c(self, env, x, y):
        s = HID.read_text(encoding='utf-8')
        body = s[s.index('static _Atomic float g_cam_sens'):s.index('static void fill(NpadState')]
        with tempfile.TemporaryDirectory() as d:
            src = Path(d) / 'c.c'
            src.write_text('#include <math.h>\n#include <pthread.h>\n#include <stdatomic.h>\n#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n' + body +
                           '\nint main(int c, char **v) { int32_t x = atoi(v[1]), y = atoi(v[2]); (void)c; cam_scale(&x, &y); printf("%d %d", x, y); }\n')
            subprocess.run([CC, '-std=gnu11', '-Wall', '-Werror', '-o', f'{d}/c', str(src), '-lm', '-lpthread'], check=True)
            r = subprocess.run([f'{d}/c', str(x), str(y)], env=env, check=True, capture_output=True, text=True)
        return tuple(map(int, re.findall(r'-?\d+', r.stdout)))

    def test_scale(self):
        self.assertEqual(self.run_c({}, 1000, -2000), (1000, -2000), 'off')
        self.assertEqual(self.run_c({'DM_CAMERA_SENS': '0.5'}, 1000, -2000), (500, -1000))
        self.assertEqual(self.run_c({'DM_CAMERA_SENS': '2'}, 1000, -2000), (2000, -4000))
        self.assertEqual(self.run_c({'DM_CAMERA_SENS': '2'}, 0, 0), (0, 0))
        self.assertEqual(self.run_c({'DM_CAMERA_SENS': '2'}, 32767, 0), (32767, 0), 'the end stays the end')
        x, y = self.run_c({'DM_CAMERA_SENS': '2'}, 24000, -18000)
        self.assertLessEqual(x * x + y * y, 32769 ** 2)
        self.assertAlmostEqual(x / -y, 24 / 18, 2)


if __name__ == '__main__':
    unittest.main()
