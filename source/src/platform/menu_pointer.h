// HD16. The sword tracks the mouse and the native selector tracks the choice.
// Draw in logical pixels above both textures, never in game memory.
#pragma once
#include <SDL.h>
#include "ui/ui.h"

enum { SWORD_SIZE = 11 };
static SDL_Texture *make_sword(SDL_Renderer *ren) {
    // Transparent, outline, silver, steel shadow, steel light, gold,
    // pommel highlight and leather. The upper-left tip is the hotspot.
    static const uint32_t colors[]={
        0,0xff0b0811,0xfff7ffff,0xff45697d,0xff9ed1d9,
        0xffffc64a,0xffffffe0,0xff923f18
    };
    static const char rows[SWORD_SIZE][SWORD_SIZE+1]={
        "11100000000",
        "12210000000",
        "14221000000",
        "01342100000",
        "00134210010",
        "00013421151",
        "00001316510",
        "00000165110",
        "00001511751",
        "00015101561",
        "00001000110"
    };
    uint32_t pixels[SWORD_SIZE*SWORD_SIZE];
    for (int y=0;y<SWORD_SIZE;y++)
        for (int x=0;x<SWORD_SIZE;x++)
            pixels[y*SWORD_SIZE+x]=colors[rows[y][x]-'0'];
    SDL_Texture *t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,
                                     SDL_TEXTUREACCESS_STATIC,SWORD_SIZE,SWORD_SIZE);
    if (t && (SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND)<0 ||
              SDL_UpdateTexture(t,NULL,pixels,4*SWORD_SIZE)<0)) {
        SDL_DestroyTexture(t);
        t=NULL;
    }
    return t;
}

typedef struct {
    int x,y,valid,pad;
    uint64_t last_use;
} MenuPointer;

// Track presentation separately. Mouse motion during a pause, or over a
// decorative margin, must never be submitted to a game input handler.
static void menu_pointer_event(MenuPointer *p, const SDL_Event *e) {
    if (e->type==SDL_MOUSEMOTION) {
        p->x=e->motion.x; p->y=e->motion.y;
        p->valid=1;
    } else if (e->type==SDL_MOUSEBUTTONDOWN) {
        p->x=e->button.x; p->y=e->button.y;
        p->valid=1;
    } else if (e->type!=SDL_MOUSEWHEEL) return;
    p->last_use=SDL_GetPerformanceCounter();
    p->pad=0;
}

static void menu_pointer_prepare(MenuPointer *p, SDL_Renderer *ren, int enabled,
                                 int paused, uint64_t now, uint64_t freq) {
    if (!p->valid) {
        // A stationary mouse need not send an event after F8, F11 or
        // a load. Recover the display position without sending input.
        int wx,wy;
        float lx=0,ly=0;
        SDL_GetMouseState(&wx,&wy);
        SDL_RenderWindowToLogical(ren,wx,wy,&lx,&ly);
        p->x=(int)lx; p->y=(int)ly;
    }
    int w=256+2*ui_margin;
    if (p->x<0) p->x=0;
    if (p->x>=w) p->x=w-1;
    if (p->y<0) p->y=0;
    if (p->y>=224) p->y=223;
    int recent=p->last_use && now-p->last_use<3*freq;
    ui_pointer_choose(p->x-ui_margin,p->y,enabled,paused,recent,p->pad);
}

static void menu_pointer_draw(SDL_Renderer *ren, SDL_Texture *sword, const MenuPointer *p) {
    if (!sword || !ui_menu_sword()) return;
    int x=p->x, y=p->y, w=256+2*ui_margin;
    int left=x+SWORD_SIZE>w, up=y+SWORD_SIZE>224;
    // Command hands point up from beneath their icon. Keep the hilt
    // above them. The active sprite sets the direction, so an animated
    // fingertip cannot keep flipping the blade as the mouse rests.
    UiPointer native=ui_visible_pointer();
    if ((native==UI_POINTER_ICON || native==UI_POINTER_BATTLE) && y>=SWORD_SIZE-1)
        up=1;
    SDL_Rect dest={x-left*(SWORD_SIZE-1),y-up*(SWORD_SIZE-1),SWORD_SIZE,SWORD_SIZE};
    SDL_RenderCopyEx(ren,sword,NULL,&dest,0,NULL,(SDL_RendererFlip)(
        (left?SDL_FLIP_HORIZONTAL:0) | (up?SDL_FLIP_VERTICAL:0)));
}
