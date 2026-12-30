// HD17. An explicit F6 release is separate from automatic gamepad release.
// A keyboard grab would interfere with desktop shortcuts such as Alt+Tab.
#pragma once
#include <SDL.h>
#include "ui/ui.h"

typedef struct {
    int active, disabled, failed, dirty;
    SDL_Rect rect;
    int controller, hidden;
} MapPointer;

static void map_ungrab(MapPointer *p, SDL_Window *win) {
    if (p->active) {
        SDL_SetWindowMouseRect(win, NULL);
        SDL_SetWindowMouseGrab(win, SDL_FALSE);
        p->active=0;
    }
}

static void map_release(MapPointer *p, SDL_Window *win) {
    map_ungrab(p,win);
    if (p->hidden) SDL_ShowCursor(SDL_ENABLE);
    p->hidden=0;
}

static SDL_Rect map_bounds(SDL_Renderer *ren) {
    int x=0, y=0, right=0, bottom=0;
    SDL_RenderLogicalToWindow(ren, 0, 0, &x, &y);
    SDL_RenderLogicalToWindow(ren, 256+2*ui_margin, 224, &right, &bottom);
    // Stay inside the picture even when the viewport has fractional edges.
    int dx = right-x > 4, dy = bottom-y > 4;
    return (SDL_Rect){x+dx, y+dy, right-x-2*dx, bottom-y-2*dy};
}

static void map_sync(MapPointer *p, SDL_Window *win, SDL_Renderer *ren, int focused) {
    if (!focused || p->disabled) {
        map_release(p,win);
        return;
    }
    if (p->controller) {
        // Leave the desktop free without replacing the sword with a
        // stationary Windows arrow over the game. Restore it on exit.
        map_ungrab(p,win);
        int inside=SDL_GetMouseFocus()==win;
        if (inside && SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE) SDL_ShowCursor(SDL_DISABLE);
        if (!inside && p->hidden) SDL_ShowCursor(SDL_ENABLE);
        p->hidden=inside;
        return;
    }
    SDL_Rect r = map_bounds(ren);
    if (p->active && !p->dirty && SDL_RectEquals(&p->rect,&r)) {
        // A window or driver reset can restore the OS arrow without
        // changing the viewport. F6 and loss of focus still release it.
        if (SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE) SDL_ShowCursor(SDL_DISABLE);
        return;
    }
    // The grab confines to the client area even if a driver cannot clip
    // to the narrower game viewport. Never release it between screens.
    SDL_SetWindowMouseGrab(win, SDL_TRUE);
    if (r.w>0 && r.h>0 && SDL_SetWindowMouseRect(win,&r)==0) p->failed=0;
    else {
        if (!p->failed) SDL_Log("Using full window for mouse lock: %s",
            r.w>0 && r.h>0 ? SDL_GetError() : "no logical viewport");
        SDL_SetWindowMouseRect(win,NULL);
        p->failed=1;
    }
    SDL_ShowCursor(SDL_DISABLE);
    p->rect = r;
    p->active = 1;
    p->hidden = 1;
    p->dirty = 0;
}

static int game_focused(SDL_Window *win) {
    return SDL_GetKeyboardFocus()==win &&
           !(SDL_GetWindowFlags(win)&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN));
}

static int map_input_enabled(SDL_Window *win) {
    return game_focused(win) && SDL_GetMouseFocus()==win && !(SDL_GetModState() & KMOD_ALT);
}
