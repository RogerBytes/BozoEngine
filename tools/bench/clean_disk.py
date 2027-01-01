"""The bench's disk use cut down at once (19/12, Harry: the disk full): the runs' folder pruned as before each run, but
with every age limit at zero (the newest run folders, the port's cached passes and each record's two newest checkpoint
folders kept), then the old folders of the bench's first days (runs/2026121*). Sizes before and after printed."""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay  # noqa: E402
import replay_common  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
runs_root = os.path.join(here, 'runs')


def size(path):
    total = 0
    for root, _, files in os.walk(path):
        for f in files:
            try:
                total += os.path.getsize(os.path.join(root, f))
            except OSError:
                pass
    return total


free0 = shutil.disk_usage(here).free
print(f'free before: {free0 / 2**30:.1f} GB; runs: {size(runs_root) / 2**30:.1f} GB', flush=True)
replay_common.PRUNE_HOURS = 0  # (02/01/2027, M2d) the settings read by prune_runs, in replay_common
replay_common.RAM_MINUTES = 10  # a test running now keeps its own
for game in os.listdir(runs_root):
    path = os.path.join(runs_root, game)
    if os.path.isdir(path) and not game[:1].isdigit():
        replay.prune_runs(path)
for f in os.listdir(runs_root):
    path = os.path.join(runs_root, f)
    if os.path.isdir(path) and f[:1].isdigit():
        shutil.rmtree(path, ignore_errors=True)
free1 = shutil.disk_usage(here).free
print(f'free after: {free1 / 2**30:.1f} GB ({(free1 - free0) / 2**30:.1f} GB freed); runs: {size(runs_root) / 2**30:.1f} GB')
for game in os.listdir(runs_root):
    path = os.path.join(runs_root, game)
    if os.path.isdir(path):
        print(f'  {game}: {size(path) / 2**30:.1f} GB (checkpoints {size(os.path.join(path, "checkpoints")) / 2**30:.1f} GB)')
