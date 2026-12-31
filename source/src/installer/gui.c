// ogre-install window. Opens when ogre-install starts with no arguments and a display exists.
// The player drops ogre.sfc onto the window; the ROM is validated, the game data written and
// verified (same code as the command line: install.c), and a Play button starts the game.
// A path copied to the clipboard also works with Ctrl + V or Command + V.
//
// Test hooks (environment, for headless checks; not for players):
//   OGRE_INSTALL_DROP=path   handle path as if it had been dropped, after the first frame
//   OGRE_INSTALL_SHOT=prefix write <prefix>-idle|busy|done|error.png of the window
//   OGRE_INSTALL_DEST=dir    install into dir instead of the program's directory
//   OGRE_INSTALL_PLAY=1      after a successful install, click Play
// With OGRE_INSTALL_DROP set the window closes by itself once the result is shown (or Play ran).
#include "installer/gui.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "../platform/desktop_keys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <SDL_syswm.h>
#include <wchar.h>
#else
#include <spawn.h>
#ifdef __APPLE__
#include <crt_externs.h>
#endif
#endif
#include "installer/install.h"
#include "res/fsutil.h"
#include "res/png.h"

#define W 640
#define H 360

// ---- 5x7 bitmap font, ASCII 32..126, one byte per row (low 5 bits, MSB = left) ----
static const uint8_t FONT[95][7] = {
    {0,0,0,0,0,0,0},                                   /* space */
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04},              /* ! */
    {0x0A,0x0A,0,0,0,0,0},                             /* " */
    {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A},              /* # */
    {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04},              /* $ */
    {0x18,0x19,0x02,0x04,0x08,0x13,0x03},              /* % */
    {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D},              /* & */
    {0x0C,0x04,0x08,0,0,0,0},                          /* ' */
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02},              /* ( */
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08},              /* ) */
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00},              /* * */
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00},              /* + */
    {0,0,0,0,0x0C,0x04,0x08},                          /* , */
    {0,0,0,0x1F,0,0,0},                                /* - */
    {0,0,0,0,0,0x0C,0x0C},                             /* . */
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10},              /* / */
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},              /* 0 */
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},              /* 1 */
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F},              /* 2 */
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},              /* 3 */
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},              /* 4 */
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},              /* 5 */
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},              /* 6 */
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},              /* 7 */
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},              /* 8 */
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},              /* 9 */
    {0,0x0C,0x0C,0,0x0C,0x0C,0},                       /* : */
    {0,0x0C,0x0C,0,0x0C,0x04,0x08},                    /* ; */
    {0x01,0x02,0x04,0x08,0x04,0x02,0x01},              /* < */
    {0,0,0x1F,0,0x1F,0,0},                             /* = */
    {0x10,0x08,0x04,0x02,0x04,0x08,0x10},              /* > */
    {0x0E,0x11,0x01,0x02,0x04,0,0x04},                 /* ? */
    {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E},              /* @ */
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},              /* A */
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},              /* B */
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},              /* C */
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},              /* D */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},              /* E */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},              /* F */
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F},              /* G */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},              /* H */
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},              /* I */
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},              /* J */
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11},              /* K */
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},              /* L */
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},              /* M */
    {0x11,0x11,0x19,0x15,0x13,0x11,0x11},              /* N */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},              /* O */
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},              /* P */
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},              /* Q */
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},              /* R */
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},              /* S */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},              /* T */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},              /* U */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},              /* V */
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A},              /* W */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},              /* X */
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},              /* Y */
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},              /* Z */
    {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E},              /* [ */
    {0x10,0x10,0x08,0x04,0x02,0x01,0x01},              /* \ */
    {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E},              /* ] */
    {0x04,0x0A,0x11,0,0,0,0},                          /* ^ */
    {0,0,0,0,0,0,0x1F},                                /* _ */
    {0x08,0x04,0x02,0,0,0,0},                          /* ` */
    {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F},              /* a */
    {0x10,0x10,0x16,0x19,0x11,0x11,0x1E},              /* b */
    {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E},              /* c */
    {0x01,0x01,0x0D,0x13,0x11,0x11,0x0F},              /* d */
    {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E},              /* e */
    {0x06,0x09,0x08,0x1C,0x08,0x08,0x08},              /* f */
    {0x00,0x0F,0x11,0x11,0x0F,0x01,0x0E},              /* g */
    {0x10,0x10,0x16,0x19,0x11,0x11,0x11},              /* h */
    {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E},              /* i */
    {0x02,0x00,0x06,0x02,0x02,0x12,0x0C},              /* j */
    {0x10,0x10,0x12,0x14,0x18,0x14,0x12},              /* k */
    {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E},              /* l */
    {0x00,0x00,0x1A,0x15,0x15,0x15,0x15},              /* m */
    {0x00,0x00,0x16,0x19,0x11,0x11,0x11},              /* n */
    {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E},              /* o */
    {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10},              /* p */
    {0x00,0x00,0x0D,0x13,0x0F,0x01,0x01},              /* q */
    {0x00,0x00,0x16,0x19,0x10,0x10,0x10},              /* r */
    {0x00,0x00,0x0E,0x10,0x0E,0x01,0x1E},              /* s */
    {0x08,0x08,0x1C,0x08,0x08,0x09,0x06},              /* t */
    {0x00,0x00,0x11,0x11,0x11,0x13,0x0D},              /* u */
    {0x00,0x00,0x11,0x11,0x11,0x0A,0x04},              /* v */
    {0x00,0x00,0x11,0x11,0x15,0x15,0x0A},              /* w */
    {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11},              /* x */
    {0x00,0x11,0x11,0x11,0x0F,0x01,0x0E},              /* y */
    {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F},              /* z */
    {0x02,0x04,0x04,0x08,0x04,0x04,0x02},              /* { */
    {0x04,0x04,0x04,0x04,0x04,0x04,0x04},              /* | */
    {0x08,0x04,0x04,0x02,0x04,0x04,0x08},              /* } */
    {0,0,0x08,0x15,0x02,0,0},                          /* ~ */
};

