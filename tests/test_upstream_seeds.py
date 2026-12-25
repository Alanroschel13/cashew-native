"""scripts/upstream_seeds.py: a seed is taken from an APK or a kit only with the SHA-256 the release table names."""
import hashlib
import io
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import upstream_seeds as U  # noqa: E402

A, B = '0100000000000001', '0100000000000002'


class Seeds(unittest.TestCase):
    def test_only_the_recorded_bytes(self):
        f = io.BytesIO()
        with zipfile.ZipFile(f, 'w') as z:
            z.writestr(f'assets/profiles/{A}.seed', b'good')
            z.writestr(f'assets/profiles/{B}.seed', b'other')
            z.writestr('assets/profiles/0100000000000003.seed', b'not asked for')
        want = {A: hashlib.sha256(b'good').hexdigest(), B: hashlib.sha256(b'wanted').hexdigest()}
        with tempfile.TemporaryDirectory() as d:
            U.take(f, want, Path(d))
            self.assertEqual([p.name for p in Path(d).iterdir()], [f'{A}.seed'])
        self.assertEqual(list(want), [B])


if __name__ == '__main__':
    unittest.main()
