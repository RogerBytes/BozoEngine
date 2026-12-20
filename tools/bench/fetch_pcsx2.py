"""The bench's own PCSX2 fetched (20/12/2026): the newest AppImage GitHub built from RogerBytes/pcsx2's bench-pine
branch, through nightly.link (a public repository's build artifacts without a GitHub sign-in), unpacked to
pcsx2/pcsx2-bench.AppImage next to this script; the bench uses it when it is there (probe.py), the stock AppImage
(~/AppImages/pcsx2.appimage) otherwise. --sha SHA: that build's, not the newest."""
import argparse
import io
import os
import re
import stat
import sys
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
LISTING = 'https://nightly.link/RogerBytes/pcsx2/workflows/linux_build_matrix.yml/bench-pine'


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'sc3-bench'}), timeout=300) as r:
        return r.read()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sha', help='a commit of bench-pine (its first 7 characters)')
    p.add_argument('--run', help="a build's run id (its page: github.com/RogerBytes/pcsx2/actions/runs/ID)")
    args = p.parse_args()
    listing = f'https://nightly.link/RogerBytes/pcsx2/actions/runs/{args.run}' if args.run else LISTING
    page = get(listing).decode(errors='replace')
    links = re.findall(r'href="(https://nightly\.link/[^"]*appimage[^"]*\.zip)"', page, re.I)
    if args.sha:
        links = [l for l in links if args.sha[:7] in l]
    if not links:
        raise SystemExit(f'no AppImage build found at {listing} (still building, or the build failed)')
    url = links[0]
    print(f'downloading {url}', flush=True)
    data = get(url)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        name = next((n for n in z.namelist() if n.lower().endswith('.appimage')), None)
        if not name:
            raise SystemExit(f'no .AppImage in {url}: {z.namelist()}')
        os.makedirs(os.path.join(HERE, 'pcsx2'), exist_ok=True)
        out = os.path.join(HERE, 'pcsx2', 'pcsx2-bench.AppImage')
        tmp = out + '.part'
        with open(tmp, 'wb') as fh:
            fh.write(z.read(name))
        os.chmod(tmp, os.stat(tmp).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        os.replace(tmp, out)
    with open(os.path.join(HERE, 'pcsx2', 'source.txt'), 'w') as fh:
        fh.write(url + '\n')
    print(f'the bench\'s PCSX2: {out} ({os.path.getsize(out) // (1 << 20)} MB, from {name})')


if __name__ == '__main__':
    main()
