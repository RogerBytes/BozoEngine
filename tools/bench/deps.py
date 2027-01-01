"""(01/01/2027, Harry: the bench checks its own dependencies) What the bench needs from the system, checked at the start
of each tool: what it fetches itself (the build image, its PCSX2, Proton and umu) is not listed here.

  Python 3.11 or newer    the bench's tools (the standard library only)
  Docker                  the game's build (ghcr.io/rogerbytes/sc3-bench-build), its daemon reachable
  Git                     the trees the build is made from
  pactl (PipeWire or PulseAudio)   the game's sound, recorded for the comparison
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
    print('the bench\'s dependencies: all there (Python, Docker, Git, pactl)', flush=True)


if __name__ == '__main__':
    check()