// Descenders (g j p q y) are 9 rows tall: body on rows 2..6 like the other lowercase letters, tail below.
static const char DESC_CHARS[] = "gjpqy";
static const uint8_t DESC[5][9] = {
    {0,0,0x0F,0x11,0x11,0x11,0x0F,0x01,0x0E},          /* g */
    {0x02,0,0x06,0x02,0x02,0x02,0x02,0x12,0x0C},       /* j */
    {0,0,0x1E,0x11,0x11,0x11,0x1E,0x10,0x10},          /* p */
    {0,0,0x0F,0x11,0x11,0x11,0x0F,0x01,0x01},          /* q */
    {0,0,0x11,0x11,0x11,0x11,0x0F,0x01,0x0E},          /* y */
};

typedef enum { ST_IDLE, ST_BUSY, ST_DONE, ST_ERROR } GuiState;

typedef struct {
    SDL_Window *win;
    SDL_Surface *surf;
    GuiState state;
    char dest[1100];
    char file[300];       // base name of the dropped file
    char note[160];       // extra line, e.g. copier header
    char head[160];       // result headline
    char body[700];       // result explanation
    char label[80];       // current install step
    int step, total;
    int quit;
    const char *shot;     // OGRE_INSTALL_SHOT prefix or NULL
    int auto_exit;        // OGRE_INSTALL_DROP set
    int play_hint;        // OGRE_INSTALL_PLAY
    uint32_t c_bg, c_panel, c_text, c_dim, c_accent, c_good, c_bad, c_btn;
} Gui;

static const SDL_Rect PLAY_BTN = {170, 270, 140, 44};
static const SDL_Rect QUIT_BTN = {330, 270, 140, 44};
static const SDL_Rect DROP_BOX = {24, 82, W-48, 168};

