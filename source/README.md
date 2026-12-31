# Ogre Battle HD50d · v1.1.0-public.1

**Human design and AI-driven implementation**

The ideas for the HD50d improvements to this emulator came from the human project lead, who defined how the features should work and playtested the Windows build. AI tools, including ChatGPT and Codex, drove the implementation. They wrote and debugged code, developed automated tests and prepared documentation.

HD50d is an unofficial update for rue9x/ogre-battle-native v1.0.2.
It keeps the earlier widescreen, setup and reliability improvements and
adds a two-column pause menu with an Items guide. The Windows and Linux
player packages use the portable interpreter with `OGRE_PLAYER=ON` and
`OGRE_RECOMP=OFF`. No game image, converted game data, save, music or
ROM-generated source is included.

Read [Getting started](docs/GETTING_STARTED.md) for setup, saves, controls
and troubleshooting. You will need your own unmodified USA SNES game file.
This project is unaffiliated with the original publisher.

## Building

For the downloadable player configuration, follow [BUILD.txt](../BUILD.txt)
from the repository root. The commands below run from `source/` and build
the development programs. The player packages omit development switches
such as `--data`, `--user`, `--dest` and `--headless`.

Requirements: CMake >= 3.16, Python 3, a C11 compiler, and SDL2 development files. No ROM is
needed to build.

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure    # optional
```

This produces `build/ogre` (the game) and `build/ogre-install` (the installer).

## Installing the game data

Open the freshly built game or `ogre-install` to drop your unzipped USA
SNES file into setup. For the command line use the example below.

```sh
./build/ogre-install --no-gui "/path/to/your file.sfc"
./build/ogre
```

Use `--dest DIR` on the installer and `--data DIR` on the game if
you prefer a different installation root. Verify with
`./build/ogre --verify-install`. The installer and runtime expect CRC32
`ACFDB7B8` for the original game after any 512-byte copier header.

### Recompiled build (optional, local only)

`-DOGRE_RECOMP=ON` (with `-DOGRE_ROM=/path/to/ogre.sfc`, default `./ogre.sfc`) additionally
recompiles the ROM into C at configure time for speed and coverage work. The resulting binary
contains ROM-derived code: do not distribute it. It still needs an installed pack to run.

```sh
cmake -S . -B build-recomp -DOGRE_RECOMP=ON && cmake --build build-recomp -j
```

### Windows

- **MSYS2 / MinGW-w64:** install `mingw-w64-x86_64-{gcc,cmake,SDL2,python}`, then use the same
  commands. `SDL2.dll` is copied next to `ogre.exe` after the build.
- **Visual Studio 2019+:** install the SDL2 VC dev package, then run
  `cmake -S . -B build -DSDL2_DIR=<SDL2>/cmake` and `cmake --build build --config Release`.
- **Cross-compiling from Linux:** `tools/fetch_win_toolchain.sh` fetches llvm-mingw and SDL2 into
  `~/.local/opt` (no root), then
  `cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -DOGRE_MINGW_COMPILER=clang -DOGRE_MINGW_ROOT=~/.local/opt/llvm-mingw -DSDL2_DIR=~/.local/opt/SDL2-mingw/x86_64-w64-mingw32/lib/cmake/SDL2`.
  Without the `OGRE_MINGW_*` options it uses system mingw-w64 gcc. Smoke test under wine:
  `tools/wine_smoke.sh build-win ogre.sfc`. Details in `docs/GETTING_STARTED.md`.

Run `ogre-install.exe` (it opens a window: drop your ROM onto it, or drag the ROM onto the .exe) before starting `ogre.exe`.

## Controls

HD50d uses a shared desktop shortcut table for the startup hint, the
Space guide, the pause menu and the naming editor. See
[Desktop controls](packaging/hd49/Controls.txt) for the keyboard,
trackpad and gamepad reference. The Mac build remains experimental.
Function keys listed below remain available on all three platforms.
On Mac, use Return for Enter and Delete for Backspace. Control-click
acts as a secondary click.


| SNES | Keyboard | Gamepad (by position) |
|---|---|---|
| D-pad | Arrow keys | D-pad / left stick |
| B / A | Z / X | Xbox and PlayStation right / bottom, other pads bottom / right |
| Y / X | F / R | left / top face button |
| L / R | Q / E | LB / RB (L1 / R1) |
| Start / Select | Enter / Right Shift (or Backspace) | Start / left trigger + Back |

### HD48 interruptions and paused loads

The game freezes while unfocused. Returning restores a running session.
An interrupted guide becomes a full pause. Press P or hold the left
trigger and tap the bottom face button to resume. Esc and manual pause
retain their previous state. Optional paused display data is stored in
`user/hd-view.cache`. Loading a state with no matching preview shows
its original center until the next game tick. Save files are unchanged.

### HD47 combat and viewport changes

Use F8 to change the view while playing or while paused. The field and
world map redraw immediately when a menu or guide has frozen the game.
The attack renderer extends the visible effect using the live graphics,
window masks and color math. The incoming lightning and radial glow use
display-only extensions. Audio, simulation and the save format are unchanged.
The startup logo can use both margins on the initial run and after either demo.

### HD46 widescreen

Press F8 in fullscreen or a wide window to switch between layouts.
HD46 extends the castle skyline and scrolling prologue, cleans up the
returning publisher logo, and carries IceCloud and Fireball past the
tabletop edges. The scenery beyond the playable battlefield follows
the local terrain and fades into the distance. Order limits stay the
same. Floating islands keep their open sky.

### HD50d pause menu

Press **Esc** to open the menu. Press it again to go back one level.
At the root, Esc closes the menu. The title music loops while the menu
is open. Closing it during either automatic demo returns to the title.
Full Pause and the battlefield time switch retain their previous settings. Tap **View**
or **Back** on Xbox, **Share**, **Create** or **Select** on PlayStation,
or **−** on Switch Pro for the same menu. Tap the button by itself,
including while renaming a character. This controller button closes the menu from any level.

**Game Options** contains Sounds, Controls, Save State and Speed.
**Field Guide** contains Reputation, Classes and Items. Scroll with the
wheel, Up/Down, W/S, the D-pad or the left stick. Down from Speed selects
Reputation. After Items come Resume and Quit, then Sounds again.
Switch sides with Left/Right, A/D, Q/E, Page Up/Page Down or the shoulder
buttons. Each column remembers its last choice while the menu stays open.
Click a row directly, or confirm with Enter, X on the keyboard or the
controller's confirm button. Finish moving before confirming a save,
load or exit. Pressing both save and load shortcuts on the controller
at once cancels both.

**Items** is a read-only reference. Click an item or use Up/Down and Enter.
On a controller, moving the selection opens the card. Left/Right changes
the category. R or the top face button cycles the sort order.
Select **Locations (Spoiler)**, press L or use controller confirm to show
or hide item sources and shops. Scroll the revealed panel with the wheel
over it, Q/E or the shoulders. Back hides locations first. Every visit
to Items starts with locations hidden.

During an active stage, click **Map Days Until Rep Loss** at the top left
of the pause menu to reveal or hide the tracker. The numbers start hidden.
The game remembers your choice in `user/hd-settings.ini`. The panel and the
corresponding guide hints disappear outside the stage. The Space and left
trigger guides only explain the shortcut. Open the pause menu to use it.
The reveal and hide prompts show the matching button icon. During the
last safe day, the revealed tracker switches to game hours and minutes.
Reopen the menu after playing to see the updated clock. After the first
penalty, the panel shows Rep lost to time on this visit and the time
remaining until the next check. Checks at zero add nothing to the total.

Back up your user folder before upgrading. Prior states use the day
count to estimate past penalties and may overcount if Rep was at zero.
States recording a skipped deduction at zero require HD45 or later.

For the original Select action, hold the left trigger, tap the menu
button listed above, then release the trigger. The game sends Select
once when play resumes. The right column of the guide shows its use
on the current screen.

Esc, right click, Z or Backspace goes back one level. Controls opens
on the current scene. Choose a tab, use Q/E, Page Up/Down, shoulder
buttons, arrows or the wheel to change topics. Press 1–4 during play
to change the active speed. On the Speed page they change the selected row.
Tap the right trigger to cycle speeds in play. The mouse side buttons are unbound.
The two multipliers never change the original game's Options settings.
The map sword, order target and world-map hand keep their normal
movement and acceleration at every speed. The same timing applies
to held directions in the unit and combat menus.
ESC pauses play while the current music continues. In Sounds, music
adjustments take effect as you move the slider. Changing effects volume
previews a short effect. Use Play effect, R or the top face button to
repeat it. The effects slider also controls in-game effects. At zero
it mutes both the preview and gameplay effects while music follows
its own slider. Full Pause and held control guides still stop audio.

The first launch reads the four audio and speed settings from
`user/hd30.ini` if available. HD40 stores preferences in
`user/hd-settings.ini` and leaves the old file available for rollback.
Music, sound effects, map speed, combat speed, F11 fullscreen, F8
widescreen, the manual F6 mouse lock, window dimensions and maximize
state carry across launches. Automatic controller unlock lasts only
while using the controller. The development build also accepts `--scale N`
for a one-time size override. Interactive play uses the HD font by default.
Set `hd_font = 0` in `user/ogre.ini` to use the original font.

Scroll through Reputation or Classes with Up/Down, the wheel or the
scrollbar. Q/E and the shoulders move four rows. In Reputation, confirm
opens the town preview. Press it again to return. The optional story
example stays hidden until you choose to reveal it at the bottom.
The ordinary Space and trigger guides contain input help only.
In Classes, the wheel, scrollbar and keyboard move through the list
without changing the open card. Click a row or move the marker and
press Enter or X to open a different class. The controller still selects
each class as you move. Click Stats or Bonuses, or press R or the top face
button to cycle Paths, Stats and Bonuses. In Paths, confirm selects branches
and confirms a path. In Bonuses, choose a leader, press Set as leader and
browse the other cards. The example reads class base numbers. It leaves
your army untouched. Use Back to return to Paths.

### HD audio diagnostics

While the Esc menu is open, music advances on the device clock during
slow redraws. The game stays paused. After a normal exit using either font,
`user/hd-audio.log` shows main queue readings and actual device requests.
A reserve can cover an empty main queue. Check `device_underruns` for
requests that exhausted both sources and `missing_frames` for the amount
of missing stereo audio. Very long stalls can still interrupt playback.

### Map controls

Use **WASD** or tilt the **right stick** to pan the battlefield, including
while setting a destination. Tilt just beyond a quarter of the stick's
travel to make a fine adjustment. Push farther to move faster, up to
the normal WASD speed. Diagonal movement works on both inputs.
The sword or flag stays fixed on the screen. The mouse and arrows move it.
**A/D** or a horizontal tilt of the right stick scrolls the original world
map. The entire parchment is visible in
widescreen.

**Q** opens the deployed unit list, **E** toggles zoom, **R** opens map menus
or focuses a name, and **F** cycles the compact header. **F + arrows** also pans
the battlefield. Letter and digit keys type normally on the name grids.

In the zoomed-out overview, use the arrows, WASD or either stick to pan.
Left-click or tap **E**, **RB**, **R1** or Nintendo **R** to return before
selecting a unit or placing the movement flag. A left click in the overview
only zooms in. Right-click while browsing to open the map menu.

### Keyboard, mouse and controller guides

The upper-right panel shows only fullscreen, widescreen and guide shortcuts
for the most recently used device until you accept a main menu choice.
Hold Space on the battlefield to see the WASD camera controls.

| Device | Guide | Fullscreen | Widescreen |
|---|---|---|---|
| Windows | Hold Space | F11 | F8 |
| Linux | Hold Space | F11 or Alt+Enter | F8 |
| macOS | Hold Space | Control+Command+F | Command+8 |
| Xbox | Hold LT | LT + Menu | LT + Y |
| PlayStation | Hold L2 | L2 + Options | L2 + Triangle |
| Switch Pro | Hold ZL | ZL + Plus | ZL + X |

Both guides freeze gameplay and audio. Release the last key or trigger to
close help. Any previous Full Pause or Map Pause stays in effect. The upper-left heading identifies
the active screen.
Hold Space for a quarter second on either name grid to open help. Tap Space to
insert a space. Press F9 on an editable card to rename the character.

Both guides and the startup hint use output-resolution lettering. The game's own
optional HD font remains independent. Older Xbox and PlayStation pads use Start.

* The guide follows opening choices, the world map, options, save slots, Edit
  Units, deployment, movement, combat, shops, inventory and dialogue. Prompts
  take priority over the menu behind them. Full pause shows **Resume**.
* In View Destination, wait for the camera, then use Confirm or Back to return
  to the battlefield. Both keep the order. In quantity boxes, Left and Right
  choose the digit, Down increases it and Up decreases it.

* In **Edit Units**, the D-pad or left stick selects a member. On an
  individual battlefield card, left and right switch between stats and
  abilities. The silver padlock and LOCKED NAME mark characters who cannot be renamed.
* On a compact squad card, the guide follows the highlighted command,
  member or header. Focus the leader's name to rename the leader.
* A highlighted name has its own guide. Confirm to open the fairy grid.
  The dedicated erase button never cancels an empty entry. During a rename
  the trigger shortcuts are Select (cancel editing), widescreen and fullscreen.
* New Game has separate guides for choosing letters and confirming the
  Lord's name. Choose **END** to bring up the confirmation question.

Xbox **View** is the small button with two overlapping rectangles to the
left of the Xbox logo. It serves the same role as Xbox 360 **Back**.
Tap it during a rename to pause without discarding the draft.
Hold LT, tap it and release LT to cancel the draft. **Original**
restores the name assigned by the game.

### Character names and Stock

Use up to eight characters for a nickname. The open card, squad header,
lists and messages that identify the character use the new name. Class
and attack labels stay the same. Restoring the original name recovers all
its letters, including the nine-letter names in the recruit pool.

HD40 supports squads of one to five and Stock pages of up to 22 in
all roster columns. Moving a character or promoting them preserves their
nickname. A new recruit in the same slot starts with their own name.
Story characters retain their original identity even after a class change.

Open **Edit Units** and choose **View Status**, or use the battlefield
character card. A gold pencil marks **Rename**. A padlock marks **Locked
Name** for the Lord and special characters. The compact unit header
edits the leader. Click the name or the badge, press **F9**, or use
the controller buttons below with the left trigger released except for Cancel editing.

| Action | Xbox | PlayStation | Switch Pro |
|---|---|---|---|
| Focus the name on the card | Y | Triangle | X |
| Confirm or enter a letter | A | Cross | A |
| Erase only | X | Square | Y |
| Erase or cancel an empty rename | B | Circle | B |
| Finish | Menu | Options | + |
| Cancel editing | LT + View / Back | L2 + Share / Create | ZL + Minus |
| Restore original while editing | Y | Triangle | X |

Use the native fairy grid or type up to eight characters. Typing moves
the fairy. **Backspace** erases and **Enter** selects **END**. This also
works on the New Game grid. In the rename editor, **F10** cancels and
**F9** restores the original name. Save in-game to keep your changes.
Back up **user/ogre.srm.names** with **user/ogre.srm**. Quicksaves include
names. State shortcuts are disabled while renaming.

### General controller guide

Hold **LT** on Xbox, **L2** on PlayStation or **ZL** on Switch Pro.
Release to close the guide. The left column shows ordinary controls.
The right column normally shows six trigger shortcuts. The matching button and shortcut light
up together. Full Pause changes the setting that takes effect on release. Use **F12** on the keyboard for screenshots. The captured
game view omits the controller guide.

| Action | Xbox | PlayStation | Switch Pro |
|---|---|---|---|
| Open guide | Hold LT | Hold L2 | Hold ZL |
| Confirm / cancel | A / B | Cross / Circle | A / B |
| Map menu | Y | Triangle | X |
| Pan camera | Right stick | Right stick | Right stick |
| Alternate battlefield pan with D-pad or left stick | Hold X | Hold Square | Hold Y |
| Deployed unit list | LB | L1 | L |
| Zoom out or in | RB | R1 | R |
| Map pause (Start) | Menu | Options | Plus |
| Open or close pause menu | View / Back | Create / Share | Minus |
| Menu help (Select) | LT + View / Back | L2 + Create / Share | ZL + Minus |
| Map Days in the pause menu | X | Square | Y |
| Map Days in Classes | RT | R2 | ZR |
| Cycle speed | Tap RT | Tap R2 | Tap ZR |
| Full pause / resume | LT + A | L2 + Cross | ZL + B |
| Widescreen | LT + Y | L2 + Triangle | ZL + X |
| Load / save state | LT + LB / RB | L2 + L1 / R1 | ZL + L / R |
| Fullscreen | LT + Menu | L2 + Options | ZL + Plus |

Release the left trigger to use the regular buttons. **Map Pause** stops
or resumes battlefield time. The cursor and commands stay available.
**Full Pause** freezes the game like the P key. Use the same shortcut
again to resume.

**Menu Help** explains the highlighted command or item where the game
provides help. Try Deploy Unit on the battlefield, View Status in Edit
Units or Promote in the item list. On the title screen, Start confirms
the current choice. Select changes between New Game and Continue.
The guide shows Inactive for Select when Continue is unavailable.

Release the trigger to use the battlefield controls. Panning
keeps the sword in place while the camera moves. Tap the right
bumper a second time to return to the close view. The map menu
button also opens the world map menu.

Menus use built-in alignment. Legacy row adjustments are ignored.
F6 controls mouse lock. Automatic input switching remains active.

Xbox 360 uses Start and Back. PS3 uses Start and Select. PS4 uses
Share and PS5 uses Create. SDL's reported controller profile determines
the labels. A remapper can expose a controller as an Xbox device.
The Guide, PS or Home button can also modify commands if it reaches the
game. The left trigger opens the controller guide. Neither stick click
is assigned. The latest quicksave is `user/ogre.state`. Up to four older states use suffixes .1 to .4.

Gamepad input unlocks the mouse and hides the sword. Moving, clicking or
scrolling inside the focused game restores mouse control. F6 keeps the
mouse free until toggled again. F8 toggles widescreen.

Up to four pads can control player 1. You can connect or disconnect
them during play. To use a trusted custom controller mapping, place
`gamecontrollerdb.txt` beside the executable. In the player package this
requires `--enable-mods`, which also enables local mods.

### Mouse

The mouse is a first-class input, built into the game's own UI code rather than translated
into controller presses:

- **Point:** on the world map the cursor follows the pointer, and resting the pointer at the
  screen border scrolls the map. In menus, hovering an option selects it the way the game would
  (cursor, caption and sound).
- **Left click:** activates the option under the pointer, or continues a text box. On the map
  it selects the unit or spot under the pointer, including choosing where a unit should march.
- **Right click:** cancels or goes back, wherever the game offers that. On the map with nothing
  to cancel, it opens the map menu, like the R key (SNES X).
- **Middle click:** shows an option's info page where the game has one (the Select button, e.g.
  item descriptions in a shop).
- **Wheel:** changes amounts, such as how many items to buy: the wheel steps the digit under the
  pointer, or the digit under the cursor when the pointer is elsewhere (anywhere on screen
  while the amount prompt is open); a click on the number confirms. Where you pick a unit, the
  wheel also scrolls to further units and the stock (as does a click at the screen edge).
- Clicks that don't land on an option do nothing.
- The keyboard and gamepad keep working alongside the mouse.

| Screen | Game routine | Module |
|---|---|---|
| Title: New Game / Continue | `05:B1F8` | `src/game/title_screen.c` |
| Last screen (Chaos Frame / Conquest) — press X, tap the controller confirm button or left-click to return to the title and keep the save file | `05:A4AB` | `src/game/final_screen.c` |
| Before the title: publisher text (click ends the hold), copyright text, logo and castle scenes, story scroll (a click ends them like a pressed button) | `10:96EB`, `07:8166`, `05:B17F`, `07:E0E9` | `src/game/title_screen.c` |
| Save-slot list (DATA LOAD) | `04:B905` | `src/game/save_slots.c` |
| Name entry grid | `04:EA8F` | `src/game/name_entry.c` |
| Text windows: dialogue choices (Tarot questions, yes/no, unit lists, battle plan and Tarot lists, shop item lists, ...) | `00:E8C7` | `src/game/text_engine.c` |
| Amount prompt (how many to buy) | `00:DD22` | `src/game/text_engine.c` |
| "Next page" / info boxes / messages, town info plaque, unit info page (click closes it) | `00:DBAF`, `00:DE0F`, `02:8505`, `05:CE48`, `02:EC3E` | `src/game/prompts.c` |
| World-map scroll (pick the next stage): hover moves the hand, click starts the stage, edge scrolling | `04:ABEF` | `src/game/scroll_map.c` |
| Tarot card pick (fan of 16 cards) | `04:F4A6` | `src/game/tarot_deck.c` |
| World map: cursor follows the pointer, click commands (select unit, choose destination, ...), edge scrolling | `00:B1E0`, `00:AF87`, `00:B590` | `src/game/world_map.c` |
| Map widget menus (unit commands, X menu, army screen icon bars) | `02:ED39` | `src/game/widget_menu.c` |
| Battle command bar (Tarot card / attack plan / retreat); right click in a fight opens it | `03:CB02`, `03:86F4`, `03:8828` | `src/game/battle_menu.c` |
| Stage map menus (edit units / options / save, save submenu, save slots) | `04:AD5A`, `04:B169`, `04:B30B` | `src/game/icon_rows.c` |
| Music Mode (hidden sound test: click plays, wheel changes the line, right click stops) | `04:E8D9` | `src/game/music_mode.c` |
| Edit Units: pick a unit panel (after VIEW STATUS and other unit commands; also the panels of the 2nd and 3rd column in ADD CHARACTER) | `02:AF09` | `src/game/unit_picker.c` |
| Edit Units: unit command bar, character pick in a panel (status page follows the pointer), formation grid | `02:ED39` | `src/game/widget_menu.c` |

How it works: the recompiled game is a set of blocks keyed by ROM address, and
`src/core/hooks.c` lets a hand-written C function replace the block at one address. Each module
above hooks the place where the game waits for input on that screen:

1. The module reads the game's own data for the screen, such as the choice table at `$1272`,
   the widget table at `$0426`/`$0446`/`$04B2`, or the map cursor at `$14DE`/`$14E0`.
2. It turns that data into clickable rectangles (`src/ui/ui.h`).
3. When one is clicked, the module jumps into the game's own handler for that action
   (confirm, cancel, move focus).

Because options come from the game's data, a screen with more options or a different layout
works without changes. Named WRAM locations live in `src/game/wram.h`.

**Adding support for another screen:**
1. Find its input loop: `--watch 0000A7-0000AC` in an `-DOGRE_WATCH` build shows which code
   reads the pad.
2. Disassemble it with `tools/disasm.py`.
3. Write a module that registers a hook at the loop and calls `ui_add_target` for each option.

Screens not covered yet still work with the
keyboard or pad. Per-screen coverage and gaps: [docs/UI.md](docs/UI.md).

- **F5 / F7** save a state or load the newest state (`user/ogre.state`)
- **1–4** choose the active speed. A right trigger tap cycles it.
- **P** toggles Full Pause and stops the audio while paused.
- **F11** toggles fullscreen. Use LT + Menu, L2 + Options or ZL + Plus on a controller.
- **F12:** screenshot
- **Esc** opens the pause menu or goes back one level. Select Quit and confirm Yes to exit.

### HD font (optional)

The HD font draws the game's own text (numbers, names, command and window labels: the letters, digits and punctuation `! " % & + , - . / : = ?` of the
system font) with a smooth, higher-resolution font at the window's output scale.
Interactive sessions default to HD and headless sessions default to the
original font. Set `hd_font = 1` or `hd_font = 0` in `user/ogre.ini` to
change the preference. Use `--hd-font` or `--no-hd-font` for a single run.
This affects rendering and screenshots. Game state and frame hashes stay the same.
Small pre-drawn labels (`Lv:`, `Str.`, `Hp.`), sprite text, story text and menu
frames keep their original appearance. The font is DejaVu Sans Bold
([licence](third_party/fonts/DejaVu-LICENSE.txt)).
`tools/gen_hdfont.py` made `src/platform/hdfont_data.c` from it. Details: [docs/GRAPHICS.md](docs/GRAPHICS.md) section 3.14.

