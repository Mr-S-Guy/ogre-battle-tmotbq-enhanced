# HD40 enemy window regression

The original `enemy_window_mouse` test reported a different low byte at
`$18C5` after right-click and B on steps 4, 7 and 10. That byte is the map X
coordinate of enemy #11. The window belongs to enemy #15.

Use a Linux CMake build with `OGRE_RECOMP=OFF`, SDL2 development files,
Python 3.10 or newer, NumPy and a local game install. Set `SRC`, `BUILD` and
`GAME` to the three directories. The first command traces
step 4, the second runs all 12 cancel points plus synthetic multiplication
and save/load checks, and the third runs the unmodified historical test.

```sh
bash "$SRC/checks/hd40_enemy.sh" "$SRC" "$BUILD" "$GAME" 4
bash "$SRC/checks/hd40_enemy.sh" "$SRC" "$BUILD" "$GAME"
python3 "$SRC/tests/run_unit_window_check.py" "$BUILD/ogre" "$GAME" enemy
```

To reproduce the bug, keep the new checks but use an otherwise identical
build from before the `movement_product` change in `src/core/snes.c`. The
short trace should fail. Compare the values received by the game against
the product calculated from the bytes written to the hardware multiplier.

| Step 4 input sequence | Correct calculation | Interrupted register | Affected operation |
|---|---|---|---|
| Controller, then B | `$48 × $A2 = $2D90` | `$0040` | Horizontal movement |
| Mouse, then B | 2 × 40 = 80 | 73 | Terrain cost row |

Both inputs reach the same cancel routine on the same simulated tick.
Differences in polling work can place a vertical-blank interrupt between a
multiply and its readback. The interrupt reuses the register. The fix uses
the preserved direct-page operands for the movement and terrain reads only.

The probe opens stage 29 from a cold boot using the original clicks.
It forks the running headless process before each cancel and runs one copy
at a time. It checks the native picture, army, SRAM, control handoff,
the original 40-frame WRAM comparison, every subsequent map command read
and 600 frames per branch. Later isolated animation differences must match
the other branch's next frame. The probe checks the native 256 × 224
framebuffer. It does not measure desktop presentation or physical input lag.
All states and frame traces use temporary storage.
