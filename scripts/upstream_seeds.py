#!/usr/bin/env python3
"""The release prewarm seeds of release/prewarm-sha256.tsv, taken from Cashew Native's published releases (peanuts-docs/development/release-and-kits.md, Release
prewarm inputs): they are not in the repository. A seed is kept only with the SHA-256 the table names, whatever file it came from. Build kits
(kit-<title ID>-<hash>.zip) are read first, being small, then the APKs, newest release first.
Usage: upstream_seeds.py <out dir>   writes <title ID>.seed files; exit 1 names the ones no release has. GH_TOKEN, if set, is used for GitHub's API only."""
import hashlib
import json
import os
import re
import sys
import tempfile
import urllib.request
import zipfile
from pathlib import Path

API = 'https://api.github.com/repos/Alanroschel13/cashew-native/releases'
TABLE = Path(__file__).resolve().parents[1] / 'release/prewarm-sha256.tsv'


def api(url):
    req = urllib.request.Request(url, headers={'Accept': 'application/vnd.github+json'})
    if os.environ.get('GH_TOKEN'): req.add_unredirected_header('Authorization', 'Bearer ' + os.environ['GH_TOKEN'])
    with urllib.request.urlopen(req, timeout=60) as r: return json.load(r)


def pages(url):
    for n in range(1, 21):
        rows = api(f'{url}?per_page=100&page={n}')
        yield from rows
        if len(rows) < 100: return


def take(archive, want, out):
    """The seeds of one APK or kit whose bytes are a wanted title's: written to out and taken off want"""
    with zipfile.ZipFile(archive) as z:
        for info in z.infolist():
            m = re.fullmatch(r'(?:.*/)?([0-9A-F]{16})\.seed', info.filename)
            if not m or m[1] not in want or info.file_size > 64 << 20: continue
            b = z.read(info)
            if hashlib.sha256(b).hexdigest() == want[m[1]]:
                (out / f'{m[1]}.seed').write_bytes(b)
                del want[m[1]]


def main(out):
    out = Path(out); out.mkdir(parents=True, exist_ok=True)
    want = dict(line.split('\t')[:2] for line in TABLE.read_text(encoding='utf-8').splitlines() if line)
    total, kits, apks = len(want), [], []
    for rel in pages(API):
        for a in pages(f"{API}/{rel['id']}/assets"):
            name = a['name']
            if m := re.fullmatch(r'kit-([0-9A-F]{16})-[0-9a-f]+\.zip', name): kits.append((m[1], name, a['browser_download_url']))
            elif name.endswith('.apk'): apks.append((None, name, a['browser_download_url']))
    print(f'{len(kits)} kits and {len(apks)} APKs published', flush=True)
    for title, name, url in kits + apks[:6]:
        if not want: break
        if title and title not in want: continue
        with tempfile.TemporaryFile() as f:
            with urllib.request.urlopen(url, timeout=120) as r:
                while b := r.read(1 << 20): f.write(b)
            take(f, want, out)
        print(f'{name}: {total - len(want)} of {total} seeds', flush=True)
    if want: sys.exit('no published file has these seeds: ' + ' '.join(sorted(want)))


if __name__ == '__main__':
    if len(sys.argv) != 2: sys.exit(__doc__)
    main(sys.argv[1])
