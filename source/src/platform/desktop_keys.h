// Desktop keys are translated once, before a menu, editor or controller sees them.
// HD_TEST_DESKTOP lets the native QA build exercise all three shortcut tables.
#pragma once
#include <SDL.h>
#if defined(HD_TEST_DESKTOP)
# define DESKTOP_MAC (HD_TEST_DESKTOP == 2)
# define DESKTOP_LINUX (HD_TEST_DESKTOP == 1)
#elif defined(__APPLE__)
# define DESKTOP_MAC 1
# define DESKTOP_LINUX 0
#elif defined(__linux__)
# define DESKTOP_MAC 0
# define DESKTOP_LINUX 1
#else
# define DESKTOP_MAC 0
# define DESKTOP_LINUX 0
#endif

#define DK_ENTER (DESKTOP_MAC ? "Return" : "Enter")
#define DK_START (DESKTOP_MAC ? "RETURN" : "ENTER")
#define DK_SELECT (DESKTOP_MAC ? "R SHIFT / DEL" : "R SHIFT / BKSP")
#define DK_ERASE (DESKTOP_MAC ? "DELETE" : "BACKSPACE")
#define DK_CONFIRM (DESKTOP_MAC ? "X / RETURN" : "X / ENTER")
#define DK_FOCUS (DESKTOP_MAC ? "X / CMD+9" : "X / F9")

typedef enum { DK_SAVE,DK_LOAD,DK_LOCK,DK_WIDE,DK_FULL,DK_SHOT,DK_NAME,DK_CANCEL,DK_COUNT } DesktopAction;
typedef struct {
    SDL_Keycode original, alias;
    unsigned modifiers;
    const char *label;
} DesktopKey;

// An F-key remains available for each action. Compare modifier families
// (either side of a keyboard) exactly, so e.g. AltGr+S cannot save a state.
enum { DK_CTRL=1, DK_CMD=2, DK_ALT=4, DK_SHIFT=8 };
static const DesktopKey desktop_keys[DK_COUNT]={
#if DESKTOP_MAC
    {SDLK_F5, SDLK_s, DK_CMD, "CMD+S"},
    {SDLK_F7, SDLK_l, DK_CMD, "CMD+L"},
    {SDLK_F6, SDLK_6, DK_CMD, "CMD+6"},
    {SDLK_F8, SDLK_8, DK_CMD, "CMD+8"},
    {SDLK_F11,SDLK_f, DK_CTRL|DK_CMD, "CTRL+CMD+F"},
    {SDLK_F12,SDLK_p, DK_CMD, "CMD+P"},
    {SDLK_F9, SDLK_9, DK_CMD, "CMD+9"},
    {SDLK_F10,SDLK_0, DK_CMD, "CMD+0"}
#else
    {SDLK_F5,SDLK_s,DK_CTRL,"F5 / CTRL S"},
    {SDLK_F7,SDLK_l,DK_CTRL,"F7 / CTRL L"},
    {SDLK_F6,0,0,"F6"},
    {SDLK_F8,0,0,"F8"},
    {SDLK_F11,DESKTOP_LINUX ? SDLK_RETURN : 0,DK_ALT,"F11"},
    {SDLK_F12,0,0,"F12"},
    {SDLK_F9,0,0,"F9"},
    {SDLK_F10,0,0,"F10"}
#endif
};
#define DK_LABEL(which) (desktop_keys[which].label)

static inline unsigned desktop_modifiers(unsigned mod) {
    return ((mod&KMOD_CTRL)?DK_CTRL:0) | ((mod&KMOD_GUI)?DK_CMD:0) |
           ((mod&(KMOD_ALT|KMOD_MODE))?DK_ALT:0) | ((mod&KMOD_SHIFT)?DK_SHIFT:0);
}

// Returns false for an OS shortcut or an unrelated chord. Never let a
// modifier chord leak to menu navigation or a later keyboard-state poll.
// Keep key-up events intact, including Space when releasing a guide.
static inline int desktop_keydown(SDL_KeyboardEvent *e,Uint8 *blocked,int typing) {
    unsigned mod=desktop_modifiers(e->keysym.mod);
    if(!(mod&(DK_CTRL|DK_CMD|DK_ALT)))return 1;
    if(e->keysym.scancode>SDL_SCANCODE_UNKNOWN && e->keysym.scancode<SDL_NUM_SCANCODES)
        blocked[e->keysym.scancode]=1;
    if(e->repeat)return 0;
    SDL_Keycode k=e->keysym.sym;
    if(DESKTOP_LINUX && k==SDLK_KP_ENTER)k=SDLK_RETURN;
    for(int i=0;i<DK_COUNT;i++){
        const DesktopKey *b=desktop_keys+i;
        if(!b->alias || k!=b->alias || mod!=b->modifiers)continue;
        if(typing && !DESKTOP_MAC && (i==DK_SAVE || i==DK_LOAD))return 0;
        e->keysym.sym=b->original;
        return 1;
    }
    // Existing Ctrl shortcuts remain usable on a PC keyboard attached to a Mac.
    if(DESKTOP_MAC && mod==DK_CTRL && !typing && (k==SDLK_s || k==SDLK_l)){
        e->keysym.sym=k==SDLK_s ? SDLK_F5 : SDLK_F7;
        return 1;
    }
    return 0;
}
