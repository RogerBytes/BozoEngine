"""(01/01/2027, Harry) The bench's own Proton and umu: the releases the bench pins, fetched once into <bench>/runtime/
and checked by their SHA-256, so a run needs neither Lutris's runner nor its umu. Nothing is installed on the system;
umu keeps its Steam Linux Runtime under <bench>/runtime/umu-data (UMU_FOLDERS_PATH).

  GE-Proton11-12 (x86-64)  https://github.com/GloriousEggroll/proton-ge-custom  the version every run so far used
  umu-launcher 1.4.4        https://github.com/Open-Wine-Components/umu-launcher  the zipapp Lutris installed (same bytes)
"""
import hashlib
import os
import shutil
import sys
import tarfile
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, 'runtime')

PINS = {
    'proton': {
        'name': 'GE-Proton11-12-x86_64',
        'url': 'https://github.com/GloriousEggroll/proton-ge-custom/releases/download/GE-Proton11-12/GE-Proton11-12-x86_64.tar.gz',
        'sha256': '0595159e417c3dbbfb7cc3ae0d3ed15a617cc607aa23ef756ea79029d7af5d70',
        'licence': 'Proton: BSD-3-Clause; Wine: LGPL-2.1-or-later; its other parts their own (see its LICENSE files)',
    },
    'umu': {
        'name': 'umu-launcher-1.4.4',
        'url': 'https://github.com/Open-Wine-Components/umu-launcher/releases/download/1.4.4/umu-launcher-1.4.4-zipapp.tar',
        'sha256': 'eb590691841f7fad3fc3ad8fd5db4ccb87849fe7948e62b28ece7a4ee48cc851',
        'licence': 'GPL-3.0',
    },
}


# (01/01/2027, Harry: nothing left to the latest) umu's Steam Linux Runtime, fixed too: umu takes the latest one the
# first time, then never updates it (UMU_RUNTIME_UPDATE=0); the bench puts this one there itself, in umu's own layout
# (umu-data/umu/steamrt4, its install marker), so umu finds it installed and fetches nothing
STEAMRT = {
    'name': 'steamrt4',
    'version': '4.0.20261209.273066',   # the one every run since 01/01/2027 used (umu's first download, B037)
    'url': 'https://repo.steampowered.com/steamrt4/images/4.0.20261209.273066/SteamLinuxRuntime_4.tar.xz',
    'sha256': '137c4bbb3527de425518e404b9b188c88f07886fecc29504134f29e7f28ee0ef',   # the release's SHA256SUMS
    'licence': "Valve's Steam Linux Runtime: Debian's packages, each under its own licence (its manifest, sources/)",
}


def fetch_steamrt(umu_folders):
    """umu's Steam Linux Runtime at the pinned version in <umu_folders>/umu/steamrt4 (fetched, checked, put in umu's
    layout when it is not that one already)."""
    local = os.path.join(umu_folders, 'umu', STEAMRT['name'])
    platform = os.path.join(local, f"steamrt4_platform_{STEAMRT['version']}")
    marker = os.path.join(local, '.installed.ok')
    if os.path.isdir(platform) and os.path.isfile(marker) and len(
            [d for d in os.listdir(local) if d.startswith('steamrt4_platform_')]) == 1:
        return local
    downloads = os.path.join(ROOT, 'downloads')
    os.makedirs(downloads, exist_ok=True)
    archive = os.path.join(downloads, f"SteamLinuxRuntime_4-{STEAMRT['version']}.tar.xz")
    if not (os.path.isfile(archive) and sha256_file(archive) == STEAMRT['sha256']):
        print(f"the bench's runtime: fetching the Steam Linux Runtime {STEAMRT['version']}", flush=True)
        with urllib.request.urlopen(STEAMRT['url'], timeout=600) as r, open(archive + '.part', 'wb') as f:
            shutil.copyfileobj(r, f, 1 << 22)
        got = sha256_file(archive + '.part')
        if got != STEAMRT['sha256']:
            os.remove(archive + '.part')
            raise SystemExit(f"the Steam Linux Runtime: SHA-256 {got}, not the pinned {STEAMRT['sha256']}")
        os.replace(archive + '.part', archive)
    part = local + '.part'
    shutil.rmtree(part, ignore_errors=True)
    os.makedirs(part)
    with tarfile.open(archive) as t:
        try:
            t.extractall(part, filter='tar')
        except TypeError:
            t.extractall(part)
    shutil.rmtree(local, ignore_errors=True)
    os.replace(os.path.join(part, 'SteamLinuxRuntime_4'), local)
    shutil.rmtree(part, ignore_errors=True)
    with open(marker, 'w') as f:
        f.write('ok\n')
    os.symlink('_v2-entry-point', os.path.join(local, 'umu'))
    return local


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 22), b''):
            h.update(chunk)
    return h.hexdigest()


