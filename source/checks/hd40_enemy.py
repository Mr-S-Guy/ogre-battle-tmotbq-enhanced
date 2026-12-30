"""Run via hd40_enemy.sh with an interpreter build. Use the untouched
enemy_window_mouse route and both input histories. Compare right-click
against B from a shared live snapshot before every cancel opportunity.
"""
import ast
import collections
import mmap
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import numpy as np


def load_route():
    # This historical script invokes main unconditionally. Reuse all its
    # route functions and masks, skipping the final statement in memory.
    tests = Path(__file__).resolve().parents[1] / "tests"
    sys.path.insert(0, str(tests))
    source = tests / "run_unit_window_check.py"
    module = ast.parse(source.read_text())
    if ast.unparse(module.body[-1]) != "main()":
        raise ValueError("Recheck how the baseline test is invoked")
    module.body.pop()
    env = {"__file__": str(source), "__name__": "enemy_route"}
    exec(compile(module, str(source), "exec"), env)
    return env


route = load_route()
exe, game = sys.argv[1:3]
quick = sys.argv[3:] == ["4"]
if sys.argv[3:] and not quick:
    raise ValueError("The optional argument is 4 for the step-4 trace")
kind = route["KINDS"]["enemy"]
flow, cards = route["enemy_flow"](kind[2], kind[5])
steps = route["timed"](flow)
fields = "cancel map_read widget page tick index xy cost collisions wrong".split()
sample = np.dtype([("cancel_at", "uint64")] + [(f, "uint32") for f in fields] + [
    ("positions", "uint8", 84), ("sprites", "uint8", 84),
    ("wram", "uint8", 0x20000), ("sram", "uint8", 0x2000),
    ("pixels", "uint32", 256*224)])
# The action is at index 2. The original --headless t+40 ends at index 41.
N = 602
AT40 = 1 + route["ENEMY_SEEN"]
totals = collections.Counter()
problems = []


def check(condition, name):
    if not condition:
        problems.append(name)
        print("FAIL", name)


def trial(out, state, i, history):
    t = steps[i][0]
    x, y = route["pointer"](steps[:i])
    with tempfile.TemporaryDirectory(dir=out) as user:
        args = [exe, "--data", game, "--user", user, "--no-mods", "--no-sram",
                "--headless", str(t+N-2), "--load-state", state]
        if history == "mouse":
            for event in route["mouse"](steps[:i]):
                args += ["--click", event]
        else:
            script = Path(user) / "pad"
            script.write_text("\n".join(route["pad"](steps[:i])) + "\n")
            args += ["--script", str(script)]
        # The trace stays in anonymous memory and is released after this
        # step. No screenshots, saves or player files become test artifacts.
        with os.fdopen(os.memfd_create("enemy"), "wb") as fp:
            fd = fp.fileno()
            size = sample.itemsize * 2 * N
            os.ftruncate(fd, size)
            mem = mmap.mmap(fd, size)
            env = dict(os.environ, ENEMY_TRACE=f"{fd} {t} {x} {y} {N}")
            res = subprocess.run(args, pass_fds=[fd], env=env, capture_output=True, timeout=1200)
            if res.returncode:
                print(res.stderr.decode(errors="replace")[-1000:])
                res.check_returncode()
            if quick:
                for line in res.stderr.decode(errors="replace").splitlines():
                    if line.startswith("COLLISION "):
                        print(f"  {history} prefix", line)
            pair = np.frombuffer(mem, sample).reshape(2, N)
            if not np.all(pair["index"] == np.arange(t-1, t+N-1)) or pair[0, 0] != pair[1, 0]:
                raise ValueError("Incomplete trace or unequal pre-input snapshots")
            for field in ("xy", "cost", "collisions", "wrong"):
                totals[field] += int(pair[field].sum())
            check(not pair["wrong"].any(), f"step {i} {history}: incorrect multiply read")
            return pair


def positions(a):
    return a["wram"][:, 0x18af:0x1903]


