"""(01/01/2027, Harry: the bench checks its own dependencies) What the bench needs from the system, checked at the start
of each tool: what it fetches itself (the build image, its PCSX2, Proton and umu) is not listed here.

  Python 3.11 or newer    the bench's tools (the standard library only)
  Docker                  the game's build (the engine's docker-windows-build image), its daemon reachable
  Git                     the trees the build is made from
  pactl (PipeWire or PulseAudio)   the game's sound, recorded for the comparison
  uinput (/dev/uinput writable)    the bench's virtual controller (vpad.py)
"""
import shutil
import subprocess
import sys

_checked = False


def missing():
    """The dependencies that are not there, each with what to install."""
    out = []
    if sys.version_info < (3, 11):
        out.append(f'Python 3.11 or newer (this one is {sys.version.split()[0]})')
    if not shutil.which('docker'):
        out.append('Docker (the game is built in its container): install docker, then start its service')
    else:
        try:
            ok = subprocess.run(['docker', 'info'], capture_output=True, timeout=60).returncode == 0
        except (OSError, subprocess.TimeoutExpired):
            ok = False
        if not ok:
            out.append('Docker\'s service not reachable: start it (systemctl start docker) and let this user use it '
                       '(the docker group)')
    if not shutil.which('git'):
        out.append('Git')
    if not shutil.which('pactl'):
        out.append('pactl (PipeWire\'s pipewire-pulse or PulseAudio: the game\'s sound is recorded)')
    # (01/01/2027, Harry) the virtual controller (vpad.py): the kernel's uinput, writable by this user
    import os
    if not os.access('/dev/uinput', os.W_OK):
        out.append('the virtual controller: /dev/uinput ' + ('missing (the uinput module not loaded)'
                   if not os.path.exists('/dev/uinput') else 'not writable by this user'))
    # (01/01/2027, B037-B042: the NVIDIA driver updated on the disk, the PC not restarted: the kernel's 620.73.04 and the
    # system's libraries 620.85.02, every OpenGL context refused outside Flatpak) the driver loaded and the one installed
    try:
        import re
        loaded = re.search(r'Kernel Module.*?\s(\d+\.\d+(?:\.\d+)?)\s', open('/proc/driver/nvidia/version').read()).group(1)
        installed = subprocess.run(['modinfo', '-F', 'version', 'nvidia'], capture_output=True, text=True,
                                   timeout=30).stdout.strip()
        if loaded and installed and loaded != installed:
            out.append(f'the PC restarted: its NVIDIA driver was updated to {installed} but {loaded} is still the one '
                       'loaded (OpenGL refused until then)')
    except (OSError, AttributeError, subprocess.SubprocessError):
        pass
    return out


def check():
    """Stops with the list of what to install when a dependency is missing; once per process."""
    global _checked
    if _checked:
        return
    gone = missing()
    if gone:
        raise SystemExit('the bench needs: ' + '; '.join(gone))
    _checked = True
    print('the bench\'s dependencies: all there (Python, Docker, Git, pactl, uinput)', flush=True)


if __name__ == '__main__':
    check()