static void rect(Gui *g, int x, int y, int w, int h, uint32_t c) {
    SDL_Rect r = {x, y, w, h};
    SDL_FillRect(g->surf, &r, c);
}

static int text_w(const char *s, int scale) { return (int)strlen(s) * 6 * scale; }

static void text(Gui *g, int x, int y, int scale, uint32_t c, const char *s) {
    for (; *s; s++, x += 6 * scale) {
        unsigned ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) ch = '?';
        const char *d = strchr(DESC_CHARS, (int)ch);
        const uint8_t *gl = d ? DESC[d - DESC_CHARS] : FONT[ch - 32];
        for (int row = 0; row < (d ? 9 : 7); row++)
            for (int col = 0; col < 5; col++)
                if (gl[row] & (0x10 >> col)) rect(g, x + col * scale, y + row * scale, scale, scale, c);
    }
}

// Word-wrapped text; long words are broken. Returns the y below the last line.
static int wrap(Gui *g, int x, int y, int maxw, int scale, uint32_t c, const char *s) {
    int per = maxw / (6 * scale);
    if (per < 4) per = 4;
    int lh = 10 * scale;
    char line[256];
    while (*s && y <= 186) {
        while (*s == ' ') s++;
        int n = 0, last_space = -1;
        while (s[n] && n < per && n < (int)sizeof line - 1) {
            if (s[n] == ' ') last_space = n;
            n++;
        }
        if (s[n] && last_space > 0 && n == per) n = last_space;
        memcpy(line, s, n);
        line[n] = 0;
        if (y==186 && s[n] && n>3) memcpy(line+n-3, "...", 3);
        text(g, x, y, scale, c, line);
        y += lh;
        s += n;
    }
    return y;
}

static void centered(Gui *g, int y, int scale, uint32_t c, const char *s) {
    text(g, (W - text_w(s, scale)) / 2, y, scale, c, s);
}

static void button(Gui *g, SDL_Rect r, const char *label) {
    rect(g, r.x, r.y, r.w, r.h, g->c_btn);
    rect(g, r.x, r.y, r.w, 2, g->c_accent);
    text(g, r.x + (r.w - text_w(label, 2)) / 2, r.y + (r.h - 14) / 2, 2, g->c_text, label);
}

static void dashed_box(Gui *g, SDL_Rect r, uint32_t c) {
    for (int x = r.x; x < r.x + r.w; x += 12) {
        int w = x + 6 > r.x + r.w ? r.x + r.w - x : 6;
        rect(g, x, r.y, w, 2, c);
        rect(g, x, r.y + r.h - 2, w, 2, c);
    }
    for (int y = r.y; y < r.y + r.h; y += 12) {
        int h = y + 6 > r.y + r.h ? r.y + r.h - y : 6;
        rect(g, r.x, y, 2, h, c);
        rect(g, r.x + r.w - 2, y, 2, h, c);
    }
}

// Keep paths and failure details inside the installer at every stage.
static void short_line(Gui *g, int y, const char *s) {
    char out[93];
    for (const unsigned char *p=(const unsigned char *)s; *p; ++p)
        if (*p < 32 || *p > 126) return; // path in this script cannot use the bitmap alphabet
    if (strlen(s)>92) {
        snprintf(out,sizeof out,"%.29s...%s",s,s+strlen(s)-60);
        s=out;
    }
    centered(g, y, 1, g->c_dim, s);
}