In-game saves go to `user/ogre.srm` (development builds accept `--user DIR`). This is the same format as emulator
`.srm` files, so existing saves can be copied in. F5/F7 states use `user/ogre.state`, and F12
screenshots are written to `user/` too.

## How it works

```
ogre.sfc ──► ogre-install ──► data/base/ ──► ogre (runs the original 65816 program)
tools/gen_interp.py ──► build/gen/interp.c   (interpreter, always built)
tools/recomp.py ──► build/gen/rc_XX.c        (only with -DOGRE_RECOMP=ON, from a local ROM)
     both generated from tools/ops65816.py (single instruction-semantics spec)
```

The default build runs every block through the generated interpreter. With `OGRE_RECOMP=ON`
the blocks listed below are compiled to native code instead.

- **Recompiler** (`tools/recomp.py`): finds code by recursive descent from the interrupt vectors,
  from coverage traces (`coverage/*.txt`), from heuristically parsed `JMP/JSR (abs,X)` jump
  tables, and from return sites. It tracks the M/X register-width flags through `REP`/`SEP`.
  Each block, keyed by (address, M, X), becomes a C function that runs straight-line code up to
  the next control-flow instruction. Operands, addresses and branch targets are baked in as
  constants.
- **Runtime** (`src/core/runtime.c`): a dispatcher looks up and calls the next block. Between blocks it
  services scanline events, NMI/IRQ and `WAI`. Code with no recompiled block runs through the
  generated interpreter. The game copies a few tiny self-modifying trampolines into WRAM
  (`$0061`, `$1199`, `$11A0`), and these also run through the interpreter. The interpreter
  guarantees correctness for any path the recompiler hasn't seen.