def fetch(kind):
    """The pinned release's folder in <bench>/runtime/, fetched and checked the first time."""
    pin = PINS[kind]
    dest = os.path.join(ROOT, pin['name'])
    if os.path.isfile(os.path.join(dest, '.sha256')) and open(os.path.join(dest, '.sha256')).read().strip() == pin['sha256']:
        return dest
    downloads = os.path.join(ROOT, 'downloads')
    os.makedirs(downloads, exist_ok=True)
    archive = os.path.join(downloads, pin['url'].rsplit('/', 1)[1])
    if not (os.path.isfile(archive) and sha256_file(archive) == pin['sha256']):
        print(f'the bench\'s runtime: fetching {pin["name"]} ({pin["url"]})', flush=True)
        part = archive + '.part'
        with urllib.request.urlopen(pin['url'], timeout=600) as r, open(part, 'wb') as f:
            shutil.copyfileobj(r, f, 1 << 22)
        got = sha256_file(part)
        if got != pin['sha256']:
            os.remove(part)
            raise SystemExit(f'{pin["name"]}: SHA-256 {got}, not the pinned {pin["sha256"]}')
        os.replace(part, archive)
    part = dest + '.part'
    shutil.rmtree(part, ignore_errors=True)
    os.makedirs(part)
    with tarfile.open(archive) as t:
        try:
            t.extractall(part, filter='tar')
        except TypeError:  # a Python without extraction filters
            t.extractall(part)
    tops = os.listdir(part)
    if len(tops) != 1:
        raise SystemExit(f'{pin["name"]}: one top folder expected in its archive, found {tops}')
    shutil.rmtree(dest, ignore_errors=True)
    os.replace(os.path.join(part, tops[0]), dest)
    shutil.rmtree(part, ignore_errors=True)
    with open(os.path.join(dest, '.sha256'), 'w') as f:
        f.write(pin['sha256'] + '\n')
    with open(os.path.join(dest, '.licence'), 'w') as f:
        f.write(f'{pin["name"]}: {pin["licence"]}\nsource: {pin["url"].rsplit("/releases/", 1)[0]}\n')
    return dest


# (01/01/2027, Harry: no Lutris, the same for every port) The Wine prefix the bench makes and keeps for every game it
# runs (each game in drive_c/Games/<its key>), and the settings every run gets: the ones Lutris's game had (taken once
# from it, 01/01/2027), nothing of them in a game's own settings.
PREFIX = os.path.join(ROOT, 'prefix')
GLOBAL_ENV = {
    'GAMEID': 'umu-5',            # umu's entry for the game (Lutris's game had this one): its protonfixes, none
    'WINEDEBUG': '-all',
    'LC_ALL': '',
    'UMU_RUNTIME_UPDATE': '0',    # the Steam Linux Runtime fetched once, then never updated before a run
}


def run_prefix():
    """(01/01/2027, B072: a second port started in the prefix a first one was running in never ran, its log empty) the
    prefix this test's port runs in: the bench's own for the queue's first slot (BENCH_SLOT 0, or none), a copy of it
    for the others (<bench>/runtime/prefix-<slot>, made once, the games left out: each game runs from the bench's prefix
    itself, drive_c/Games, the copy only Wine's own)."""
    slot = int(os.environ.get('BENCH_SLOT') or 0)
    if slot <= 0:
        return PREFIX
    import shutil
    path = os.path.join(ROOT, f'prefix-{slot}')
    if not os.path.isfile(os.path.join(path, '.made')) and os.path.isdir(PREFIX):
        shutil.rmtree(path, ignore_errors=True)
        games = os.path.join(PREFIX, 'drive_c', 'Games')
        shutil.copytree(PREFIX, path, symlinks=True,
                        ignore=lambda d, names: ['Games'] if os.path.samefile(d, os.path.join(PREFIX, 'drive_c')) else [])
        open(os.path.join(path, '.made'), 'w').close()
    return path


def game_dir(key):
    """A game's folder in the bench's prefix."""
    return os.path.join(PREFIX, 'drive_c', 'Games', key)


def proton_and_umu():
    """(the runner folder, umu-run, the environment of every run: umu's folders in <bench>/runtime, the prefix, the
    global settings)."""
    proton = fetch('proton')
    umu = os.path.join(fetch('umu'), 'umu-run')
    env = {'UMU_FOLDERS_PATH': os.path.join(ROOT, 'umu-data'), 'XDG_CACHE_HOME': os.path.join(ROOT, 'cache')}
    for d in env.values():
        os.makedirs(d, exist_ok=True)
    fetch_steamrt(env['UMU_FOLDERS_PATH'])
    os.makedirs(PREFIX, exist_ok=True)
    env.update({'WINEPREFIX': run_prefix(), 'PROTONPATH': proton})
    env.update(GLOBAL_ENV)
    return proton, umu, env


