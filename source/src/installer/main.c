// ogre-install: validate the user's Ogre Battle (USA) ROM and write the resource pack the game
// runs from. This is the only program that reads the ROM. With no arguments and a display it opens
// a window (gui.c). Only --no-gui can search for an unnamed local file.
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <locale.h>
#endif
#include <stdlib.h>
#include <string.h>
#include "res/fsutil.h"
#include "res/rom.h"
#include "installer/install.h"
#include "installer/gui.h"

#ifdef OGRE_PLAYER
#include "res/player.h"
int main(int argc,char **argv) {
#ifdef _WIN32
    setlocale(LC_CTYPE,".UTF8");
#endif
    if(!player_startup())return 1;
    if(argc==3 && !strcmp(argv[1],"--no-gui")) {
        char dest[1100],err[512]={0};
        if(!*argv[2] || fs_exe_dir(dest,sizeof dest) || !*dest || strlen(dest)>INSTALL_MAX_DEST)
            return 1;
        if(install_run(argv[2],dest,NULL,NULL,err,sizeof err,NULL)) {
            fprintf(stderr,"%s\n",err);
            return 1;
        }
        return 0;
    }
    const char *file=NULL;
    if(argc>=2 && !strcmp(argv[1],"--setup")) {
        if(argc>3)return 1;
        if(argc==3)file=argv[2];
    } else if(argc==2 && argv[1][0]!='-')file=argv[1];
    else if(argc!=1)return 1;
    int rc=gui_run(file);
    if(rc!=GUI_NO_DISPLAY)return rc;
    fprintf(stderr,"Cannot open setup. Try ogre-install --no-gui path/to/game.sfc\n");
    return 1;
}
#else
static void usage(void) {
    fprintf(stderr,
            "usage: ogre-install [path/to/ogre.sfc] [--dest DIR]\n"
            "  Reads a supplied USA ROM (.sfc or .smc, any filename)\n"
            "  and installs the game data into DIR/data/base (default DIR: this program's directory).\n"
            "  Also creates DIR/user (saves) and DIR/mods.\n"
            "  With no arguments (and a display) a window opens: drop the ROM onto it.\n"
            "  --setup [FILE]      open the setup window with an optional game file\n"
            "  --no-gui            use the console. If no ROM is specified, check for ogre.sfc\n"
            "                      in the working directory and then next to this program.\n"
            "  --prepare           setup step for a launcher (RecompLauncher): no window, no prompts,\n"
            "                      'progress F text' lines; exits at once when DIR already holds current data\n");
}

// Console progress lines (the command-line output; the window ignores these and draws its own).
static void cli_event(void *ud, InstallEvent ev, const char *text, int step, int total) {
    (void)ud; (void)step; (void)total;
    if (ev == IEV_READING) printf("Reading %s\n", text);
    else if (ev == IEV_ROM_OK) printf("ROM is Ogre Battle (USA), CRC32 %08X: ok\n", ROM_CRC32);
    else if (ev == IEV_WRITING) printf("Writing game data to %s\n", text);
    else if (ev == IEV_DONE) printf("Verified. Install complete. Run the game from %s\n", text);
}

// --prepare output, read by RecompLauncher: "progress <0..1> <text>" lines, flushed at once (stdout is a pipe).
static void prepare_event(void *ud, InstallEvent ev, const char *text, int step, int total) {
    (void)ud;
    if (ev == IEV_READING) printf("progress 0 Reading your ROM\n");
    else if (ev == IEV_STEP) printf("progress %.2f %s\n", (double)(step - 1) / total, text);
    else if (ev == IEV_DONE) printf("progress 1 Done\n");
    fflush(stdout);
}

