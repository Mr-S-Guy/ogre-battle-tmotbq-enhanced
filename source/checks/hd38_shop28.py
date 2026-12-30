#!/usr/bin/env python3
"""Additional shop 28 test with synchronized Buy inputs.

Pass the headless runner and installation directory. The original shop test
sends pad A one tick before the mouse click. At shop 28 this can schedule
the last 128 bytes of one VRAM transfer in a different tick. Keep the exact
WRAM comparison and all original assertions, and press Buy on the same tick.
"""
from pathlib import Path
import runpy
import sys

if len(sys.argv) != 3:
    raise SystemExit(__doc__)
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tests'))
import mouse_pad

original = mouse_pad.mouse


def at_same_tick(steps):
    events = original(steps)
    activate = events.index("450:135,118")
    if "449 451 A" not in mouse_pad.pad(steps):
        raise ValueError("Unexpected Buy activation time")
    events[activate] = "449:135,118"
    return events


try:
    mouse_pad.mouse = at_same_tick
    sys.argv.append("buy_shop28")
    runpy.run_path(str(root / 'tests' / 'run_shop_items_check.py'), run_name='__main__')
finally:
    mouse_pad.mouse = original
    sys.argv.pop()
