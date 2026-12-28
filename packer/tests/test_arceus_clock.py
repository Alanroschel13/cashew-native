"""Legends: Arceus's clock (the fpslocker_plan rows of games/01001F5010DFA000/game.tsv), run as the ARM64 code it is: a frame steps the game by the time that passed,
never less than the cap's period and never more than 1/15 s. Skipped without an ARM64 compiler and qemu (or an ARM64 host)."""
import platform
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CODE = r"""
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "fpslocker_plan.h"
static uint64_t tick; static uint64_t get_tick(void) { return tick; }
int main(int argc, char **argv) {
    static char rows[65536]; FILE *f = fopen(argv[1], "r"); assert(f); rows[fread(rows, 1, sizeof rows - 1, f)] = 0;
    static struct fpw_plan p; int n = fpw_plan_parse(rows, "aee8f150dda1b5a838806e1a5ea6827a", &p); assert(n > 0);
    const uint64_t size = 0x3980000; uint8_t *m = mmap(0, size + 0x8000, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(m != MAP_FAILED);
    for (unsigned i = 0; i < p.n; i++) if (strchr("mr", p.row[i].where)) memcpy(m + p.row[i].off, &p.row[i].expected, 4);
    assert(fpw_plan_apply(&p, m, size, size, size + 0x4000, 0) == n);
    uint32_t jump[4] = {0x58000050, 0xd61f0200}, ret = 0xd65f03c0; uint64_t to = (uint64_t)(uintptr_t)get_tick; memcpy(jump + 2, &to, 8);
    memcpy(m + 0x32a3020, jump, 16); memcpy(m + 0x2a7e738, &ret, 4); __builtin___clear_cache((char *)m, (char *)m + size + 0x8000);
    uint8_t *d = m + size + 0x4000; static uint32_t object[256]; void (*clock)(void *, void *) = (void (*)(void *, void *))(m + 0x2a7e734);
    const int caps[] = {30, 60, 120}; const double ms[] = {8.4, 16.7, 25, 32, 41, 200}; int bad = 0;
    for (int c = 0; c < 3; c++) {
        float least = 1.f / caps[c]; memcpy(d + 0x18, &least, 4); memset(d, 0, 8); tick = 1000; clock(0, object);
        for (int i = 0; i < 6; i++) {
            tick += (uint64_t)(ms[i] * 19200); clock(0, object);
            uint64_t ns; float passed; memcpy(&ns, m + 0x397e8d8, 8); memcpy(&passed, d + 0x14, 4);
            double limited = fmin(ms[i] / 1000, 1 / 15.), want = fmax(limited, 1. / caps[c]);
            if (fabs((double)ns - want * 1e9) > 200 || fabs(passed - limited) > 1e-6) { bad++; printf("cap %d, a frame of %.1f ms: the game steps %.2f ms\n", caps[c], ms[i], ns / 1e6); }
        }
    }
    return bad != 0;
}
"""


class ArceusClock(unittest.TestCase):
    def test_steps_by_the_time_that_passed(self):
        native = platform.machine() in ("aarch64", "arm64")
        cc = shutil.which("cc") if native else shutil.which("aarch64-linux-gnu-gcc")
        run = [] if native else [shutil.which("qemu-aarch64-static") or shutil.which("qemu-aarch64")]
        if not cc or None in run:
            self.skipTest("no ARM64 compiler and qemu here")
        lines = [x.split("\t") for x in (ROOT / "games/01001F5010DFA000/game.tsv").read_text(encoding="utf-8").splitlines() if x.startswith("fpslocker_plan\t")]
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            (d / "plan.txt").write_text(";".join(",".join(x[1:5]) for x in lines))
            (d / "clock.c").write_text(CODE)
            subprocess.run([cc, "-O1", "-static", "-I", str(ROOT / "engine/host"), str(d / "clock.c"), "-o", str(d / "clock"), "-lm"], check=True)
            r = subprocess.run(run + [str(d / "clock"), str(d / "plan.txt")], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


if __name__ == "__main__":
    unittest.main()