static void draw(Gui *g) {
    rect(g, 0, 0, W, H, g->c_bg);
    rect(g, 0, 0, W, 63, g->c_panel);
    rect(g, 0, 62, W, 2, g->c_accent);
    text(g, 24, 20, 3, g->c_text, "OGRE BATTLE");
    text(g, 456, 24, 2, g->c_accent, "HD50D  SETUP");
    rect(g, 24, 82, W-48, 168, g->c_panel);
    if (g->state == ST_IDLE || g->state == ST_ERROR) {
        dashed_box(g, DROP_BOX, g->state == ST_ERROR ? g->c_bad : g->c_accent);
        if (g->state == ST_IDLE) {
            centered(g, 103, 2, g->c_accent, "Drop your .sfc or .smc file here");
            centered(g, 140, 2, g->c_text, "Ogre Battle: The March of the Black Queen");
            centered(g, 165, 2, g->c_text, "SNES   /   USA");
#ifdef _WIN32
            centered(g, 204, 2, g->c_dim, "Click or press O to browse");
            centered(g, 227, 1, g->c_dim, "Ctrl + V pastes a file path");
#elif DESKTOP_MAC
            centered(g, 207, 2, g->c_dim, "Or paste the file path with Command + V");
#else
            centered(g, 207, 2, g->c_dim, "Or paste the file path with Ctrl + V");
#endif
        } else {
            centered(g, 97, 2, g->c_bad, g->head);
            wrap(g, 48, 126, 540, 2, g->c_text, g->body);
#ifdef _WIN32
            centered(g, 219, 2, g->c_accent, "Drop a file or click to try again.");
#else
            centered(g, 219, 2, g->c_accent, "Drop another file to try again.");
#endif
        }
        centered(g, 268, 2, g->c_text, "Use your unmodified, unzipped ROM.");
        centered(g, 295, 2, g->c_dim, "Any filename. Copier headers accepted.");
        centered(g, 322, 2, g->c_dim, "Your file stays untouched.");
    } else if (g->state == ST_BUSY) {
        centered(g, 106, 2, g->c_accent, "Installing game data");
        short_line(g, 139, g->file);
        rect(g, 60, 163, 520, 22, g->c_bg);
        int total = g->total ? g->total : 1;
        int done = (g->step > 0 ? g->step - 1 : 0) * 516 / total;
        rect(g, 62, 165, done, 18, g->c_accent);
        centered(g, 205, 1, g->c_text, g->label);
        centered(g, 288, 2, g->c_dim, "Please wait.");
    } else {
        centered(g, 109, 3, g->c_good, "Ready to play");
        centered(g, 155, 2, g->c_text, "Game data verified.");
        if (g->note[0]) centered(g, 188, 1, g->c_dim, g->note);
        else centered(g, 188, 1, g->c_dim, "To reinstall, drop your game file onto this window.");
        short_line(g, 214, g->dest);
        button(g, PLAY_BTN, "Play");
        button(g, QUIT_BTN, "Quit");
        centered(g, 329, 2, g->c_dim, DESKTOP_MAC?"Return to play   /   Esc to quit":"Enter to play   /   Esc to quit");
    }
    SDL_UpdateWindowSurface(g->win);
}

#include "res/player.h"
#ifdef OGRE_PLAYER
#define shot(g,name) ((void)0)
#else
static void shot(Gui *g, const char *name) {
    if (!g->shot) return;
    SDL_Surface *c = SDL_ConvertSurfaceFormat(g->surf, SDL_PIXELFORMAT_RGB888, 0);
    if (!c) return;
    uint32_t *px = malloc((size_t)W * H * 4);
    if (px) {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                px[y * W + x] = ((uint32_t *)((uint8_t *)c->pixels + y * c->pitch))[x] & 0xFFFFFF;
        char path[1100];
        snprintf(path, sizeof path, "%s-%s.png", g->shot, name);
        write_png(path, px, W, H);
        free(px);
    }
    SDL_FreeSurface(c);
}

#endif
static const char *base_name(const char *p) {
    const char *b = p;
    for (; *p; p++) if (*p == '/' || *p == '\\') b = p + 1;
    return b;
}

static void on_event(void *ud, InstallEvent ev, const char *txt, int step, int total) {
    Gui *g = ud;
    if (ev == IEV_HEADER) snprintf(g->note, sizeof g->note, "This ROM has a copier header. It was skipped.");
    else if (ev == IEV_STEP) {
        g->step = step;
        g->total = total;
        snprintf(g->label, sizeof g->label, "%s (%d of %d)", txt, step, total);
        draw(g);
        if (step == 6) shot(g, "busy");
        SDL_Event e;   // stay responsive; clicks and quit are handled after the install
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) g->quit = 1;
            if (e.type == SDL_DROPFILE || e.type == SDL_DROPTEXT) SDL_free(e.drop.file);
        }
    }
}

