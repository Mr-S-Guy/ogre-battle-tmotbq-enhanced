#!/usr/bin/env python3
"""Replay the nine original temple checks on the HD mouse tutorial route.

Usage: python3 checks/hd38_temple.py <native-ogre-or-hd38-sample> <install-dir>
A private temporary user directory holds all generated saves. The existing
test controls all outcomes, expected health, gold, cancellation and image
and WRAM comparisons. Only its pre-encounter route is adapted here.
"""
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile

if len(sys.argv) != 3:
    raise SystemExit(__doc__)
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tests'))
import mouse_pad
import stage_route

variants = ('yes', 'no', 'poor', 'away', 'two', 'back_list', 'back_monk', 'unit', 'back_price')
route = stage_route.hd_tutorial()
original = mouse_pad.run
entry = root / 'tests' / 'run_temple_check.py'


def time_of(event):
    return int(event.split(':', 1)[0])


def shifted(event, start):
    return f"{time_of(event) - start}:{event.split(':', 1)[1]}"


def scenario(out, frames, **options):
    if 'state' in options:
        # The original mouse and pad scripts and requested frames are unchanged.
        return original(out, frames, **options)
    start = min(map(time_of, options['pokes']))
    if start not in checkpoints or options['extra'][0] != '--save-state':
        raise ValueError('Unexpected temple setup')
    # The stock route still clicks on movement reminders that appear only
    # once in HD. Resume just before the first test-only death or gold change.
    clicks = [shifted(c, start) for c in route if start <= time_of(c) < frames - 1]
    pokes = [shifted(p, start) for p in options['pokes']]
    save = shifted(options['extra'][1], start)
    return original(out, frames - start, state=str(checkpoints[start]), clicks=clicks,
                    pokes=pokes, extra=['--save-state', save])


with tempfile.TemporaryDirectory(prefix='hd38-temple-') as folder:
    checkpoints = {f: Path(folder) / f'{f}.state' for f in (12100, 27700)}
    cmd = [sys.argv[1], '--data', sys.argv[2], '--user', folder, '--no-sram',
           '--no-mods', '--headless', str(max(checkpoints)), '--no-hd-font', '--scale', '1']
    for click in route:
        if time_of(click) < max(checkpoints):
            cmd.extend(['--click', click])
    for frame, path in checkpoints.items():
        cmd.extend(['--save-state', f'{frame-1}:{path}'])
    subprocess.run(cmd, check=True, timeout=1200)
    failures = []
    try:
        mouse_pad.run = scenario
        for variant in variants:
            print(f'\nTemple check {variant}', flush=True)
            mouse_pad.fail = 0
            sys.argv[3:] = [variant]
            try:
                runpy.run_path(str(entry), run_name='__main__')
            except SystemExit as outcome:
                if outcome.code:
                    failures.append(variant)
    finally:
        mouse_pad.run = original
        del sys.argv[3:]
    if failures:
        raise SystemExit('Failed temple checks ' + ', '.join(failures))
    print(f'PASS all {len(variants)} temple checks with the HD tutorial route')
