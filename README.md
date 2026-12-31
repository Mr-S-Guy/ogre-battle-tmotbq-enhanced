**Unofficial Public Release 1 · HD49b** for *Ogre Battle: The March of the Black Queen*.

**You need your own unmodified US SNES ROM** (`.sfc` or `.smc`). No ROM or converted game data is included.

## Download and play

Choose one archive for your computer. Each includes the emulator and setup.

| Platform | Download | After extraction |
| --- | --- | --- |
| Windows x64 | [OgreBattle-HD49b-Public1-Windows-x64.zip](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public1-Windows-x64.zip) | Open `ogre-hd49.exe`. |
| Linux x64 | [OgreBattle-HD49b-Public1-Linux-x64.tar.gz](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public1-Linux-x64.tar.gz) | Run `./ogre-hd49` in the extracted folder. |

1. Extract the entire archive into a new folder you own. Keep the files together.
2. Launch the emulator using the command above. Setup opens automatically the first time.
3. Drag your unzipped ROM into the setup window, then choose **Play**. On Windows you can also click the drop area to browse.
4. Press **Esc** for the pause menu. Hold **Space** or **LT / L2 / ZL** for a guide to the current screen.

Windows binaries are unsigned. Keep security protections enabled. Linux needs glibc 2.34+, SDL2 2.0.18+ and libcrypto 3. macOS is an experimental source target only.

## What to try

- Toggle widescreen with **F8** and fullscreen with **F11**.
- Pan with **WASD** or the right stick. Switch between mouse and controller during play.
- Open **Esc → Speed** to set map and combat speeds separately. Use **1–4** or the right trigger to change the active speed.
- Rename eligible characters on their cards. Visit **Esc → Save State** to review your five most recent states.
- Adjust music and sound effects independently under **Esc → Sounds**.
- The optional **Classes** and **Reputation** pages in the pause menu include gameplay spoilers.

Back up your entire `user` folder before testing with existing progress. Third-party mods are off by default.

## Feedback

Sign in to GitHub and [report a bug or share playtest feedback](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/issues/new/choose). Include HD49b, your operating system, input device, the stage or screen and the steps you took. Keep ROMs, converted game files, personal saves and full logs private. For security concerns, follow the [private reporting instructions](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/blob/main/SECURITY.md).

## Human design and AI-driven implementation

I proposed the HD49b improvements, defined how each feature should work and playtested the Windows build. AI tools, including ChatGPT and Codex, drove the implementation. They wrote and debugged code, developed automated tests and prepared documentation.

## Source and integrity

[OgreBattle-HD49b-Public-Source.zip](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/releases/download/v1.0.0-public.1/OgreBattle-HD49b-Public-Source.zip) contains the matching source and build instructions. GitHub also provides two automatic snapshots of the tagged repository.

**Checksum correction.** The attached `HD49b-Public1-SHA256.txt` lists the original Beta1 filenames. Its hash values still match. Use the [corrected checksum file](https://github.com/Mr-S-Guy/ogre-battle-tmotbq-enhanced/blob/main/HD49b-Public1-checksums.txt) or the following entries for the current filenames.

```text
69eb0cb50a6b4372e4c53c8f5682e690cf9c558cfc8afaf83da39cc67d9df58e  OgreBattle-HD49b-Public1-Windows-x64.zip
c94147d1e641b3b2118ac182c259cb49d5c19475a2611451106572d673e41420  OgreBattle-HD49b-Public1-Linux-x64.tar.gz
5c81c1daec5399c47e5bfcc2bf4f97ca7696e358ff61275b7859762c94f9e5a5  OgreBattle-HD49b-Public-Source.zip
```

This unofficial project builds on [rue9x/ogre-battle-native v1.0.2](https://github.com/rue9x/ogre-battle-native/tree/v1.0.2). The program is distributed under GPLv3. The original game is excluded. This project is independent of the original publisher and upstream maintainers.