static void fail(Gui *g, const char *head, const char *body) {
    g->state = ST_ERROR;
    snprintf(g->head, sizeof g->head, "%s", head);
    snprintf(g->body, sizeof g->body, "%s", body);
}

static void handle_drop(Gui *g, const char *path) {
    snprintf(g->file, sizeof g->file, "%s", base_name(path));
    g->note[0] = 0;
    g->step = 0;
    g->total = 14;
    if (fs_is_dir(path)) {
        fail(g, "That is a folder.", "Open the folder and drop the SNES game file onto this window.");
        return;
    }
    g->state = ST_BUSY;
    snprintf(g->label, sizeof g->label, "Checking the ROM");
    draw(g);
    char err[512];
    RomStatus st;
    if (install_run(path, g->dest, on_event, g, err, sizeof err, &st) == 0) {
        g->state = ST_DONE;
        return;
    }
    switch (st) {
    case ROM_OK: {
        char b[600];
        snprintf(b, sizeof b, "%s.", err);
        fail(g, "The install failed.", b);
        break;
    }
    case ROM_ERR_OPEN:
    case ROM_ERR_READ:
        fail(g, "Cannot read that file.", "Check that the file exists and that you have permission to read it. Use an uncompressed SNES game file.");
        break;
    case ROM_ERR_SIZE:
        fail(g, "Wrong file.", "Use an uncompressed USA game file. Extract any ZIP archive first. Expected 1,572,864 bytes, plus an optional 512-byte header.");
        break;
    case ROM_ERR_TITLE:
        fail(g, "Wrong game.", "The internal title does not match Ogre Battle (USA) for the SNES. Choose the original US release.");
        break;
    case ROM_ERR_CRC:
        fail(g, "Wrong version or region.", "Choose the unmodified USA release for SNES. The selected file differs from the expected version or is damaged. Expected CRC32 ACFDB7B8.");
        break;
    default:
        fail(g, "The install failed.", err);
        break;
    }
}

static int in_rect(SDL_Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

// Resolve both programs from the actual executable directory. A file manager
// may have set a different working directory. Never run a shell command.
static int launch_game(Gui *g) {
    char exe_dir[1100], game[1200];
    if (fs_exe_dir(exe_dir, sizeof exe_dir)) {
        fail(g, "Cannot find the game folder.", "Start ogre-hd50d directly from the extracted game folder.");
        return -1;
    }
#ifdef _WIN32
    const char *suffix = ".exe";
#else
    const char *suffix = "";
#endif
    snprintf(game, sizeof game, "%s/ogre-hd50d%s", exe_dir, suffix);
#ifndef OGRE_PLAYER
    if (!fs_exists(game)) snprintf(game, sizeof game, "%s/ogre%s", exe_dir, suffix);
#endif
    if (!player_sibling(game) || !installer_file(game)) {
        fail(g, "Game program missing.", "Extract the whole HD50d package. Keep ogre-hd50d and ogre-install together.");
        return -1;
    }
#ifdef _WIN32
    // Quote both paths so spaces are preserved. Windows forbids quotes
    // inside path components. Use the explicit program path for launching.
    wchar_t exe[1200], dest[1200], line[2600];
    int ok = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,game,-1,exe,1200) &&
             MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,g->dest,-1,dest,1200);
    if (ok) {
        STARTUPINFOW si = {0};
        PROCESS_INFORMATION pi = {0};
        si.cb = sizeof si;
#ifdef OGRE_PLAYER
        int len = swprintf(line,2600,L"\"%ls\"",exe);
#else
        int len = swprintf(line,2600,L"\"%ls\" --data \"%ls\"",exe,dest);
#endif
        if (len>0 && CreateProcessW(exe,line,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return 0;
        }
    }
#else
    pid_t pid;
#ifdef OGRE_PLAYER
    char *av[] = {game, NULL};
#else
    char *av[] = {game, (char *)"--data", g->dest, NULL};
#endif
#ifdef __APPLE__
    char **envp = *_NSGetEnviron();
#else
    extern char **environ;
    char **envp = environ;
#endif
    if (!posix_spawn(&pid,game,NULL,NULL,av,envp)) return 0;
#endif
    fail(g, "Cannot start the game.", "Game data is installed. Check the executable permissions and start ogre-hd50d directly.");
    return -1;
}