def check():
    """(01/01/2027, B037) What the Steam Linux Runtime sees of the graphics, on the host and in its container: the session's
    display variables, then steam-runtime-system-info outside and inside the container, in <bench>/runtime/check-*.json."""
    import subprocess
    proton, umu, env = proton_and_umu()
    keys = [k for k in sorted(os.environ) if k in ('DISPLAY', 'WAYLAND_DISPLAY', 'XDG_SESSION_TYPE', 'XAUTHORITY')
            or any(t in k for t in ('GL', 'NV', 'MESA', 'VK_', 'DRI', 'PRIME', 'WINE', 'PROTON', 'UMU', 'STEAM', 'PRESSURE'))]
    print('the session:', ', '.join(f'{k}={os.environ[k]}' for k in keys) or 'nothing', flush=True)
    slr = os.path.join(env['UMU_FOLDERS_PATH'], 'umu', 'steamrt4')
    runs = {'host': [os.path.join(slr, 'pressure-vessel', 'bin', 'steam-runtime-system-info'), '--verbose'],
            'container': [os.path.join(slr, 'run'), '--', 'steam-runtime-system-info', '--verbose']}
    # (B039: system-info tests no OpenGL) the runtime's own OpenGL check (a GLX context made and used), on the host and in
    # the container, with the vendor libglvnd picks and with NVIDIA's forced
    gl = os.path.join(slr, 'pressure-vessel', 'libexec', 'steam-runtime-tools-0', 'x86_64-linux-gnu-check-gl')
    gl_in = '/usr/lib/pressure-vessel/from-host/libexec/steam-runtime-tools-0/x86_64-linux-gnu-check-gl'
    for name, cmd in (('host', [gl]), ('container', [os.path.join(slr, 'run'), '--', gl_in])):
        for extra in ({'__GLX_VENDOR_LIBRARY_NAME': 'mesa'}, {'__GLX_VENDOR_LIBRARY_NAME': 'mesa', 'LIBGL_ALWAYS_SOFTWARE': '1'}):
            try:
                r = subprocess.run(cmd, env={**os.environ, **env, **extra}, capture_output=True, text=True, timeout=300)
                print(f'OpenGL check, {name} {extra or ""}: exit {r.returncode}', flush=True)
                print('\n'.join((r.stdout + r.stderr).splitlines()[-8:]), flush=True)
            except Exception as e:
                print(f'OpenGL check, {name}: {e}', flush=True)
    # what Lutris's Flatpak has for OpenGL (its GL extensions: NVIDIA's for this driver, or Mesa's alone), and what the
    # host's glxinfo reads
    for cmd in (['cat', '/proc/driver/nvidia/version'], ['modinfo', '-F', 'version', 'nvidia'],
                ['sh', '-c', 'ls /usr/lib/x86_64-linux-gnu/libGLX_nvidia.so.* /usr/lib/x86_64-linux-gnu/libnvidia-glcore.so.*'],
                ['uptime', '-s'],
                ['flatpak', 'list', '--runtime', '--columns=application,branch,installation'],
                ['glxinfo', '-B'], ['env', '__GLX_VENDOR_LIBRARY_NAME=mesa', 'glxinfo', '-B'],
                ['flatpak', 'run', '--command=sh', 'net.lutris.Lutris', '-c',
                 'ls /usr/lib/x86_64-linux-gnu/GL 2>&1; cat /usr/lib/x86_64-linux-gnu/GL/*/ld.so.conf 2>/dev/null; '
                 'glxinfo -B 2>&1 | head -20']):
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
            lines = [l for l in (r.stdout + r.stderr).splitlines()
                     if cmd[0] != 'flatpak' or cmd[1] != 'list' or 'GL' in l or 'Platform' in l]
            print(f'{" ".join(cmd[:4])}: exit {r.returncode}', '\n'.join(lines[-25:]), sep='\n', flush=True)
        except Exception as e:
            print(f'{cmd[0]}: {e}', flush=True)
    runs = {}
    for name, cmd in runs.items():
        out = os.path.join(ROOT, f'check-{name}.json')
        try:
            r = subprocess.run(cmd, env={**os.environ, **env}, stdout=open(out, 'w'), stderr=subprocess.PIPE,
                               text=True, timeout=600)
            print(f'{name}: exit {r.returncode}, {out} ({os.path.getsize(out)} bytes)', flush=True)
            print('\n'.join(r.stderr.splitlines()[-15:]), flush=True)
        except Exception as e:
            print(f'{name}: {e}', flush=True)


if __name__ == '__main__':
    if sys.argv[1:] == ['--check']:
        check()
        sys.exit(0)
    p, u, e = proton_and_umu()
    print(p, u, e, sep='\n')
    sys.exit(0)