- **Hardware layer:**
  - `src/video/ppu.c`: scanline PPU. Modes 0–7 (Mode 7 drives the perspective world map), sprites,
    windows, color math, mosaic, offset-per-tile.
  - `src/core/dma.c`: DMA and HDMA.
  - `src/audio/apu.c`: SPC700 + S-DSP. BRR, Gaussian interpolation, ADSR/GAIN, noise, echo/FIR.
  - `src/core/snes.c`: LoROM memory map, I/O registers, multiply/divide, joypads, H/V IRQ timing.

## Verification

These are upstream development checks. For the HD50d menu and input
regression tests, follow [BUILD.txt](../BUILD.txt).

- **CPU semantics:** `tools/cputest.c` runs the generated interpreter against the public
  SingleStepTests 65816 vectors (native mode, all 256 opcodes): 76,207 / 76,207 pass.
  `tools/sst_recomp.py` turns 25,307 of those vectors into recompiled blocks (constant-operand
  code path); all pass.
- **Recompiled vs interpreted:** the per-frame state hash (all WRAM + framebuffer + registers) is
  bit-identical between an `OGRE_RECOMP=ON` build and `--interp` over a scripted 6,000-frame
  run (`--hash`).
- **Soak:** `tools/soak.py` (see above) ran 40 jobs (cold boot plus the three save states,
  10 seeds each) x 50,000 frames, recompiled vs `--interp`: 2,000,000 frames, no divergence, crash or hang
  (534 newly seen blocks were recompiled via `coverage/soak.txt` after the first 24 jobs, then re-checked).