static void click(Gui *g, int x, int y) {
    if (g->state != ST_DONE) return;
    if (in_rect(PLAY_BTN, x, y)) {
        if (launch_game(g) == 0) g->quit = 1;
    } else if (in_rect(QUIT_BTN, x, y)) g->quit = 1;
}

// A file arrived (real drop event, or the test hook): install it and show the result.
static void got_file(Gui *g, const char *path) {
    if (g->state != ST_BUSY) handle_drop(g, path);
    draw(g);
    if (g->state != ST_DONE && g->state != ST_ERROR) return;
    shot(g, g->state == ST_DONE ? "done" : "error");
#ifndef OGRE_PLAYER
    if (g->auto_exit) {
        if (g->state == ST_DONE && g->play_hint) click(g, PLAY_BTN.x + 1, PLAY_BTN.y + 1);
        g->quit = 1;
    }
#endif
}

static void paste_file(Gui *g) {
    char *clip = SDL_GetClipboardText();
    if (!clip) return;
    char *p = clip;
    while (*p==' ' || *p=='\t' || *p=='\r' || *p=='\n') ++p;
    size_t n = strlen(p);
    while (n && strchr(" \t\r\n", p[n-1])) p[--n] = 0;
    if (n>=2 && p[0]=='"' && p[n-1]=='"') {
        p[n-1]=0;
        ++p;
    }
    if (*p && !strpbrk(p,"\r\n")) got_file(g,p);
    SDL_free(clip);
}

#ifdef _WIN32
static void choose_file(Gui *g) {
    wchar_t filename[4096]={0};
    OPENFILENAMEW dlg={0};
    dlg.lStructSize=sizeof dlg;
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (SDL_GetWindowWMInfo(g->win,&info)) dlg.hwndOwner=info.info.win.window;
    dlg.lpstrTitle=L"Choose your Ogre Battle (USA) SNES ROM";
    dlg.lpstrFile=filename;
    dlg.nMaxFile=sizeof filename / sizeof *filename;
    dlg.lpstrFilter=L"SNES games (*.sfc, *.smc)\0*.sfc;*.smc\0All files\0*.*\0";
    dlg.nFilterIndex=1;
    dlg.Flags=OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | OFN_EXPLORER;
    if (GetOpenFileNameW(&dlg)) {
        char path[16384];
        if (WideCharToMultiByte(CP_UTF8,0,filename,-1,path,sizeof path,NULL,NULL)) {
            got_file(g,path);
            return;
        }
        fail(g,"Cannot read that path.","Move your file to a shorter path and try again.");
    } else if (CommDlgExtendedError()) {
        fail(g,"Cannot open the file picker.","Drop your SNES file here or paste its path with Ctrl + V.");
    }
    draw(g);
}
#endif