def compare(i, prefix, a, b):
    tag = f"step {i} {prefix}"
    setup_card = i-1 in cards
    routine = 0x02ec7a if setup_card else 0x02ed7e
    for trace in (a, b):
        cancel = trace["cancel"]
        check(np.count_nonzero(cancel) == 1 and cancel[2] == routine, tag+" cancel dispatch")
        handoff = "widget" if setup_card else "map_read"
        when = np.flatnonzero(trace[handoff][2:])
        check(len(when) and when[0] == (10 if setup_card else 8), tag+" handoff")
        panel = [np.count_nonzero((trace["pixels"][k] & 0xffffff) == 0x842931)
                 for k in (0, 3, AT40)]
        check(panel[0] > 1000 and panel[1] == 0 and
              (panel[2] > 1000 if setup_card else panel[2] == 0), tag+" panel")
        check(np.all(trace["sram"] == trace["sram"][0]), tag+" unexpected SRAM change")
        army = trace["wram"][:, route["ARMY"]]
        check(np.all(army == army[0]), tag+" army changed")
        check(np.all(np.diff(trace["tick"]) == 1), tag+" nonconsecutive ticks")
    check(a["page"][AT40] == b["page"][AT40], tag+" control guide context")
    check(np.array_equal(a["sram"], b["sram"]), tag+" save divergence")
    check(np.array_equal(a["tick"], b["tick"]), tag+" tick alignment")
    # Keep the historical mask exactly as-is at the original sample point.
    diff = route["wram_diff"](a["wram"][AT40], b["wram"][AT40], route["IGNORE"])
    if diff:
        print(tag, "strict t+40 WRAM", " ".join(diff[:16]))
    totals["strict_"+prefix] += int(not diff)
    check(not diff, tag+" strict sample")
    # Also compare the game as it reads the next command. A vblank may
    # fall *inside* the movement loop and cut a snapshot between updates.
    ma = a[a["map_read"] > 0]
    mb = b[b["map_read"] > 0]
    check(len(ma) == len(mb) and (len(ma) == 0 if setup_card else len(ma) > 50),
          tag+" map command count")
    if len(ma) == len(mb):
        for key in ("positions", "sprites"):
            check(np.array_equal(ma[key], mb[key]), tag+" command "+key)
        if len(ma):
            shift = np.abs(ma["tick"].astype(int) - mb["tick"].astype(int))
            check(shift.max() <= 1, tag+" command timing")
            totals["poll_offsets_"+prefix] += int(np.count_nonzero(shift))
        totals["polls_"+prefix] += len(ma)
    # Quantify every visible frame. Report, and require convergence for,
    # any single-frame differences in the later moving battlefield.
    raw = np.flatnonzero(np.any(positions(a) != positions(b), axis=1))
    visible = np.flatnonzero(np.any(a["pixels"] != b["pixels"], axis=1))
    projected = np.flatnonzero(np.any(a["wram"][:, 0x14ed:0x1541] !=
                                      b["wram"][:, 0x14ed:0x1541], axis=1))
    for k, seq in (("positions", raw), ("sprites", projected), ("pixels", visible)):
        totals[k+"_"+prefix] += len(seq)
        check(not len(seq) or (seq[-1] < N-1 and np.all(np.diff(seq) > 1)), tag+" persistent "+k)
    check(not len(visible) or visible[0] > AT40, tag+" cancel image")
    bad = [j-2 for j in visible if j+1 >= N or not
           (np.array_equal(a["pixels"][j], b["pixels"][j+1]) or
            np.array_equal(b["pixels"][j], a["pixels"][j+1]))]
    check(not bad, tag+f" images unlike adjacent frame {[int(k) for k in bad[:4]]}")
    gap = int(b["cancel_at"][2]) - int(a["cancel_at"][2])
    print(f"  {prefix:7} routine {routine:06X} tick +0, B minus click {gap:+d} clocks,"
          f" polls {len(ma)}, frames with position/sprite/image deltas {len(raw)}/{len(projected)}/{len(visible)}")


def step(out, state, i):
    print(f"Step {i:02} at {steps[i][0]}")
    m = trial(out, state, i, "mouse")
    p = trial(out, state, i, "pad")
    # Two synchronized cancel pairs, plus the historical cross-history
    # comparison as a diagnostic. Do not count the latter as a new run.
    compare(i, "mouse", m[0], m[1])
    compare(i, "pad", p[0], p[1])
    compare(i, "mixed", m[0], p[1])


def resume_check(out, state):
    # NMI can arrive between the operand writes and the product read.
    # Restore ordinary save states from both sides of the observed races.
    # Do not exclude a single WRAM byte in the same-input replays.
    cases = ((4, "pad", 25), (7, "pad", 25), (10, "pad", 25), (4, "mouse", 90))
    passed = 0
    for i, prefix, center in cases:
        t = steps[i][0]
        end = t + center + 22
        saves = {j: Path(out)/f"snapshot-{j}.state" for j in range(t+center-4, t+center+5)}
        args = []
        for j, path in saves.items():
            args += ["--save-state", f"{j}:{path}"]
        inputs = {"script": route["pad"](steps, i)}
        if prefix == "mouse":
            inputs = {"clicks": route["mouse"](steps[:i]), "script": inputs["script"][-1:]}
        expected = route["run"](out, end, state=state, extra=args, **inputs)
        for j, path in saves.items():
            actual = route["run"](out, end-j-1, state=str(path))
            check(expected == actual, f"step {i} {prefix} restore after {j-t} frames")
            passed += int(expected == actual)
    print(f"Exact restore matches {passed}/36 including unfiltered WRAM and complete picture")


def main():
    with tempfile.TemporaryDirectory() as out:
        state = route["enemy_state"](out, "enemy")
        route["check_unit"]("enemy", route["run"](out, 5, state=state)[0])
        if route["mouse_pad"].status() or len(steps) != 13:
            raise ValueError("Wrong initial fixture or test route")
        selected = [4] if quick else range(1, len(steps))
        for i in selected:
            step(out, state, i)
        if not quick:
            resume_check(out, state)
    print("Totals", dict(totals))
    check(totals["xy"] and totals["cost"], "multiply probes inactive")
    check(totals["collisions"] > 0, "no shared-register collision exercised")
    print(f"{2*len(selected)} independent snapshots, {4*len(selected)} cancels,"
          f" {N-2} post-action frames each, {len(problems)} failures")
    return int(bool(problems))


if __name__ == "__main__":
    sys.exit(main())
