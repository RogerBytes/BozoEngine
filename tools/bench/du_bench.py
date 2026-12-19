"""Where the bench's disk goes (19/12): the 25 biggest folders of the runs (with what fills them), then the other places
the bench writes to (PCSX2's save states, the game's prefix, the VM)."""
import os
import sys

here = os.path.dirname(os.path.abspath(__file__))
home = os.path.expanduser('~')


def size(path):
    total = 0
    for root, _, files in os.walk(path):
        for f in files:
            try:
                total += os.path.getsize(os.path.join(root, f))
            except OSError:
                pass
    return total


runs = os.path.join(here, 'runs', 'sc3_pal')
rows = []
for f in os.listdir(runs):
    p = os.path.join(runs, f)
    if os.path.isdir(p) and f != 'checkpoints':
        subs = {s: size(os.path.join(p, s)) for s in os.listdir(p) if os.path.isdir(os.path.join(p, s))}
        files = sum(os.path.getsize(os.path.join(p, s)) for s in os.listdir(p) if os.path.isfile(os.path.join(p, s)))
        rows.append((sum(subs.values()) + files, f, subs, files))
rows.sort(reverse=True)
print(f'runs/sc3_pal: {len(rows)} folders, {sum(r[0] for r in rows) / 2**30:.1f} GB')
for total, f, subs, files in rows[:25]:
    detail = ', '.join(f'{s} {v / 2**30:.1f} GB' for s, v in sorted(subs.items(), key=lambda x: -x[1])[:3] if v > 2**27)
    print(f'  {total / 2**30:6.1f} GB  {f}  ({detail}{", files " + format(files / 2**30, ".1f") + " GB" if files > 2**27 else ""})')
for p in ('~/.var/app/net.pcsx2.PCSX2/config/PCSX2/sstates', '~/.var/app/net.pcsx2.PCSX2/config/PCSX2',
          '~/Games/soul-calibur-3', '~/.winboat', '~/sc3-movies', '~/.cache'):
    q = os.path.expanduser(p)
    if os.path.isdir(q):
        print(f'{size(q) / 2**30:7.1f} GB  {p}', flush=True)
