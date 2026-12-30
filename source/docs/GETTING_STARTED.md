# Ogre Battle HD49

HD49 is an unofficial update for rue9x/ogre-battle-native v1.0.2.
These releases run the game through the portable CPU interpreter with the
HD48 changes and the HD49 setup and reliability updates. The distributable
build uses `OGRE_RECOMP=OFF`. No game image, converted game data, save,
music or ROM-generated source is included.

## 1. What you need

Supply your own **Ogre Battle: The March of the Black Queen** for **Super
Nintendo, USA**. Use the original unmodified file, unzipped, typically
`.sfc` or `.smc`. Any filename works in the drop window. Expected size
is 1,572,864 bytes or 1,573,376 bytes with a 512-byte copier header.
Expected CRC32 after removing the header is `ACFDB7B8`.

Windows x64 comes with SDL2.dll. The Linux x64 release uses the system
SDL2 runtime. For an experimental local macOS build see BUILD.txt and
Build on Mac.command in the source package.

## 2. Install

Extract the entire archive to a folder you can write to. On Windows
open `ogre-hd49.exe`. On Linux run `./start.sh`. If you built the source
directly, open the resulting `ogre` program. Missing data opens setup.
Drop the game file into the window. On Windows, you can also click the
drop area to browse. Use Ctrl+V to paste a path, or Command+V on Mac.
After setup verifies the game, select **Play**.

The installer reads your file in place and creates a local `data/base`
folder. Keep the input and all converted data private. Share only the
original release archive. If you need to repair damaged data, open
`ogre-install` and drop the file again. Reinstallation keeps earlier
data under `data/base.previous` or a numbered sibling. Setup never needs
your campaign or settings. Back up your user folder before upgrading.

## 3. Run

Launch the game again to play directly. A normal launch checks both
the original game data and profile write access. Install customizations
as mods. Editing base game bytes will trigger the integrity check.

- `--safe-mode` tries a small window, software rendering, original font,
  standard width, default volume and speed, and no mods. It preserves
  the saved preferences. Campaign and state saves remain active.
- `--reset-settings` writes default HD preferences and starts the game.
  It leaves the separate `ogre.ini` font setting in place.
- `--verify-install` tests the original installed game and save folder.
- `--user DIR` selects a separate profile. Close other sessions before
  sharing a folder. Older releases do not observe the HD49 lock.
- `--data DIR` selects the install root containing the data directory.
- `--no-mods` skips mods. `--check-mods` checks them without playing.

## 4. Saves

| What | Where |
|---|---|
| In-game saves | `user/ogre.srm` (the same format as emulator `.srm` files; copy one in to import it) |
| State a mod keeps with a save (new-stage progress) | `user/ogre.srm.mods` (a small text file; copy it with `ogre.srm`, a save without it simply shows no such progress; it is only written once a mod uses it) |
| Save states (F5 / F7) | `user/ogre.state` plus the four earlier files ending in .1 to .4 |
| Screenshots (F12) | `user/` |

HD49 keeps the most recent five distinct valid campaign snapshots in
`user/backups`. Each numbered group contains the in-game slots and their
matching name and mod files when present. F5/F7 state history remains
separate. To roll back, close the game, rename the existing user folder
to an unused name and copy a complete Campaign-######## folder into its
place as user. Retain the old folder for preferences and state history.

The local `hd-session.log` contains startup and hardware diagnostics.
An interrupted session moves to `hd-crash.log` on the next launch.
Nothing is sent automatically. See the release README before sharing.

## 5. Mods

A mod is a directory in `mods/` with a `mod.ini`. To try one, copy it from `examples/mods/`:

```sh
cp -r examples/mods/hardy-fighters mods/
./ogre              # prints "mod: ... applied"
```

Set `enabled = false` in a mod's `mod.ini`, or delete its directory, to turn it off. `./ogre --no-mods`
skips all mods for one run. `./ogre --check-mods` applies the mods without starting the game and lists
what each mod changes, which mods overlap (the later one wins) and any error with file and line. Mods are applied on every start and never change `data/base/`.
Details: [MODDING.md](MODDING.md).

## 6. Controls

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

### HD49 pause menu

Press **Esc** to open the menu. Press it again to go back one level.
At the root, Esc closes the menu. The title music loops while the menu
is open. Closing it during either automatic demo returns to the title.
Full Pause and
the battlefield time switch retain their previous settings. Tap **View**
or **Back** on Xbox, **Share**, **Create** or **Select** on PlayStation,
or **−** on Switch Pro for the same menu. Tap the button by itself,
including while renaming a character. This controller button closes the menu from any level.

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

Use the arrows or WASD to move through the pause menu. Left click, Enter
or X confirms. Esc, right click, Z or Backspace goes back. Controls opens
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
while using the controller. Pass `--scale N` to override the normal
window size for one launch. The HD font still uses `user/ogre.ini`.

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
| Keyboard and mouse | Hold Space | F11 | F8 |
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

Up to 4 pads can be connected at once, all controlling player 1, and they can be
plugged in or out while the game runs. For an unusual pad, put a `gamecontrollerdb.txt` next to
the executable.

## Building the package yourself

Needs CMake 3.16+, Python 3, a C compiler and SDL2 development files. Use the default (interpreter)
build: `-DOGRE_RECOMP=ON` builds contain code made from your ROM and are refused by the packager.

```sh
cmake -S . -B build
cmake --build build -j
cmake --build build --target package      # build/ogre-<version>-linux-<arch>.tar.gz
python3 tools/check_package.py build/ogre-*.tar.gz   # no ROM data, saves or generated code
```

`cmake --install build --prefix DIR` installs the same layout into `DIR`.

## Cross-building for Windows from Linux

No root and no system packages: `tools/fetch_win_toolchain.sh` downloads llvm-mingw and the SDL2
mingw dev package (sha256 checked) into `~/.local/opt` and is safe to rerun.

```sh
tools/fetch_win_toolchain.sh
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake \
  -DOGRE_MINGW_COMPILER=clang -DOGRE_MINGW_ROOT=$HOME/.local/opt/llvm-mingw \
  -DSDL2_DIR=$HOME/.local/opt/SDL2-mingw/x86_64-w64-mingw32/lib/cmake/SDL2
cmake --build build-win --target ogre ogre-install
```

`build-win` then holds `ogre.exe`, `ogre-install.exe` and `SDL2.dll`; the exes import only Windows
system DLLs and `SDL2.dll`. Without `OGRE_MINGW_*` the file uses system mingw-w64 gcc. Keep
`OGRE_RECOMP` off. With wine installed, `tools/wine_smoke.sh build-win path/to/ogre.sfc` installs
from the ROM and boots the installed game headless (it also runs as CTest `wine_smoke`, skipped
when wine, `build-win` or the ROM is missing).

### Windows zip

One command builds the zip (fetching the toolchain on first use) and checks it:

```sh
tools/build_win_package.sh      # build-win/ogre-<version>-windows-x86_64.zip
```

The zip has the same flat layout as the Linux tarball (`ogre.exe`, `ogre-install.exe`, `SDL2.dll`,
`README.md`, `LICENSE`, `docs/`, `examples/`) and is checked by `tools/check_package.py` (no ROM, saves,
installed data or recompiled code). `tools/wine_smoke.sh <zip> <rom>` unzips it, installs from the ROM
and boots the game under wine (CTest `win_package` and `wine_smoke_zip`).

