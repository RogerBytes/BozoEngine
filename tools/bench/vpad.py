#!/usr/bin/env python3
"""The bench's virtual controller: a gamepad made with the kernel's uinput (Linux, under X11 as under Wayland: it is an
input device, not a window event), for PCSX2, whose PINE protocol has no button presses. Standard library only (the
uinput ioctls written from the kernel's uinput.h).

  python3 vpad.py check    whether this user may make one (/dev/uinput), and what to do once if not
  python3 vpad.py test     makes the pad for 20 s and presses each button once (watch it in a gamepad tester)

The pad has its own USB ids (KIND_VENDOR/KIND_PRODUCT below), so PCSX2 can be told to see it alone
(SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, set by probe.py): the player's own controllers do not interfere. Its
buttons follow Linux's gamepad codes (an Xbox-style layout), which SDL maps by itself: south Cross, east Circle,
west Square, north Triangle. The guide button is free: probe.py binds PCSX2's screenshot to it, so screenshots need no
keyboard and no focused window.
"""
import fcntl
import os
import struct
import sys
import time

# pid.codes' test vendor and a product number of our own: the bench's pad, never a real device.
KIND_VENDOR, KIND_PRODUCT = 0x1209, 0x5343
NAME = b'BozoEngine bench pad'

EV_SYN, EV_KEY, EV_ABS = 0x00, 0x01, 0x03
SYN_REPORT = 0
BUS_USB = 0x03
# ioctls (uinput.h: 'U' = 0x55; _IOW = 1 << 30 | size << 16)
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
UI_DEV_SETUP = 0x40000000 | 92 << 16 | 0x5503   # struct uinput_setup: input_id, name[80], ff_effects_max
UI_ABS_SETUP = 0x40000000 | 28 << 16 | 0x5504   # struct uinput_abs_setup: code, input_absinfo
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567

# The PS2 pad's buttons as Linux gamepad codes (input-event-codes.h).
BUTTONS = {
    'CROSS': 0x130,     # BTN_SOUTH
    'CIRCLE': 0x131,    # BTN_EAST
    'SQUARE': 0x133,    # BTN_X (west)
    'TRIANGLE': 0x134,  # BTN_Y (north)
    'L1': 0x136, 'R1': 0x137,
    'SELECT': 0x13a, 'START': 0x13b, 'GUIDE': 0x13c,
    'L3': 0x13d, 'R3': 0x13e,
}
# Axes: the sticks (ABS_X, ABS_Y, ABS_RX, ABS_RY), the triggers L2 / R2 (ABS_Z, ABS_RZ), the D-pad (ABS_HAT0X/Y).
ABS_X, ABS_Y, ABS_Z, ABS_RX, ABS_RY, ABS_RZ, ABS_HAT0X, ABS_HAT0Y = 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x10, 0x11
AXES = {ABS_X: (-32768, 32767), ABS_Y: (-32768, 32767), ABS_RX: (-32768, 32767), ABS_RY: (-32768, 32767),
        ABS_Z: (0, 255), ABS_RZ: (0, 255), ABS_HAT0X: (-1, 1), ABS_HAT0Y: (-1, 1)}
# Names of the presses that are axes: (axis, value when pressed).
AXIS_PRESSES = {'L2': (ABS_Z, 255), 'R2': (ABS_RZ, 255), 'UP': (ABS_HAT0Y, -1), 'DOWN': (ABS_HAT0Y, 1),
                'LEFT': (ABS_HAT0X, -1), 'RIGHT': (ABS_HAT0X, 1)}
NAMES = sorted(list(BUTTONS) + list(AXIS_PRESSES))

SETUP_HELP = """The bench's virtual controller needs to write /dev/uinput, which this user may not. Once, on this PC
(a udev rule: the user at the screen may make input devices; nothing else changes):

  sudo modprobe uinput
  echo uinput | sudo tee /etc/modules-load.d/uinput.conf
  echo 'KERNEL=="uinput", SUBSYSTEM=="misc", TAG+="uaccess", OPTIONS+="static_node=uinput"' | sudo tee /etc/udev/rules.d/60-bozo-bench-uinput.rules
  sudo udevadm control --reload-rules && sudo udevadm trigger --name-match=uinput

Then: python3 vpad.py check"""