// The setup step: check the picked ROM (wrong-input when it is not the right one), then install unless
// DIR already holds current data. Without a ROM it can only confirm that the data is current.
static int prepare(const char *rom_arg, const char *dest) {
    char err[512];
    if (rom_arg) {
        uint8_t *rom;
        size_t n;
        if (!installer_file(rom_arg)) {
            printf("wrong-input game Select a readable ROM file.\n");
            return 1;
        }
        if (rom_load(rom_arg, &rom, &n, err, sizeof err) != ROM_OK) {
            printf("wrong-input game %s.\n", err);
            return 1;
        }
        free(rom);
    }
    if (install_is_current(dest)) {
        printf("progress 1 Already built\n");
        return 0;
    }
    if (!rom_arg) {
        printf("The game data is missing or from an older version, and no ROM was given.\n"
               "Pick your Ogre Battle (USA) ROM (ogre.sfc) again.\n");
        return 1;
    }
    if (install_run(rom_arg, dest, prepare_event, NULL, err, sizeof err, NULL) != 0) {
        printf("Install failed: %s\n", err);
        return 1;
    }
    return 0;
}

static void finish(int code, int interactive) {
#ifdef _WIN32
    // launched by double-click: keep the console window open so the message can be read
    if (interactive) { fprintf(stderr, "\nPress Enter to close..."); getchar(); }
#else
    (void)interactive;
#endif
    exit(code);
}

int main(int argc, char **argv) {
#ifdef _WIN32
    setlocale(LC_CTYPE, ".UTF8");
#endif
    const char *rom_arg = NULL, *dest_arg = NULL;
    int no_gui = 0, prep = 0, setup = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--dest") && i + 1 < argc) dest_arg = argv[++i];
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) { usage(); return 0; }
        else if (!strcmp(argv[i], "--no-gui")) no_gui = 1;
        else if (!strcmp(argv[i], "--setup")) setup = 1;
        else if (!strcmp(argv[i], "--prepare")) prep = 1;
        else if (argv[i][0] != '-' && !rom_arg) rom_arg = argv[i];
        else { fprintf(stderr, "unknown argument: %s\n", argv[i]); usage(); return 1; }
    }
    // The GUI never searches for or installs an unselected ROM.
    if (setup && (prep || no_gui || dest_arg)) {
        fprintf(stderr,"--setup takes only an optional game file.\n");
        return 1;
    }
#ifdef _WIN32
    // Explorer creates a fresh console when a file is dropped on the EXE.
    // An existing shell or a redirected command should still get CLI output.
    DWORD ids[2], mode;
    if (argc == 2 && rom_arg && GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) &&
        GetConsoleProcessList(ids, 2) == 1) setup = 1;
#endif
    if (argc == 1 || setup) {
        int gui = gui_run(rom_arg);
        if (gui != GUI_NO_DISPLAY) return gui;
        fprintf(stderr,"Could not open the setup window. Use ogre-install --no-gui path/to/your-file.sfc\n");
        return 1;
    }
    int interactive = argc == 1 || (no_gui && argc == 2);
    char exe_dir[1100], fallback[1200];
    int have_exe = fs_exe_dir(exe_dir, sizeof exe_dir) == 0;
    const char *dest = dest_arg ? dest_arg : (have_exe ? exe_dir : NULL);
    if (!dest || !*dest || strlen(dest) > INSTALL_MAX_DEST) {
        fprintf(stderr, "error: choose a shorter destination with --dest DIR\n");
        finish(1, interactive && !prep);
    }
    if (prep) return prepare(rom_arg, dest);

    // Avoid truncating a supplied path and accidentally reading another file.
    const char *rom_path = rom_arg;
    if (!rom_path && !no_gui) {
        fprintf(stderr, "error: select a US SNES ROM or run ogre-install --setup\n");
        return 1;
    }
    if (!rom_path && no_gui && installer_file("ogre.sfc")) rom_path = "ogre.sfc";
    if (!rom_path && no_gui && have_exe) {
        snprintf(fallback, sizeof fallback, "%s/ogre.sfc", exe_dir);
        if (installer_file(fallback)) rom_path = fallback;
    }
    if (!rom_path) {
        fprintf(stderr, "error: ogre.sfc not found (looked in the current directory and next to ogre-install).\n"
                        "Pass the path to your Ogre Battle (USA) ROM, or drag the ROM onto ogre-install.\n");
        finish(1, interactive);
    }

    char err2[512];
    if (install_run(rom_path, dest, cli_event, NULL, err2, sizeof err2, NULL) != 0) {
        fprintf(stderr, "error: %s\n", err2);
        finish(1, interactive);
    }
    finish(0, interactive);
    return 0;
}

#endif