- **Save states** reproduce a straight run's per-frame hash exactly.

```sh
# CPU tests (download v1/*.n.json from github.com/SingleStepTests/65816 into DIR first)
python3 tools/sst_convert.py tests.txt DIR 300
cc -O1 -Isrc/core tools/cputest.c build/gen/interp.c -o build/cputest && ./build/cputest tests.txt
```

## Improving coverage

In an `OGRE_RECOMP=ON` build, code paths that haven't been recompiled yet still run correctly
through the interpreter. To make them native, record them and rebuild:

```sh
./build-recomp/ogre --cov coverage/mine.txt      # play normally; new block entries are appended
cmake -S . -B build-recomp -DOGRE_RECOMP=ON && cmake --build build-recomp
```

### Soak test (local only)

`tools/soak.py` runs fuzz-script inputs for long runs (cold boot and from the save states) in both
the interpreter build and the `OGRE_RECOMP=ON` build, compares the per-frame `--hash`, and writes
`report.txt` (divergences with the first frame and PC, crashes, timeouts, hangs, unmapped-register
diagnostics, and block entries not yet in `coverage/*.txt`). It needs your ROM and an installed pack,
so it is not run in CI.

```sh
cmake -S . -B build && cmake --build build -j
cmake -S . -B build-recomp -DOGRE_RECOMP=ON && cmake --build build-recomp -j
./build/ogre-install ogre.sfc --dest /tmp/inst
python3 tools/soak.py --data /tmp/inst --states . --seeds 5 --frames 50000 -j 12 --out soak-report
```