class VirtualPad:
    """The pad, made when built and removed by close() (or when the process ends: the kernel removes it)."""

    def __init__(self, product=None, name=None):
        product = KIND_PRODUCT if product is None else product
        name = NAME if name is None else name
        try:
            self.fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
        except OSError as e:
            raise SystemExit(f'cannot open /dev/uinput ({e.strerror}).\n\n{SETUP_HELP}')
        fcntl.ioctl(self.fd, UI_SET_EVBIT, EV_KEY)
        for code in BUTTONS.values():
            fcntl.ioctl(self.fd, UI_SET_KEYBIT, code)
        fcntl.ioctl(self.fd, UI_SET_EVBIT, EV_ABS)
        for axis, (low, high) in AXES.items():
            fcntl.ioctl(self.fd, UI_SET_ABSBIT, axis)
            flat = 0 if high <= 1 else 128
            fcntl.ioctl(self.fd, UI_ABS_SETUP, struct.pack('<H2xiiiiii', axis, 0, low, high, 0, flat, 0))
        fcntl.ioctl(self.fd, UI_DEV_SETUP, struct.pack('<HHHH80sI', BUS_USB, KIND_VENDOR, product, 1, name, 0))
        fcntl.ioctl(self.fd, UI_DEV_CREATE)
        self.held = set()
        time.sleep(0.5)  # the device node appears and the system gives it to the user (udev)

    def _emit(self, kind, code, value):
        now = time.time()
        os.write(self.fd, struct.pack('<qqHHi', int(now), int(now % 1 * 1e6), kind, code, value))

    def _sync(self):
        self._emit(EV_SYN, SYN_REPORT, 0)

    def set(self, name, pressed):
        """A button (or a D-pad direction, L2, R2) pressed or released."""
        name = name.upper()
        if name in BUTTONS:
            self._emit(EV_KEY, BUTTONS[name], 1 if pressed else 0)
        elif name in AXIS_PRESSES:
            axis, value = AXIS_PRESSES[name]
            self._emit(EV_ABS, axis, value if pressed else 0)
        else:
            raise ValueError(f'no button {name} (the buttons: {", ".join(NAMES)})')
        self._sync()
        (self.held.add if pressed else self.held.discard)(name)

    def stick(self, axis, value):
        """A stick axis (ABS_X, ABS_Y, ABS_RX, ABS_RY), -32768 to 32767."""
        self._emit(EV_ABS, axis, value)
        self._sync()

    def tap(self, name, seconds=0.1):
        self.set(name, True)
        time.sleep(seconds)
        self.set(name, False)

    def release_all(self):
        for name in list(self.held):
            self.set(name, False)

    def close(self):
        if self.fd is not None:
            self.release_all()
            fcntl.ioctl(self.fd, UI_DEV_DESTROY)
            os.close(self.fd)
            self.fd = None


def check():
    if os.access('/dev/uinput', os.W_OK):
        print('ok: this user may make the virtual controller (/dev/uinput)')
        return 0
    state = 'missing (the uinput module is not loaded)' if not os.path.exists('/dev/uinput') else 'not writable by this user'
    print(f'/dev/uinput is {state}.\n\n{SETUP_HELP}')
    return 1


def test():
    pad = VirtualPad()
    print(f'"{NAME.decode()}" made (USB {KIND_VENDOR:04x}:{KIND_PRODUCT:04x}); each button pressed in turn for 20 s')
    try:
        end = time.monotonic() + 20
        while time.monotonic() < end:
            for name in NAMES:
                print(name, flush=True)
                pad.tap(name, 0.3)
                time.sleep(0.2)
                if time.monotonic() >= end:
                    break
    finally:
        pad.close()
    print('removed')
    return 0


if __name__ == '__main__':
    command = sys.argv[1] if len(sys.argv) > 1 else 'check'
    sys.exit({'check': check, 'test': test}.get(command, lambda: print(__doc__) or 2)())
