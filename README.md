# Ogre Battle: The March of the Black Queen — Enhanced PC Emulator

Play the SNES version of *Ogre Battle: The March of the Black Queen* on **Windows or Linux**. See more of the battlefield in widescreen, give orders with a mouse or controller, and set separate speeds for map movement and combat.

**You need your own unmodified US Super Nintendo ROM** (`.sfc` or `.smc`). The downloads include the emulator and setup tool. No ROM or converted game data is included.

## Download HD50d for Windows or Linux

[Public test release v1.1.0-public.1](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/tag/v1.1.0-public.1) · [SHA-256 checksums](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.1.0-public.1/HD50d-Public1-SHA256.txt) · [Previous release, HD49b](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/tag/v1.0.0-public.1)

| Platform | Download | After extraction |
|---|---|---|
| Windows x64 | [OgreBattle-HD50d-Public1-Windows-x64.zip](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.1.0-public.1/OgreBattle-HD50d-Public1-Windows-x64.zip) | Open `ogre-hd50d.exe`. |
| Linux x64 | [OgreBattle-HD50d-Public1-Linux-x64.tar.gz](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.1.0-public.1/OgreBattle-HD50d-Public1-Linux-x64.tar.gz) | Run `./ogre-hd50d` in the extracted folder. |

Windows executables are unsigned. Keep your security software enabled. Linux requires glibc 2.34 or later, SDL2 2.0.18 or later, and libcrypto 3. macOS support is experimental and available as source only.

## How do I play Ogre Battle on PC?

1. Extract the whole download into a new folder you own. Keep the files together.
2. Start the program listed above. Setup opens automatically the first time.
3. Drag your unzipped ROM into setup and select **Play**. On Windows you can also click the drop area to browse.
4. To play again, open the same program. Your saves and settings stay in the `user` folder.

If setup rejects the file, check that you have the unmodified US Super Nintendo release. Its CRC32 is `ACFDB7B8` after removing any 512-byte copier header.

**Continuing an existing campaign?** Close the game and back up your entire old `user` folder. Set up HD50d in a separate folder, close it, then copy your backed-up profile into HD50d's `user` folder. Check that your saves are directly inside it. Keep your original installation until you have loaded your progress successfully. If you use mods, restore the same trusted mods before loading a campaign that depends on them.

## What's new in HD50d?

- **Side-by-side pause menu.** Press **Esc** to see Game Options on the left and the Field Guide on the right. Scroll the wheel, press Up or Down, or use the D-pad or left stick. One step down from Speed takes you to Reputation. Left and Right or the shoulder buttons switch columns and remember your last choice while paused.
- **Items.** The Field Guide now covers 200 entries. Browse item effects, equipment stats, sale prices and in-game icons where available. Filter by type or sort by name, game ID, price or equipment stat. The guide leaves your inventory untouched.
- **Optional location spoilers.** Select **Locations (Spoiler)**, press **L** or use controller confirm to reveal known item sources and shops. Scroll over the right panel or use Q/E or the shoulder buttons. Back hides the details first. Locations start hidden on each visit.
- **Input and save fixes.** Quick controller taps register more reliably. Moving the selection and confirming together cannot trigger an unintended save, load or quit with the controller. The game processes at most one save-history operation per input batch.

## Other enhancements

**Widescreen maps.** Press **F8** in fullscreen or a wide window to switch between the original view and widescreen. The wider battlefield shows extra terrain without stretching the picture. You can select units and issue orders in the extra space. Widescreen also works on the world map and in Edit Units.

**Independent speeds.** Open **Esc → Speed** to choose 1×, 2×, 3× or 4× separately for the map and combat. For example, use 3× on the map and 1× in combat to move quickly between fights and watch each battle at normal speed.

**Saves, sound and names.** Open **Esc → Save State** to review your five most recent states. Adjust music and sound effects independently under **Esc → Sounds**. You can rename eligible characters from their cards.

**Optional guides.** Classes, Reputation and Items can contain gameplay spoilers. The map-days tracker only shows its countdown when you choose to reveal it.

## Keyboard, mouse and controller shortcuts

| Action | Keyboard | Xbox | PlayStation | Switch Pro |
| --- | --- | --- | --- | --- |
| Pause menu | Esc | View or Back | Share or Create | − |
| Show controls for this screen | Hold Space | Hold LT | Hold L2 | Hold ZL |
| Pan the map | WASD | Right stick | Right stick | Right stick |
| Change the active speed | 1–4 | RT | R2 | ZR |
| Toggle widescreen | F8 | LT + Y | L2 + Triangle | ZL + X |
| Toggle fullscreen | F11 | LT + Menu | L2 + Options | ZL + Plus |

Press **F6** to release or recapture the mouse. You can switch between mouse and controller during play.

## Feedback

Back up your entire `user` folder before testing with existing progress. Third-party mods are off by default.

Sign in to GitHub and [report a bug or share playtest feedback](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/issues/new/choose). Include your build number, your operating system, input device, the stage or screen and the steps you took. Keep ROMs, converted game files, personal saves and full logs private. For security concerns, follow the [private reporting instructions](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/blob/main/SECURITY.md).

## Human design and AI-driven implementation

I proposed the enhancements, decided how they should work and playtested the game. AI tools, including ChatGPT and Codex, drove the implementation. They wrote and debugged code, developed automated tests and helped prepare the documentation.

## Source code and credits

[Download the matching HD50d source](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.1.0-public.1/OgreBattle-HD50d-Public1-Source.zip) or read [BUILD.txt](BUILD.txt) for build instructions. GitHub also provides automatic snapshots of the tagged repository. For the older HD49b downloads, use the [corrected HD49b checksums](HD49b-Public1-checksums.txt).

This unofficial project builds on [rue9x/ogre-battle-native v1.0.2](https://github.com/rue9x/ogre-battle-native/tree/v1.0.2). The program is distributed under [GPLv3](LICENSE). The original game is excluded. This project is independent of the original publisher and upstream maintainers.
