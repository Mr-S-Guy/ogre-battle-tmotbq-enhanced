# Combat animation dispatch checks

These checks run the native battle engine from local combat save states. They inject an action immediately before the game selects its targets. The game then performs its usual damage, effect loading, animation, sound and turn processing. Tarot tests confirm the selected card and trigger its native script through the hand. Ordinary battle AI, damage balance and the final displayed image need separate checks.

Use a Linux CMake build with SDL2, sdl2-config, Python 3.9+, a C compiler and GNU-compatible linker. Build the native ogre target first. Point GAME at a local install containing data/base. Use a fresh private working directory. The probe disables SRAM persistence and mods. Save states and the data directory remain local.

```bash
SOURCE=/path/to/source
BUILD=/path/to/native/build
GAME=/path/to/install
WORK=/path/to/private/output
QA=/path/to/replay.py
run_animation_probe() {
    python3 "$QA" "$SOURCE" "$BUILD" "$GAME" "$WORK" "$@"
}
```

## Making private fixtures

Use your own battle checkpoints. The labels si7 and 8x below describe the two original testing checkpoints. These are local filenames, so the frame counts only apply to these precise checkpoints.

| Fixture | Original seed | Frames to run before saving | Next action |
|---|---|---:|---|
| P | si7.state | 156 | Player Wizard in slot 0 against enemy slots 4–8 |
| Es | si7.state | 423 | Enemy melee unit in slot 4 against player slots 0–3 |
| Px | 8x.state | 131 | Player melee unit in slot 1 against enemy slots 5–8 |
| E | 8x.state | 277 | Enemy Wizard in slot 5 against player slots 0–4 |
| C | si7.state with --deck | 51 | The first card of the hand is about to be selected |

For different seeds, locate turns with the scan mode. Use a battle with combat animations enabled and several active units per side. A new probe compiles on the first command. Reuse it until you rebuild or change the source.

```bash
run_animation_probe --make scan /path/to/local-combat.state 2400
run_animation_probe --reuse --make scan /path/to/local-combat.state 550 --deck
```

Find a Wizard (class 19) and a melee unit with a working weapon animation on each side. For the card, find a line marked card with --deck. Use the indicated save-after frame count. Different casters can have different art and timing. Assigning a physical attack to a Wizard can stall the injected turn because the caster lacks the corresponding animation. The deck mode changes the hand in memory and pulses confirm every 16 frames to select the first card. It leaves the source file untouched.

For the original private checkpoints the commands were as follows. Substitute your own paths and counts where needed. An existing destination fixture is protected from overwrite.

```bash
run_animation_probe --make P  /path/to/si7.state 156
run_animation_probe --reuse --make Es /path/to/si7.state 423
run_animation_probe --reuse --make Px /path/to/8x.state 131
run_animation_probe --reuse --make E  /path/to/8x.state 277
run_animation_probe --reuse --make C  /path/to/si7.state 51 --deck
```

## Running the checks

```bash
run_animation_probe --reuse --case E20:1
run_animation_probe --reuse --case P66
run_animation_probe --reuse --case C08
run_animation_probe --reuse --all
```

P and E identify the attacker and are followed by a two-digit hexadecimal action. A colon and decimal slot optionally force an eligible single target. C is followed by a decimal Tarot id from 00 to 21. Omit --all to run 61 class actions on each side plus all 22 cards. The longer sweep also tries the other living slots on the same side as each native single target. It deliberately bypasses ordinary range restrictions to stress unusual positions. The original fixtures yield 278 additional casts. Other fixtures can yield different totals.

The program writes request lists and tab-separated results in WORK. A successful action must reach the animation phase, have the expected id and side or card, honor an explicit slot, and return to the next action before the frame cap. If an encounter ends with a killing blow the next action can be absent. Choose a suitable checkpoint and inspect the result before diagnosing a game issue.

* The result tables contain target slots, a hexadecimal mask of available slots, one-based effect and handler rows (zero for absent), effect kind, frame counts, and a result. A target string such as 54768 lists battle slots in order. A kind of -1 indicates no observed kind.
* The object files record raw OAM sprite candidates with opaque pixels at or beyond the original horizontal boundaries. The fields are documented in probe.h. A positive joins count flags a candidate crossing. Some objects outside the central screen are inactive or masked.
* The probe samples post-frame state at every tick while skipping pixel composition. It does not prove that a candidate was visible, or that a final widescreen frame was free of clipping. Use the same request list in the rendering checks to examine any suspected seams.

The probe works entirely in a separate executable. Keep its test hooks out of the shipping game.

## Full frame comparison

After a complete run with --all, use the private fixture directory to compare
a fixed HD46 viewport with HD47 alternating 71, 0, 128, 0, 21, and 0 pixels
per side, five ticks per setting. The arguments are HD47 source, native build,
HD46 source, its native build, installed game, and the fixture directory.

```bash
bash compare.sh "$SOURCE" "$BUILD" "$OLD" "$OLD_BUILD" "$GAME" "$WORK"
```

This runs the full software PPU. The two log files include 32-bit center,
work RAM and side checksums for each tick. The CSV reports changes to the
full side buffers, which are retained even at original width. A review row
means the original boundary and the next texture sample were colored but
the new layer did not join them. Inspect the live window mask, animation
phase and art before treating it as an error. A join is not a guarantee
that an effect is artistically correct. Separate SDL tests exercise F8 itself.
