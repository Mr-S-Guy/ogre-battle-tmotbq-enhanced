#!/usr/bin/env python3
"""Replay the original temple event-screen fixture with HD tutorial clicks.

Usage: python3 checks/hd38_events.py <headless-runner> <game-install>
Keep the test mod, marker IDs, event interactions and original assertions.
Only the approach to the temple differs in the HD port.
"""
from pathlib import Path
import runpy
import sys

if len(sys.argv) != 3:
    raise SystemExit(__doc__)
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
import stage_route

# hd_tutorial itself uses expand(). Prepare it before substituting the
# route for this single run of the original test.
route = stage_route.hd_tutorial()
original = stage_route.expand
try:
    stage_route.expand = lambda: list(route)
    runpy.run_path(str(root / 'tests' / 'run_event_screens_check.py'), run_name='__main__')
finally:
    stage_route.expand = original
