# Ogre Battle — Enhanced PC Edition

**Public beta 0.9.0-beta.1 · HD49b · Windows and Linux x64**

Play *Ogre Battle: The March of the Black Queen* with a wider view of the battlefield, mouse orders, controller guides and independent map and combat speeds. This unofficial community project builds on [rue9x’s native port](https://github.com/rue9x/ogre-battle-native).

**Human design and AI-driven implementation**

The ideas for the HD49b improvements to this emulator came from the human project lead, who defined how the features should work and playtested the Windows build. AI tools, including ChatGPT and Codex, drove the implementation. They wrote and debugged code, developed automated tests and prepared documentation.

**Bring your own unmodified US SNES game file** (`.sfc` or `.smc`). The program and setup tool contain no ROM. Setup checks your file and builds the game data on your computer. Please keep that data private.

## Get the beta

On this repository, open **Releases** and select **HD49b**. Expand **Assets** and download just the archive for your computer. The green **Code** button downloads the project source.

| Platform | Download under Assets | First launch |
| --- | --- | --- |
| Windows x64 | `OgreBattle-HD49b-Public1-Windows-x64.zip` | Extract all files and open `ogre-hd49.exe`. |
| Linux x64 | `OgreBattle-HD49b-Public1-Linux-x64.tar.gz` | Extract the archive. In the extracted folder, run `./ogre-hd49`. |

Windows binaries are unsigned. Keep your security software enabled. The Linux build needs glibc 2.34 or later, SDL2 2.0.18 or later, and libcrypto 3. macOS support is experimental and available as source only.

1. Extract the player archive into a new, private folder you can write to. Keep the files together and use a standard account.
2. Start the game. Drag your unzipped game file into the setup window. On Windows you can also click the drop area to browse.
3. Choose **Play**. After setup, launch the same game program to play again.

If setup rejects your file, confirm that it is the original US Super Nintendo release. The game image is 1,572,864 bytes with CRC32 `ACFDB7B8` after removal of an optional 512-byte copier header. Patched and alternate regional versions are unsupported.

## Try these controls

| Action | Keyboard | Xbox | PlayStation 4 / 5 | Switch Pro |
| --- | --- | --- | --- | --- |
| Pause menu | Esc | View | Share / Create | − |
| Current controls | Hold Space | Hold LT | Hold L2 | Hold ZL |
| Pan a supported map | WASD | Right stick | Right stick | Right stick |
| Change active speed | 1 through 4 | RT | R2 | ZR |
| Fullscreen | F11 | LT + Menu | L2 + Options | ZL + Plus |
| Widescreen | F8 | LT + Y | L2 + Triangle | ZL + X |
| Save state | F5 | LT + RB | L2 + R1 | ZL + R |
| Load latest state | F7 | LT + LB | L2 + L1 | ZL + L |

Use **F6** to free or recapture the mouse. On an Xbox 360 controller, use Back for View and Start for Menu. A controller mapper may change the device type reported to the game.

Try issuing an order in the expanded part of the battlefield. The camera should stay where you put it. Switch to a controller and move the right stick gently for finer adjustments. The game remembers map and combat speeds separately.

Opening the controls guide pauses play. Choose **Esc → Save States** to review the five most recent states. The optional **Reputation** and **Classes** pages contain gameplay spoilers.

## Help test HD49b

Use a fresh folder for the beta. Keep a backup of your entire `user` folder before testing new builds or changing mods. Third-party mods are off by default.

- Try saving, closing the game and continuing after a restart. Check that names, settings and progress survived.
- Change speeds as combat begins and ends. Listen for audio gaps and check the pointer speed.
- Toggle widescreen during play and switch between mouse and controller, especially on multi-monitor setups.
- A late-game stage or ending report is valuable even if everything worked.

Use **Issues → New issue** in this repository to report a bug or send playtest feedback. Include the build, system, screen or stage, and the steps you took. Keep ROMs, game data, personal saves and unredacted logs out of public reports. For a security concern, see [SECURITY.md](SECURITY.md).

## Source, credits and license

The [build instructions](BUILD.txt) describe the public player build. The [source folder](source/) includes the development tools and upstream documentation. Some developer options are deliberately disabled in player builds. The matching source archive in **Releases** is `OgreBattle-HD49b-Public-Source.zip`. Checksums for all three archives are in `HD49b-Public1-SHA256.txt`.

HD49b was prepared on December 30, 2026 as a modified version of [rue9x/ogre-battle-native v1.0.2](https://github.com/rue9x/ogre-battle-native/tree/v1.0.2). See [the GNU GPL v3](LICENSE), [SDL2 notice](source/packaging/player/SDL2-LICENSE.txt) and [DejaVu notice](source/third_party/fonts/DejaVu-LICENSE.txt). The program license grants no rights to the original game. This project is independent of the original publisher and upstream maintainers.