`--starts` picks `cold,ogre,stage0,world` (the last three need `ogre.state`, `stage0-start.state`,
`worldmap.state` in `--states`). Newly seen blocks land in `soak-report/new-coverage.txt`;
`--merge-coverage` appends them to `coverage/soak.txt` for the next recompile. The exit status is 0 only
when nothing diverged, crashed, timed out or froze. A hang is `--stall` (default 3000) consecutive frames
with identical hash and PC.

Headless test tools:

- `--headless N`: run N frames with no window.
- `--script FILE`: scripted joypad input; lines look like `from to BUTTON,BUTTON`.
- `--shot F:file.png`: save a screenshot at frame F.
- `--hash`: print a per-frame state hash.
- `--diag`: at the end of a headless run, report accesses to unmapped system registers and a stopped (STP) CPU.
- `--interp`: interpreter only.
- `--save-state F:file` / `--load-state file`: write or restore a save state.
- `--wav file`: record audio.
- `--no-sram`: don't read or write the `.srm` file.
- `--data DIR` / `--user DIR`: install directory and user directory (see above).
- `--click F:x,y[,r|,m|,h|,u|,d]`: simulate the mouse at frame F (`,r` = right click, `,m` =
  middle click, `,h` = just move the pointer there, `,u` / `,d` = wheel up/down one step at that point).