int gui_run(const char *selected) {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return GUI_NO_DISPLAY;
    Gui g;
    memset(&g, 0, sizeof g);
    g.win = SDL_CreateWindow("Ogre Battle HD50d Setup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, W, H, 0);
    g.surf = g.win ? SDL_GetWindowSurface(g.win) : NULL;
    if (!g.surf) {
        if (g.win) SDL_DestroyWindow(g.win);
        SDL_Quit();
        return GUI_NO_DISPLAY;
    }
    g.c_bg = SDL_MapRGB(g.surf->format, 0x0C, 0x11, 0x27);
    g.c_panel = SDL_MapRGB(g.surf->format, 0x17, 0x23, 0x47);
    g.c_text = SDL_MapRGB(g.surf->format, 0xFF, 0xF8, 0xDE);
    g.c_dim = SDL_MapRGB(g.surf->format, 0xC5, 0xD3, 0xEC);
    g.c_accent = SDL_MapRGB(g.surf->format, 0xF5, 0xCB, 0x78);
    g.c_good = SDL_MapRGB(g.surf->format, 0x5F, 0xD0, 0x8A);
    g.c_bad = SDL_MapRGB(g.surf->format, 0xF0, 0x6B, 0x6B);
    g.c_btn = SDL_MapRGB(g.surf->format, 0x2E, 0x3A, 0x5C);

#ifdef OGRE_PLAYER
    const char *td = NULL;
#else
    const char *td = getenv("OGRE_INSTALL_DEST");
#endif
    int bad_path;
    if (td && *td) bad_path = snprintf(g.dest, sizeof g.dest, "%s", td) > INSTALL_MAX_DEST;
    else bad_path = fs_exe_dir(g.dest, sizeof g.dest) != 0 || strlen(g.dest)>INSTALL_MAX_DEST;
    if (bad_path) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Ogre Battle HD50d Setup",
            "The game folder path is too long or unavailable. Move the package to a shorter writable path and open setup again.", g.win);
        SDL_DestroyWindow(g.win);
        SDL_Quit();
        return 1;
    }
#ifdef OGRE_PLAYER
    const char *drop=selected;
#else
    g.shot = getenv("OGRE_INSTALL_SHOT");
    if (g.shot && !*g.shot) g.shot = NULL;
    const char *drop = getenv("OGRE_INSTALL_DROP");
    if (drop && !*drop) drop = NULL;
    g.auto_exit = drop != NULL;
    if (selected) drop = selected;
    const char *pl = getenv("OGRE_INSTALL_PLAY");
    g.play_hint = pl && *pl == '1';

#endif
    if (!drop && install_is_current(g.dest)) g.state = ST_DONE;
    draw(&g);
    shot(&g, g.state == ST_DONE ? "done" : "idle");
#ifndef OGRE_PLAYER
    if (!drop && g.state == ST_DONE && g.play_hint) {
        click(&g, PLAY_BTN.x + 1, PLAY_BTN.y + 1);
        g.quit=1;
    }
#endif
    if (drop) got_file(&g, drop);   // stands in for a drop event (SDL cannot be fed one headless)
    while (!g.quit) {
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 100)) continue;
        if (e.type == SDL_QUIT) g.quit = 1;
        else if (e.type==SDL_DROPTEXT) SDL_free(e.drop.file);
        else if (e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_v &&
                 (desktop_modifiers(e.key.keysym.mod)==DK_CTRL ||
                  (DESKTOP_MAC && desktop_modifiers(e.key.keysym.mod)==DK_CMD))) paste_file(&g);
        else if(e.type==SDL_KEYDOWN && (e.key.keysym.mod & (KMOD_CTRL|KMOD_ALT|KMOD_GUI|KMOD_MODE))) continue;
#ifdef _WIN32
        else if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_o) choose_file(&g);
        else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT &&
                 in_rect(DROP_BOX,e.button.x,e.button.y)) choose_file(&g);
#endif
        else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) g.quit = 1;
        else if (e.type == SDL_KEYDOWN && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER))
            click(&g, PLAY_BTN.x + 1, PLAY_BTN.y + 1);
        else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) click(&g, e.button.x, e.button.y);
        else if (e.type == SDL_DROPFILE) {
            if (e.drop.file) {
                got_file(&g, e.drop.file);
                SDL_free(e.drop.file);
            }
        } else if (e.type == SDL_WINDOWEVENT) draw(&g);
    }
    SDL_DestroyWindow(g.win);
    SDL_Quit();
    return 0;
}
