"""The bench's own PCSX2 (RogerBytes/pcsx2-bench: PCSX2's stable release with the bench's commits on top, built by
GitHub and published as releases). (01/01/2027, M2) the bench uses one release, named in pcsx2_version.txt next to this
script, never the newest by itself: a new one is adopted by hand (--use), after a non-regression test.

  fetch_pcsx2.py              the pinned release's AppImage put in place (pcsx2/pcsx2-bench.AppImage) if it is not there
  fetch_pcsx2.py --list       the releases there are (the pinned one marked)
  fetch_pcsx2.py --use TAG    that release fetched and pinned (pcsx2_version.txt)

A release is named bench-<PCSX2 version>-<commit> (master and stable/* of pcsx2-bench), or bench-<commit> (the old
bench-pine builds). --pcsx2-version in replay.py takes a tag, or a commit's first 9 digits (bench-<commit>), for one test
without changing the pin."""
import argparse
import json
import os
import stat
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
# (21/12) its own repository, not a fork: GitHub stopped a fork's workflows by itself ("to reduce wasted compute")
REPO = 'RogerBytes/pcsx2-bench'
PIN = os.path.join(HERE, 'pcsx2_version.txt')
OUT = os.path.join(HERE, 'pcsx2', 'pcsx2-bench.AppImage')
SOURCE = os.path.join(HERE, 'pcsx2', 'source.txt')


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'sc3-bench'}), timeout=300) as r:
        return r.read()


def pinned():
    """The release the bench uses (pcsx2_version.txt), None when there is none."""
    try:
        for line in open(PIN, encoding='utf-8'):
            line = line.strip()
            if line and not line.startswith('#'):
                return line
    except OSError:
        pass
    return None


def tag_of(version):
    """A tag from --pcsx2-version: a tag as is, or a commit (its first 9 digits: the old bench-<commit> releases)."""
    if not version:
        return pinned()
    return version if version.startswith('bench-') else f'bench-{version[:9]}'


def update(run=None, sha=None):
    """The release's AppImage put in place when it is not the one already there (the pinned release, or the one
    --pcsx2-version names); a line for the report. A failure to reach it keeps the AppImage already there. (run: no
    longer used, the builds are all releases.)"""
    tag = tag_of(sha)
    if not tag:
        return "the bench's PCSX2: no release pinned (fetch_pcsx2.py --use TAG), the one there kept"
    base = f'https://github.com/{REPO}/releases/download/{tag}/'
    try:
        sha_now = get(base + 'pcsx2-bench.sha').decode().strip()
    except OSError as e:
        return f"the bench's PCSX2: release {tag} not reached ({e}), the one there kept"
    # source.txt keeps its old form ("release <commit>"): the references are kept by that commit (replay.py)
    mark = f'release {sha_now}'
    try:
        if os.path.isfile(OUT) and open(SOURCE).read().strip() == mark:
            return f"the bench's PCSX2: {tag} (already there)"
    except OSError:
        pass
    try:
        data = get(base + 'pcsx2-bench.AppImage')
    except OSError as e:
        return f"the bench's PCSX2: {tag}'s AppImage not downloaded ({e}), the one there kept"
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    tmp = OUT + '.part'
    with open(tmp, 'wb') as fh:
        fh.write(data)
    os.chmod(tmp, os.stat(tmp).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    os.replace(tmp, OUT)
    with open(SOURCE, 'w') as fh:
        fh.write(mark + '\n')
    return f"the bench's PCSX2 now {tag} ({len(data) // (1 << 20)} MB)"


def releases():
    """The releases of pcsx2-bench, newest first: (tag, date, title)."""
    out = []
    for page in range(1, 6):
        batch = json.loads(get(f'https://api.github.com/repos/{REPO}/releases?per_page=100&page={page}'))
        out += [(r['tag_name'], (r.get('published_at') or '')[:16].replace('T', ' '), r.get('name') or '') for r in batch]
        if len(batch) < 100:
            break
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--list', action='store_true', help='the releases there are, the pinned one marked')
    p.add_argument('--use', metavar='TAG', help='that release fetched and pinned (pcsx2_version.txt)')
    args = p.parse_args()
    if args.list:
        now = pinned()
        for tag, date, title in releases():
            print(f"{'*' if tag == now else ' '} {tag:32} {date}  {title}")
        print(f'(* the pinned one: {now or "none"})')
        return
    if args.use:
        line = update(sha=args.use)
        print(line)
        if 'not reached' in line or 'not downloaded' in line:
            sys.exit(1)
        with open(PIN, 'w', encoding='utf-8') as fh:
            fh.write('# the PCSX2 release the bench uses (fetch_pcsx2.py --list, --use TAG)\n' + tag_of(args.use) + '\n')
        print(f'pinned: {tag_of(args.use)}')
        return
    print(update())


if __name__ == '__main__':
    main()