- `--auto-dismiss`: press A whenever a text box is on screen.
- `--force-class SLOT=CLASS`: (testing) unit slot SLOT is created with class id CLASS, e.g. a class a mod adds.
- `--poke16 F:ADDR=VALUE`: write a 16-bit WRAM value at frame F (for reverse engineering).
- `--hold16 F[-G]:ADDR=VALUE`: like `--poke16`, but the value is written again every frame from frame F to G (default: the end).
- `--oam-dump F`: print the sprites and per-line background state at frame F.
- `--dump-ppu F:file`: write the PPU state at frame F (VRAM, CGRAM, OAM, then registers, in save-state order).
- `--trace-call BB:AAAA`: print the registers each time the game enters that routine (up to 8; e.g. `00:9893`, the LZ decoder).
- `--call F:BB:AAAA[:A[:X[:Y]]]`: at the start of frame F run the routine BB:AAAA once as a `JSR` (m1 x0, DB = BB; hex registers), print `call-ret` with A, X, Y, carry, zero, the 16 bytes at the direct page and (`mem:`) 32 bytes at the address A:X at its `RTS`, then go on (tests of game routines; combine with `--poke16 F:ADDR=VALUE`).
- `--trace-lz`: print one line per run of the LZ decoder (`00:9893`) to stderr: `lz frame N src OFFSET NAME` (`N` counts from the start of the run, like `--shot`), `OFFSET` the image
  offset of the block header and `NAME` the `tilemap_NNN` block it is, or `-`. Not active unless given.
