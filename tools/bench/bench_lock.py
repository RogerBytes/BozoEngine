"""(01/01/2027, M2c/M2d: several tests at once) the bench's shared things taken by one test at a time: PCSX2 (its
settings, its PINE slot, the virtual pad), a build of the game, and each recording's measured files. A lock is a file
runs/locks/<name>.lock held with flock until released or until the test's process ends (the system frees it then, even
after a crash). A test alone never waits."""
import fcntl
import os
import time

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER = os.path.join(HERE, 'runs', 'locks')
_held = {}


def hold(name, say=None):
    """Taken until release(name) or the process's end; waits for another test holding it, saying so once."""
    if name in _held:
        return
    os.makedirs(FOLDER, exist_ok=True)
    fh = open(os.path.join(FOLDER, name + '.lock'), 'w')
    try:
        fcntl.flock(fh, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        started = time.monotonic()
        if say:
            say(f'waiting for {name}: another test has it')
        fcntl.flock(fh, fcntl.LOCK_EX)
        if say:
            say(f'{name} free after {time.monotonic() - started:.0f} s')
    _held[name] = fh


def hold_shared(name):
    """(01/01/2027) taken by many tests at once (a running port: the installed game), against hold(name) (a build that
    installs a new one): an install waits for every running port, a port started during an install waits for it."""
    if name in _held:
        return
    os.makedirs(FOLDER, exist_ok=True)
    fh = open(os.path.join(FOLDER, name + '.lock'), 'a')
    fcntl.flock(fh, fcntl.LOCK_SH)
    _held[name] = fh


def release(name):
    fh = _held.pop(name, None)
    if fh:
        fcntl.flock(fh, fcntl.LOCK_UN)
        fh.close()
