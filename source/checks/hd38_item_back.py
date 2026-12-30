#!/usr/bin/env python3
"""Compare right click and B on thirteen item-menu cancellations.

Run python3 checks/hd38_item_back.py <exe> <game-root>. Optional third
argument is the start.state made by tools/army_route.build_start. All
test saves, user paths and screenshots are disposable. Use the original
run_army_check.py timings and its comparison of inventory, character
stats, roster, equipment and complete screenshot. Also require the
selection to land on the correct item.
"""
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from mouse_pad import check, exe, inst, run, status
import army_route as route

SETTLE = 70
CHOICE = 0x26
STR_COUNT = 0x1583


def army(w):
    return w[0x157E:0x15FA], w[0x085A:0x0F35], w[0xF24C:0xF5E0]


def compare(name, items, steps, done, cancel=None, target=2, at=(128,100)):
    script = ["%d %d %s" % (SETTLE + int(f), SETTLE + int(t), key)
              for f, t, key in (s.split() for s in route.step_script(steps, cancel))]
    clicks = route.step_clicks(SETTLE, steps, cancel, at)
    m, _, mouse_image = run(out, SETTLE + done, state=items, clicks=clicks)
    p, _, pad_image = run(out, SETTLE + done, state=items, script=script)
    if target is not None:
        ok = (m[CHOICE] == p[CHOICE] == target and m[STR_COUNT] == p[STR_COUNT] == 3)
        caption = "restored row %d" % (target + 1)
    else:
        count = 1 if name == "dispose" else 2
        ok = m[STR_COUNT] == p[STR_COUNT] == count
        caption = "completed with %d STR remaining" % count
    check("%s, %s, same roster and picture" % (name, caption),
          ok and army(m) == army(p) and bool(mouse_image) and mouse_image == pad_image)


with tempfile.TemporaryDirectory() as out:
    start = sys.argv[3] if len(sys.argv) > 3 else route.build_start(exe, inst, out)
    field, editor = (route.build_item_state(exe, inst, out, start, army=b) for b in (False, True))
    for name, items, steps, done, cancels in (
        ("map use", field, route.USE_STEPS, route.USE_DONE, (5, 6)),
        ("edit units", editor, route.USE_ARMY_STEPS, route.USE_ARMY_DONE, (4, 5, 6, 7)),
        ("dispose", field, route.DISPOSE_STEPS, route.DISPOSE_DONE, (6, 8)),
    ):
        for i in cancels:
            compare("%s cancel at step %d" % (name, i), items, steps, done, i)
        compare(name, items, steps, done, target=None)
    # The unit picker checks for input once every five frames.
    for k in range(5):
        steps = route.USE_ARMY_STEPS[:4] + [(280+k, "B", [(280+k, 128, 100, "r")])]
        compare("unit picker phase %d" % k, editor, steps, 400)
    # Cancel directly above another populated row, then visit that row
    # deliberately after returning. Only the second movement should count.
    compare("Back over HEAL", editor, route.USE_ARMY_STEPS, 500, 4, at=(100,76))
    steps = route.USE_ARMY_STEPS[:4] + [(280, "B", [(280, 128, 100, "r")]),
                                        (400, "DOWN", [(400, 100, 76, "h")])]
    compare("fresh hover after Back", editor, steps, 500, target=3)
if not status():
    print("PASS 13 item cancellation checks, 3 successful actions and 2 hover checks")
sys.exit(status())
