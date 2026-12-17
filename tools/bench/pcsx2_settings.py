#!/usr/bin/env python3
"""PCSX2's CPU settings the bench depends on (PCSX2.ini, [EmuCore/CPU]): rounding and clamping of the EE's FPU and of
VU0 / VU1, as they are now.

    pcsx2_settings.py            print them (an empty value: the key absent, PCSX2's default)
    pcsx2_settings.py --default  take them out of PCSX2.ini: PCSX2's defaults again (a copy of the file kept first,
                                 PCSX2.ini.bench-<date>)

17/12: PCSX2's log said "EE FPU Rounding Mode is not set to its default" and the same for VU0 in the bench's runs: a
--pcsx2-set of earlier tests (522, 524, 621: the rounding set to nearest for one run) was not put back when a skip was
there (replay.py, fixed the same day). Every comparison since then had PCSX2 with that rounding.
"""
import datetime
import os
import shutil
import sys

import probe

KEYS = ('FPU.Roundmode', 'FPU.DenormalsAreZero', 'VU0.Roundmode', 'VU1.Roundmode', 'VU0.DenormalsAreZero',
        'VU1.DenormalsAreZero')
SECTIONS = ('EmuCore/CPU', 'EmuCore/CPU/Recompiler', 'EmuCore/Gamefixes', 'EmuCore/Speedhacks')
CLAMPS = ('fpuOverflow', 'fpuExtraOverflow', 'fpuFullMode', 'vu0Overflow', 'vu0ExtraOverflow', 'vu0SignOverflow',
          'vu0Underflow', 'vu1Overflow', 'vu1ExtraOverflow', 'vu1SignOverflow', 'vu1Underflow')


def main():
    print(f'PCSX2.ini: {probe.INI}')
    for key in KEYS:
        print(f'[EmuCore/CPU] {key} = {probe.get_ini(probe.INI, "EmuCore/CPU", key)}')
    for key in CLAMPS:
        print(f'[EmuCore/CPU/Recompiler] {key} = {probe.get_ini(probe.INI, "EmuCore/CPU/Recompiler", key)}')
    if '--default' in sys.argv:
        copy = f'{probe.INI}.bench-{datetime.datetime.now():%Y%m%d-%H%M%S}'
        shutil.copy2(probe.INI, copy)
        print(f'copy kept: {copy}')
        for key in KEYS:
            probe.unset_ini(probe.INI, 'EmuCore/CPU', key)
        for key in CLAMPS:
            probe.unset_ini(probe.INI, 'EmuCore/CPU/Recompiler', key)
        print('taken out: PCSX2\'s defaults from its next start')
        for key in KEYS:
            print(f'[EmuCore/CPU] {key} = {probe.get_ini(probe.INI, "EmuCore/CPU", key)}')


if __name__ == '__main__':
    main()
