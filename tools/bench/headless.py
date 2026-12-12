"""PCSX2 out of sight: run inside a Wayland compositor of its own that has no screen (weston's headless backend).

Nothing appears on the desktop and nothing takes the focus, whatever the desktop runs (X11 or Wayland: the compositor is
a separate display server). PCSX2 still renders on the graphics card; its screenshots are made from its own picture, and
the virtual pads and PINE do not depend on any window.

  compositor = headless.Compositor()      starts weston (raises SystemExit with the reason if it cannot)
  environment = compositor.environment(environment)   PCSX2's variables: that display, Qt on Wayland, no X display
  ...
  compositor.close()

weston is needed (Linux Mint / Debian / Ubuntu: sudo nala install weston). The port does not need it: its window can
be hidden by the engine itself (the port's --hidden).
"""
import os
import shutil
import subprocess
import tempfile
import time


class Compositor:
    def __init__(self, width=1280, height=960):
        weston = shutil.which('weston')
        if not weston:
            raise SystemExit('hidden PCSX2: weston is not installed (sudo nala install weston)')
        runtime = os.environ.get('XDG_RUNTIME_DIR') or f'/run/user/{os.getuid()}'
        self.socket = f'bozo-bench-{os.getpid()}'
        self.log = os.path.join(tempfile.gettempdir(), f'{self.socket}-weston.log')
        env = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'WAYLAND_SOCKET')}
        tried = []
        # The GL renderer first (PCSX2's pictures handed over on the graphics card), then the software one.
        for renderer in (['--renderer=gl'], ['--use-gl'], ['--renderer=pixman'], []):
            command = [weston, '--backend=headless', f'--socket={self.socket}', f'--width={width}', f'--height={height}',
                       '--idle-time=0', '--no-config'] + renderer
            with open(self.log, 'w') as log:
                self.process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, env=env,
                                                start_new_session=True)
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline and self.process.poll() is None:
                if os.path.exists(os.path.join(runtime, self.socket)):
                    time.sleep(0.5)
                    if self.process.poll() is None:
                        self.renderer = ' '.join(renderer) or 'default'
                        return
                time.sleep(0.05)
            self.close()
            tail = open(self.log, encoding='utf-8', errors='replace').read().strip().splitlines()[-5:]
            tried.append(f'  {" ".join(renderer) or "default renderer"}: ' + (' / '.join(tail) or 'no output'))
        raise SystemExit('hidden PCSX2: weston did not start headless:\n' + '\n'.join(tried) + f'\n(log: {self.log})')

    def environment(self, environment):
        env = dict(environment)
        env['WAYLAND_DISPLAY'] = self.socket
        env['QT_QPA_PLATFORM'] = 'wayland'
        env['SDL_VIDEODRIVER'] = 'wayland'
        env.pop('DISPLAY', None)  # nothing on the desktop's X display
        # The pads are read whatever window has the focus (there is none here).
        env['SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS'] = '1'
        return env

    def close(self):
        process = getattr(self, 'process', None)
        if process and process.poll() is None:
            process.terminate()
            try:
                process.wait(5)
            except subprocess.TimeoutExpired:
                process.kill()