- `--trace-damage`: print a `dmgbase` line (the attacker base, `03:C24E`) and a `dmghit` line per target (`03:C27B`) to stderr with every input of the damage line: alignment `$F8B5`, daylight `$F926`, powers, the random draws, the resistance and the result (docs/BATTLE.md 4.1). It also logs Tarot cards and status changes (`card`, `cardcode`, `status` lines; docs/BATTLE.md 11). `tools/battle_damage.py ROM TRACE` predicts them. Not active unless given.
- `--trace-turns`: print one line per run of the battle turn picker `03:889B` to stderr: `turn frame N prev=SS idx=II left=LL list=... keys=... rnd=RRRR` (previous attacker slot `$F939`, list index `$F92F`, attacks left `$F941`, the round list `$F977`, the sort keys `$F9E4`, random pool index `$11C6`; docs/BATTLE.md 9). Not active unless given. It also prints `target` / `chosen` lines for the target pick (docs/BATTLE.md 10).
- `--trace-sfx`: print one line per sound effect request to stderr: `sfx frame N A=XX B=YY from BB:AAAA up UUUU` (slot A / B request bytes `$D5` / `$D6` at the sender `0C:8157`, the code that called it and the return address above it; docs/AUDIO.md 5.5). Not active unless given.
- `--trace-cgram`: log every CGRAM write and CGRAM DMA to stderr, one line each: frame, the PC of the code that
  ran (use `--interp` so the PC is the original code), the DMA source, and the colour index range. Off by default.
- `--dump-apu F:file`: write the APU state at frame F (64 KB audio RAM, SPC700 state, then the DSP registers).
- `tools/fuzzscript.py` generates randomized input scripts; `tools/soak.py` runs them at scale (see above).
- `tools/late_states.py` builds Music Mode, ending and credits states from a cold boot (docs/UI.md).
- `tools/probe.py` explores from a save state and writes a screenshot montage.

## License

The code in this repository is GPL-3.0 ([LICENSE](LICENSE)). The license covers this program's
code only and grants no rights to the game, its data or its ROM.
