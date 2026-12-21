"""The bench's own PCSX2 fetched (20/12/2026): the newest AppImage GitHub built from RogerBytes/pcsx2's bench-pine
branch, through nightly.link (a public repository's build artifacts without a GitHub sign-in), unpacked to
pcsx2/pcsx2-bench.AppImage next to this script; the bench uses it when it is there (probe.py), the stock AppImage
(~/AppImages/pcsx2.appimage) otherwise. --sha SHA: that build's, not the newest."""
import argparse
import io
import time
import os
import re
import stat
import sys
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
# (21/12) its own repository, not a fork: GitHub stopped a fork's workflows by itself ("to reduce wasted compute")
REPO = 'RogerBytes/pcsx2-bench'
LISTING = f'https://nightly.link/{REPO}/workflows/linux_build_matrix.yml/bench-pine'


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'sc3-bench'}), timeout=300) as r:
        return r.read()


RELEASE = f'https://github.com/{REPO}/releases/latest/download/'  # the newest build's release (20/12)


def update_release(tag=None):
    """(20/12: nightly.link answering 500 for a while, the new build never fetched) the bench-latest release's asset
    (CI publishes each bench-pine AppImage there): its commit read from pcsx2-bench.sha, the AppImage downloaded when
    it is a new one. A line for the report, or None when the release is not reachable."""
    try:
        base = RELEASE if tag is None else f'https://github.com/{REPO}/releases/download/{tag}/'
        sha_now = get(base + 'pcsx2-bench.sha').decode().strip()
    except OSError:
        return None
    out = os.path.join(HERE, 'pcsx2', 'pcsx2-bench.AppImage')
    source = os.path.join(HERE, 'pcsx2', 'source.txt')
    tag = f'release {sha_now}'
    try:
        if os.path.isfile(out) and open(source).read().strip() == tag:
            return f"the bench's PCSX2: already the newest (bench-pine {sha_now[:9]})"
    except OSError:
        pass
    try:
        data = get(base + 'pcsx2-bench.AppImage')
    except OSError as e:
        return f"the bench's PCSX2: the release's AppImage not downloaded ({e}), the one there kept"
    os.makedirs(os.path.join(HERE, 'pcsx2'), exist_ok=True)
    tmp = out + '.part'
    with open(tmp, 'wb') as fh:
        fh.write(data)
    os.chmod(tmp, os.stat(tmp).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    os.replace(tmp, out)
    with open(source, 'w') as fh:
        fh.write(tag + '\n')
    return f"the bench's PCSX2 updated: bench-pine {sha_now[:9]} ({len(data) // (1 << 20)} MB, from its release)"


def update(run=None, sha=None):
    """The newest AppImage of bench-pine (or of a run / commit) put in place if it is not the one already there;
    returns a line for the report. A failure to reach the builds keeps the AppImage already there."""
    if not run:
        # (20/12) the release: bench-latest, or a build's own (bench-<commit>, its first 9 digits) for --sha
        line = update_release(f'bench-{sha[:9]}' if sha else None)
        if line is not None:
            return line
    listing = f'https://nightly.link/{REPO}/actions/runs/{run}' if run else LISTING
    page, err = None, None
    for attempt in range(4):  # (20/12, 999990: nightly.link answered 500 once, the old AppImage kept) tried again
        try:
            page = get(listing).decode(errors='replace')
            break
        except OSError as e:
            err = e
            time.sleep(5 * (attempt + 1))
    if page is None:
        return f"the bench's PCSX2: its builds not reached ({err}), the one there kept"
    links = re.findall(r'href="(https://nightly\.link/[^"]*appimage[^"]*\.zip)"', page, re.I)
    if sha:
        links = [l for l in links if sha[:7] in l]
    if not links:
        return f"the bench's PCSX2: no AppImage build found at {listing}, the one there kept"
    url = links[0]
    source = os.path.join(HERE, 'pcsx2', 'source.txt')
    out = os.path.join(HERE, 'pcsx2', 'pcsx2-bench.AppImage')
    try:
        if os.path.isfile(out) and open(source).read().strip() == url:
            return f"the bench's PCSX2: already the newest ({url.rsplit('/', 1)[-1]})"
    except OSError:
        pass
    data = get(url)
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        name = next((n for n in z.namelist() if n.lower().endswith('.appimage')), None)
        if not name:
            return f"the bench's PCSX2: no .AppImage in {url}, the one there kept"
        os.makedirs(os.path.join(HERE, 'pcsx2'), exist_ok=True)
        tmp = out + '.part'
        with open(tmp, 'wb') as fh:
            fh.write(z.read(name))
        os.chmod(tmp, os.stat(tmp).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        os.replace(tmp, out)
    with open(source, 'w') as fh:
        fh.write(url + '\n')
    return f"the bench's PCSX2 updated: {name} ({os.path.getsize(out) // (1 << 20)} MB)"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sha', help='a commit of bench-pine (its first 7 characters)')
    p.add_argument('--run', help="a build's run id (its page: github.com/RogerBytes/pcsx2-bench/actions/runs/ID)")
    args = p.parse_args()
    listing = f'https://nightly.link/{REPO}/actions/runs/{args.run}' if args.run else LISTING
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
