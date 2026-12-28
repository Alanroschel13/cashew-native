"""A PC keyboard as a controller (Settings > Controls > PC keyboard): the keys (KeyMap) on the JVM, the host's names in its map, and where the game takes
its keys. The JVM part is skipped without a JDK."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
JAVA = REPO / 'app/src/main/java/dev/peanuts'
CTL = JAVA / 'controllers'
TEST = REPO / 'app/src/jvmtest/java/dev/peanuts/controllers/KeyMapJvmTest.java'


def read(p):
    return p.read_text(encoding='utf-8')


class Source(unittest.TestCase):
    def test_host_knows_the_map(self):
        """HOST_MAP names every pad button the host has, each one once"""
        host = read(REPO / 'engine/host/android/input_map.c')
        names = lambda var: re.findall(r'"([A-Z0-9_]+)"', re.search(var + r'\[[^\]]*\] = \{(.*?)\};', host, re.S).group(1))
        spec = ''.join(re.findall(r'"([^"]*)"', re.search(r'HOST_MAP = (.*?);', read(CTL / 'KeyMap.java'), re.S).group(1)))
        pairs = [p.split('=') for p in spec.split(',')]
        self.assertEqual(sorted(p[1] for p in pairs), sorted(names('nxin_switch_names')))
        self.assertLessEqual({p[0] for p in pairs}, set(names('nxin_src_names')))

    def test_drawing_has_every_usual_key(self):
        usual = {int(n) for n in re.search(r'DEFAULT = \{([^}]*)\}', read(CTL / 'KeyMap.java')).group(1).split(',')}
        view = read(CTL / 'KeyboardView.java')
        drawn = {int(n) for n in re.findall(r'(?<![\d.])(\d+), [\d.]+f?(?=[,}])', view)}
        self.assertLessEqual(usual, drawn)

    def test_game(self):
        game = read(JAVA / 'app/GameActivity.java')
        self.assertIn('getCurrentFocus().onCheckIsTextEditor()', game, 'a text field gets what is typed')
        self.assertIn('if (keyboard != null) keyboard.release();', game, 'no key stays held when the window loses the focus')
        self.assertIn('if (keyboard != null) keyboard.load(this);', game, 'changes reach a running game')
        self.assertIn('if (id == KeyboardPad.ID) { Native.deviceSetup(id, dev.peanuts.controllers.KeyMap.HOST_MAP', game)
        self.assertIn('if (device == KeyboardPad.ID) return PadPanel.confirmBack(dev.peanuts.controllers.KeyMap.HOST_MAP, 0);', read(JAVA / 'app/InGamePanel.java'))
        ids = [int(re.search(p, read(JAVA / f'app/{f}.java')).group(1), 16) for f, p in (('KeyboardPad', r'ID = (0x\w+)'), ('UsbPad', r'ID_BASE = (0x\w+)'))]
        self.assertLess(ids[0], ids[1], "not a USB controller's id")

    def test_page(self):
        self.assertIn('ControllersActivity.openKeyboard(this)', read(JAVA / 'app/MainActivity.java'))
        self.assertIn('all.addView(item("PC keyboard"', read(CTL / 'ControllersActivity.java'), 'also over a game')
        for f in ('KeyMap', 'PcKeyboard', 'KeyboardView'):
            for s in re.findall(r'"((?:[^"\\]|\\.)*)"', read(CTL / f'{f}.java')):
                for bad in ('\u2014', '\u2013', '\u00b7', '...', '\u2026', '!'):
                    self.assertNotIn(bad, s, f'{f}: "{s}" (UI-RULES.md)')


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class Jvm(unittest.TestCase):
    def test_keys(self):
        with tempfile.TemporaryDirectory() as d:
            c = subprocess.run(['javac', '-Xlint:all', '-Werror', '-encoding', 'UTF-8', '-d', d, str(CTL / 'KeyMap.java'), str(TEST)], capture_output=True, text=True)
            self.assertEqual(c.returncode, 0, c.stderr)
            r = subprocess.run(['java', '-cp', d, 'dev.peanuts.controllers.KeyMapJvmTest'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertEqual(r.stdout.strip(), 'ok')


if __name__ == '__main__':
    unittest.main()
