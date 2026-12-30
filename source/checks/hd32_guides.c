// Both guide entry points share a binding table. Check both final layouts.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include "res/png.h"

static GuideCanvas canvas;
static int matches(const char *label,int left,int right) {
    int n=0;
    for(int i=0;i<canvas.count;i++) {
        GuideLine *l=canvas.lines+i;
        if(l->x>=left && l->x<=right && !strcmp(label,l->s))n++;
    }
    return n;
}
static void check(int type,int ctx,int menu) {
    const int rename=(ctx&GUIDE_PAGE_MASK)==GUIDE_RENAME;
    if(menu) {
        PauseMenu m={.page=PM_CONTROLS,.context=ctx,.pw=488,.ph=340,.type=type};
        pm_controls(&m,&canvas);
    } else if(type<0) gd_keyboard_layout(&canvas,ctx);
    else gd_pad_layout(&canvas,type,1u<<SDL_CONTROLLER_BUTTON_B,ctx);
    assert(matches("PAUSE MENU",0,488)==1);
    if(type<0) {
        assert(matches("ESC",320,379)==1);
        for(int i=0;i<canvas.count;i++) {
            GuideLine *l=canvas.lines+i;
            if(l->x>=320 && l->x<=379 && l->y>58 && l->y<216)
                assert(gd_measure(l->s,l->size)<=l->limit);
        }
        assert(matches("PAUSE MENU",380,488)==1);
        assert(matches(DK_LABEL(DK_LOCK),320,379) && matches(DK_LABEL(DK_WIDE),320,379));
        assert(matches(DK_LABEL(DK_FULL),320,379) && matches(DK_LABEL(DK_SHOT),320,379));
        assert(matches("SAVE STATE",380,488)==!rename);
        assert(matches("LOAD STATE",380,488)==!rename);
        if(rename)assert(matches(DK_LABEL(DK_CANCEL),100,210) && matches(DK_LABEL(DK_NAME),100,210));
        return;
    }
    assert(matches("PAUSE MENU",0,160)==1);
    assert(matches("+",230,260)==0);
    GuideRow select;
    gd_pad_actions(type,ctx,&select);
    for(unsigned i=0;i<PAD_SHORTCUT_COUNT;i++) {
        const PadShortcut *s=pad_shortcuts+i;
        assert(s->button!=SDL_CONTROLLER_BUTTON_B && s->action!=PAD_MENU);
        const char *caption=s->action==PAD_SELECT?select.label:
            s->action==PAD_PAUSE && (ctx&GUIDE_PAUSED)?"RESUME":s->caption;
        assert(matches(caption,380,480)==(!rename || !!(s->action&PAD_WHILE_RENAMING)));
    }
}
static void picture(const char *dir,int type,int context,const char *name) {
    static uint32_t pixels[984*688];
    char path[1400];
    check(type,context,1);
    gd_raster(&canvas,492,344,pixels,984,984,688);
    snprintf(path,sizeof path,"%s/%s.png",dir,name);
    write_png(path,pixels,984,688);
}
int main(int argc,char **argv) {
    int types[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_XBOX360,
        SDL_CONTROLLER_TYPE_PS3,SDL_CONTROLLER_TYPE_PS4,SDL_CONTROLLER_TYPE_PS5,
        SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,SDL_CONTROLLER_TYPE_UNKNOWN};
    int layouts=0;
    for(unsigned k=0;k<SDL_arraysize(types);k++) {
        int t=types[k];
        hint_layout(&canvas,t);
        assert(matches("GUIDE",0,110) && matches("FULLSCREEN",0,110) && matches("WIDESCREEN",0,110));
        assert(!matches("PAUSE MENU",0,488));
        if(t<0)assert(matches(DK_LABEL(DK_WIDE),100,210) && matches(DK_LABEL(DK_FULL),100,210) && matches("SPACE",100,210));
        else assert(matches(guide_layout(t).lt,100,210)==3);
        if(t<0) {
            assert(canvas.count==7);
            for(int row=0;row<2;row++) {
                GuideLine *a=canvas.lines+row*2,*b=a+1;
                assert(a->x+gd_measure(a->s,a->size)+6 < b->x-b->limit/2);
                assert(gd_measure(b->s,b->size)<=b->limit);
            }
        }
        for(int p=0;p<GUIDE_PAGE_COUNT;p++)for(int i=0;i<4;i++) {
            int ctx=p|(i&1?GUIDE_PAUSED:0);
            if(i&2) {
                if(p==GUIDE_RENAME || p==GUIDE_NEW_NAME)ctx|=GUIDE_EMPTY;
                if(p==GUIDE_ITEMS || p==GUIDE_LIST || p==GUIDE_SHOP)ctx|=GUIDE_HELP|GUIDE_PAGED;
                if(p==GUIDE_EDIT || p==GUIDE_DETAIL || p==GUIDE_HEADER)ctx|=GUIDE_FIXED;
            }
            check(t,ctx,0); check(t,ctx,1); layouts+=2;
        }
    }
    printf("PASS %d screens, %zu input profiles, %d live and menu layout checks. One pause menu label per view.\n",
        GUIDE_PAGE_COUNT,SDL_arraysize(types),layouts);
    if(argc>1) {
        picture(argv[1],SDL_CONTROLLER_TYPE_XBOXONE,GUIDE_PLAY,"xbox");
        picture(argv[1],SDL_CONTROLLER_TYPE_PS5,GUIDE_RENAME,"ps");
        picture(argv[1],SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,GUIDE_MAP_MENU,"pro");
        picture(argv[1],-1,GUIDE_MAP_MENU,"keys");
        picture(argv[1],-1,GUIDE_PLAY,"field");
        picture(argv[1],-1,GUIDE_RENAME,"rename");
        picture(argv[1],-1,GUIDE_TITLE_BOTH,"title");
        hint_layout(&canvas,-1);
        static uint32_t px[HINT_KEYS*HINT_H*9];
        gd_raster(&canvas,HINT_KEYS,HINT_H,px,HINT_KEYS*3,HINT_KEYS*3,HINT_H*3);
        char file[1400];snprintf(file,sizeof file,"%s/hint.png",argv[1]);
        write_png(file,px,HINT_KEYS*3,HINT_H*3);
    }
    return 0;
}
