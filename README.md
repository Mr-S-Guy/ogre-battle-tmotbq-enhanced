# Ogre Battle: The March of the Black Queen — Enhanced PC Emulator

Play the SNES version of *Ogre Battle: The March of the Black Queen* on **Windows or Linux**. HD49b lets you see more of the battlefield in widescreen, give orders with the mouse or a controller, and set separate speeds for map movement and combat.

**Bring your own unmodified US SNES ROM** (`.sfc` or `.smc`). This unofficial release includes the emulator and setup tool. It contains no ROM or converted game data.

## Download HD49b for Windows or Linux

Choose one package for your computer. You can also [check the latest release on GitHub](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/latest).

| Platform | Download | After extraction |
| --- | --- | --- |
| Windows x64 | [OgreBattle-HD49b-Public1-Windows-x64.zip](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public1-Windows-x64.zip) | Open `ogre-hd49.exe`. |
| Linux x64 | [OgreBattle-HD49b-Public1-Linux-x64.tar.gz](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public1-Linux-x64.tar.gz) | Run `./ogre-hd49` in the extracted folder. |

Windows executables are unsigned. Keep your security software enabled. Linux requires glibc 2.34 or later, SDL2 2.0.18 or later, and libcrypto 3. macOS support is experimental and available as source only.

## How do I play Ogre Battle on PC?

1. Extract the entire download into a new folder you own. Keep all the files together.
2. Start the program listed above. Setup opens automatically the first time.
3. Drag your unzipped ROM into the setup window and select **Play**. On Windows you can also click the drop area to browse.
4. To play again, open the same program. Your saves stay in the `user` folder.

If setup rejects your ROM, check that you have the unmodified US Super Nintendo release. Its CRC32 is `ACFDB7B8` after any 512-byte copier header is removed.

## What does HD49b change?

**Widescreen maps.** Press **F8** in fullscreen or a wide window to switch between the original view and widescreen. The wider battlefield shows extra terrain without stretching the picture. You can select units and issue orders in the extra space. Widescreen also works on the world map and in Edit Units.

**Independent speeds.** Open **Esc → Speed** to choose 1×, 2×, 3× or 4× separately for the map and combat. For example, set the map to 3× and combat to 1× to move quickly between fights and watch each battle at normal speed.

**Saves, sound and names.** Open **Esc → Save State** to review your five most recent states. Adjust music and sound effects independently under **Esc → Sounds**. You can rename eligible characters from their cards.

The optional **Classes** and **Reputation** pages in the pause menu contain gameplay spoilers.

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

Sign in to GitHub and [report a bug or share playtest feedback](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/issues/new/choose). Include HD49b, your operating system, input device, the stage or screen and the steps you took. Keep ROMs, converted game files, personal saves and full logs private. For security concerns, follow the [private reporting instructions](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/blob/main/SECURITY.md).

## Human design and AI-driven implementation

I proposed the HD49b improvements, defined how each feature should work and playtested the Windows build. AI tools, including ChatGPT and Codex, drove the implementation. They wrote and debugged code, developed automated tests and prepared documentation.

## Source code, credits and checksums

[OgreBattle-HD49b-Public-Source.zip](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public-Source.zip) contains the matching source and build instructions. GitHub also provides two automatic snapshots of the tagged repository.

**Checksum correction.** The original release attachment `HD49b-Public1-SHA256.txt` lists the original Beta1 filenames. Its hash values still match. Use the [corrected checksum file](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/blob/main/HD49b-Public1-checksums.txt) or the following entries for the current filenames.

```text
69eb0cb50a6b4372e4c53c8f5682e690cf9c558cfc8afaf83da39cc67d9df58e  OgreBattle-HD49b-Public1-Windows-x64.zip
c94147d1e641b3b2118ac182c259cb49d5c19475a2611451106572d673e41420  OgreBattle-HD49b-Public1-Linux-x64.tar.gz
5c81c1daec5399c47e5bfcc2bf4f97ca7696e358ff61275b7859762c94f9e5a5  OgreBattle-HD49b-Public-Source.zip
```

This unofficial project builds on [rue9x/ogre-battle-native v1.0.2](https://github.com/rue9x/ogre-battle-native/tree/v1.0.2). The program is distributed under GPLv3. The original game is excluded. This project is independent of the original publisher and upstream maintainers.
