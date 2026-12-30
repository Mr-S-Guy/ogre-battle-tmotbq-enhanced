// Exercise the actual engine hooks, virtual video chip and HD renderer without any game data.
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "snes.h"
#include "hooks.h"
#include "hdtext.h"
#include "game/wram.h"
#include "platform/hdfont.h"
#include "ui/ui.h"
#define SDL_MAIN_HANDLED
#include "platform/map_pointer.h"
static void click_rows(int kind,int pitch,int y0) {
    memset(g_wram,0,sizeof g_wram);
    g_wram[RAM_TEXT_WINDOW_KIND]=kind;
    g_wram[RAM_CHOICE_COUNT]=5;
    g_wram[RAM_CHOICE_MAXCOL]=15;
    g_wram[RAM_TEXT_ORG_ROW]=(kind==2?5:0);
    g_wram[RAM_TEXTWIN_Y]=24;
    for(int i=0;i<5;i++){
        g_wram[RAM_CHOICE_TABLE+2*i]=i*(kind==7?1:2);
        g_wram[RAM_CHOICE_TABLE+2*i+1]=1;
    }
    HookFn poll=hook_find(HOOK_KEY(0,0xe8d9,1,0));assert(poll);
    for(int x=14;x<=26;x++) {
        for(int i=0;i<5;i++){
            int y=y0+i*pitch+3;
            ui_mouse_move(x,y);ui_mouse_click(x,y,UI_CLICK_LEFT);
            assert(poll()==1 && cpu.pc==0xe8e4 && ram8(RAM_CHOICE_INDEX)==i);
            assert(ui_hovered_target()==i);
        }
    }
}
int main(void) {
    hooks_install_all();g_hd_text=1;
    click_rows(6,16,12);click_rows(7,16,31);click_rows(2,13,32);
    UiTarget rows[]={{5,6,60,14,0},{5,14,60,14,1},{5,22,60,14,2}};
    ui_list_fit(rows,3);
    assert(rows[0].h==8 && rows[1].h==8 && rows[2].y==25);
    UiTarget horizontal[]={{0,20,28,16,0},{30,20,28,16,1}};
    ui_list_fit(horizontal,2);assert(horizontal[0].y==20&&horizontal[1].y==20);
    puts("195 click and hover pairs passed, plus overlap and horizontal guards.");
    HookFn move=hook_find(HOOK_KEY(0,0xb1e0,1,0));
    HookFn edge=hook_find(HOOK_KEY(0,0xb590,1,0));
    assert(move && edge);
    memset(g_wram, 0, sizeof g_wram);
    g_rptr[1]=g_wram+0x1000;
    const int cases[][4]={
        {0,110,-1,0},{7,99,-1,0},{255,100,1,0},{248,110,1,0},
        {112,0,0,-1},{130,7,0,-1},{120,223,0,1},{112,216,0,1},
        {0,0,-1,-1},{255,0,1,-1},{0,223,-1,1},{255,223,1,1}
    };
    for (int i=0; i<12; ++i) {
        int x=cases[i][0],y=cases[i][1],dx=cases[i][2],dy=cases[i][3];
        cpu.s=0x1f00;
        g_frame_count++;
        g_wram[0x14e7]=0; // test the first input before the clamp catches up
        ui_mouse_move(x,y);
        assert(move()==1 && ui_map_active());
        assert(ram8(RAM_MAPCUR_X)==(dx<0?7:dx>0?232:x));
        assert(ram8(RAM_MAPCUR_Y)==(dy<0?7:dy>0?200:y));
        assert(edge()==1 && cpu.pc==0xb5ec && (int16_t)cpu.x==6*dx && (int16_t)cpu.y==6*dy);
        assert(!edge()); // immediate request consumed
        g_wram[0x14e7]=3;
        g_frame_count++;
        ui_end_frame();
        assert(move() && edge() && (int16_t)cpu.x==6*dx && (int16_t)cpu.y==6*dy);
        g_wram[RAM_MAP_BUSY]=1;
        assert(!edge());
        g_wram[RAM_MAP_BUSY]=0;
    }
    ui_pointer_leave();
    assert(!move() && !edge());
    ui_mouse_move(128,112);
    assert(move() && !edge() && ram8(RAM_MAPCUR_X)==128 && ram8(RAM_MAPCUR_Y)==112);
    ui_mouse_move(8,8);assert(move() && !edge());
    ui_mouse_move(247,215);assert(move() && !edge());
    ui_mouse_move(0,100);g_wram[RAM_MAP_BUSY]=1;
    assert(move() && !edge());
    g_wram[RAM_MAP_BUSY]=0;
    ui_mouse_move(126,102);ui_mouse_click(126,102,UI_CLICK_LEFT);
    assert(move() && !edge() && ram8(RAM_MAPCUR_X)==126 && ram8(RAM_MAPCUR_Y)==102);
    puts("Immediate and held scroll passed on 4 sides, corners and strip boundaries. Busy, exit, center and click checks passed.");
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    const int sizes[][2]={{768,672},{1920,1080},{2560,1440},{800,1000},{1277,719},{3840,2160}};
    for (int i=0; i<6; ++i) {
        int w=sizes[i][0],h=sizes[i][1];
        SDL_Window *win=SDL_CreateWindow("Test",0,0,w,h,0);assert(win);
        SDL_Renderer *ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(ren);
        assert(SDL_RenderSetLogicalSize(ren,256,224)==0);
        MapPointer p={0};
        ui_mouse_move(128,112);
        move();
        map_sync(&p,win,ren,1);
        const SDL_Rect *r=SDL_GetWindowMouseRect(win);
        assert(p.active && r && SDL_RectEquals(r,&p.rect));
        printf("%dx%d -> %d,%d %dx%d\n",w,h,r->x,r->y,r->w,r->h);
        assert(r->x>=0 && r->y>=0 && r->x+r->w<=w && r->y+r->h<=h);
        assert(abs(2*r->x+r->w-w)<=4 && abs(2*r->y+r->h-h)<=4);
        float l,t,right,bottom;
        SDL_RenderWindowToLogical(ren,r->x,r->y,&l,&t);
        SDL_RenderWindowToLogical(ren,r->x+r->w-1,r->y+r->h-1,&right,&bottom);
        assert(l>=0 && l<8 && t>=0 && t<8 && right>=248 && right<256 && bottom>=216 && bottom<224);
        map_sync(&p,win,ren,0);assert(!p.active && !SDL_GetWindowMouseRect(win));
        p.disabled=1;map_sync(&p,win,ren,1);assert(!p.active);
        p.disabled=0;map_sync(&p,win,ren,1);assert(p.active);
        ui_begin_dialog("text choice");map_sync(&p,win,ren,1);
        assert(p.active && !ui_map_active());
        map_sync(&p,win,ren,0);assert(!p.active);
        map_sync(&p,win,ren,1);assert(p.active);
        p.disabled=1;map_sync(&p,win,ren,1);assert(!p.active);
        p.disabled=0;map_sync(&p,win,ren,1);assert(p.active);
        for(int j=0;j<16;j++)ui_end_frame();
        map_sync(&p,win,ren,1);assert(p.active);
        ui_begin_dialog("message window: close");
        ui_begin_targets("options");map_sync(&p,win,ren,1);assert(p.active);
        map_sync(&p,win,ren,1);assert(p.active && !ui_map_active());
        move();ui_pointer_leave();map_sync(&p,win,ren,1);assert(p.active);
        ui_mouse_move(122,122);map_sync(&p,win,ren,1);assert(p.active);
        for(int j=0;j<12;j++) ui_end_frame();
        map_sync(&p,win,ren,1);assert(p.active);
        ui_begin_targets(NULL);map_sync(&p,win,ren,1);
        assert(p.active && SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE);
        map_release(&p,win);assert(!SDL_GetWindowMouseRect(win));
        assert(SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE);
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
    }
    SDL_Quit();
    puts("SDL rectangle, focus gate, lock toggle, dialogue, menu, leave and expiry checks passed (dummy video).");
    return 0;
}
