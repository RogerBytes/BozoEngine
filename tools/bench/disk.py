"""The bench's disk, read only (02/01/2027, M5): the free space of the disk the bench is on, and the biggest folders of
its runs/ (two levels down). Nothing deleted (clean_disk.py deletes)."""
import os
import shutil

here = os.path.dirname(os.path.abspath(__file__))
runs = os.path.join(here, 'runs')


def size(path):
    total = 0
    for root, _, files in os.walk(path):
        for f in files:
            try:
                total += os.path.getsize(os.path.join(root, f))
            except OSError:
                pass
    return total


u = shutil.disk_usage(here)
print(f'disk: {u.free / 2**30:.1f} GB free of {u.total / 2**30:.1f} GB ({u.used / u.total * 100:.0f} % used)')
rows = []
if os.path.isdir(runs):
    for game in os.listdir(runs):
        g = os.path.join(runs, game)
        if not os.path.isdir(g):
            continue
        for d in os.listdir(g):
            p = os.path.join(g, d)
            if os.path.isdir(p):
                rows.append((size(p), os.path.relpath(p, here)))
rows.sort(reverse=True)
# (02/01/2027) the bench's whole folder: each folder at its top, and those of cross/ and runtime/
top = []
for base in (here, os.path.join(here, 'cross'), os.path.join(here, 'runtime')):
    if os.path.isdir(base):
        for d in os.listdir(base):
            p = os.path.join(base, d)
            if os.path.isdir(p) and not os.path.islink(p) and p not in (os.path.join(here, 'cross'), os.path.join(here, 'runtime')):
                top.append((size(p), os.path.relpath(p, here)))
top.sort(reverse=True)
print(f'the bench: {size(here) / 2**30:.1f} GB; its folders:')
for s_, p_ in top[:25]:
    print(f'  {s_ / 2**30:7.2f} GB  {p_}')
print(f'runs: {sum(r[0] for r in rows) / 2**30:.1f} GB in {len(rows)} folder(s); the biggest:')
for s, p in rows[:15]:
    print(f'  {s / 2**30:7.2f} GB  {p}')
