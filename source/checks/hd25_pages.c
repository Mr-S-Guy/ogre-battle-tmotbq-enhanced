// Static renderer and binding regressions. Uses only the original UI shapes
// in the port. An optional output directory receives PNG contact sheets.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define SDL_MAIN_HANDLED
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "res/png.h"
static GuideCanvas c;
static int label(GuideActions a,int button,const char *caption) {
    for (int i=0;i<a.count;i++)
        if(a.row[i].button==button && !strcmp(a.row[i].label,caption)) return 1;
    return 0;
}
static void check(int type) {
    int ok=pad_south_confirm(type)?0:1, back=1-ok;
    assert(label(gd_actions(type,GUIDE_VIEW),ok,"RETURN"));
    assert(label(gd_actions(type,GUIDE_VIEW),back,"RETURN"));
    assert(label(gd_actions(type,guide_with(GUIDE_SUBCOMMAND,14)),ok,"BUY ITEM"));
    assert(label(gd_actions(type,guide_with(GUIDE_SUBCOMMAND,35)),ok,"SELL ITEM"));
    assert(label(gd_actions(type,guide_with(GUIDE_SUBCOMMAND,1)),ok,"VIEW FLAG"));
    assert(label(gd_actions(type,GUIDE_TARGET),ok,"SET TARGET"));
    assert(label(gd_actions(type,GUIDE_ERASE),ok,"REVIEW ERASE"));
    assert(label(gd_actions(type,GUIDE_MUSIC),back,"PLAY"));
    assert(label(gd_actions(type,GUIDE_MUSIC),ok,"STOP"));
    assert(label(gd_actions(type,GUIDE_WORLD),3,"OPEN MENU"));
    assert(label(gd_actions(type,GUIDE_WORLD),GD_STICK_PAN,"PAN L / R"));
    assert(!label(gd_actions(type,GUIDE_WORLD|GUIDE_UNFOLDED),GD_STICK_PAN,"PAN L / R"));
    assert(label(gd_actions(type,GUIDE_TARGET),GD_STICK_PAN,"PAN CAMERA"));
    assert(label(gd_actions(type,GUIDE_AIM_UNIT),GD_STICK_PAN,"PAN CAMERA"));
    assert(label(gd_actions(type,GUIDE_TAROT),ok,"USE CARD"));
    assert(label(gd_actions(type,GUIDE_TAROT),back,"CARD LIST"));
    assert(label(gd_actions(type,GUIDE_MAP_OPTION),SDL_CONTROLLER_BUTTON_BACK,"ROW HELP"));
    assert(!label(gd_actions(type,GUIDE_OPTION),SDL_CONTROLLER_BUTTON_BACK,"ROW HELP"));
    assert(!label(gd_actions(type,GUIDE_DEPLOY),SDL_CONTROLLER_BUTTON_BACK,"MENU HELP"));
    assert(label(gd_actions(type,GUIDE_AMOUNT),GD_DOWN,"INCREASE"));
    assert(label(gd_actions(type,GUIDE_AMOUNT),GD_UP,"DECREASE"));
    for (int page=0;page<GUIDE_PAGE_COUNT;page++) {
        int key=page|(page==GUIDE_ITEMS?GUIDE_PAGED|GUIDE_HELP:0);
        GuideActions a=gd_actions(type,key);
        assert(a.count>=1 && a.count<=8 && a.heading);
        assert(*a.heading);
        if (page==GUIDE_PLAY) {
            assert(label(a,SDL_CONTROLLER_BUTTON_Y,"MAP MENU"));
            assert(label(a,GD_PAN,"PAN"));
            assert(label(a,SDL_CONTROLLER_BUTTON_LEFTSHOULDER,"UNIT LIST"));
            assert(label(a,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"ZOOM"));
        }
        if (page==GUIDE_AMOUNT) {
            assert(!strcmp(gd_actions(type,guide_with(page,14)).heading,"SHOP / BUY"));
            assert(!strcmp(gd_actions(type,guide_with(page,35)).heading,"SHOP / SELL"));
        }
        if (page!=GUIDE_PLAY) assert(!label(a,SDL_CONTROLLER_BUTTON_START,"MAP PAUSE"));
        gd_pad_layout(&c,type,0,key);
        int stick_labels=0;
        for(int n=0;n<c.count;n++) if (!strcmp(c.lines[n].s,"R STICK")) stick_labels++;
        assert(stick_labels==(page==GUIDE_PLAY || page==GUIDE_WORLD ||
                              page==GUIDE_TARGET || page==GUIDE_AIM_UNIT));
        assert(c.px[3][50]==0xffffffca);
        a=gd_actions(type,key|GUIDE_PAUSED);
        for (int k=0;k<a.count;k++) assert(a.row[k].dim == (a.row[k].button!=-1));
        gd_pad_layout(&c,type,1,key|GUIDE_PAUSED);
        assert(c.count && c.count<96);
        assert(!strcmp(a.heading,gd_actions(type,key).heading));
    }
    printf("PASS %s %d pages, directional hints, contextual actions and pause.\n",guide_layout(type).title,GUIDE_PAGE_COUNT);
}
static void preview(const char *dir) {
    enum { W=4*GD_TW+48, H=6*GD_TH+64, HW=4*HINT_PAD+48, HH=4*HINT_H+48 };
    static uint32_t px[H*W],part[4*GD_TW*GD_TH];
    int types[]={SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    int pages[]={GUIDE_PLAY,guide_with(GUIDE_AMOUNT,14),GUIDE_ERASE};
    char path[1200];
    for(int i=0;i<H*W;i++) px[i]=0xff080d25;
    for(int i=0;i<6;i++) {
        if(i%2) gd_pad_layout(&c,types[i/2],0,pages[i/2]);
        else gd_keyboard_layout(&c,pages[i/2]);
        int x=16+(i%2)*(2*GD_TW+16),y=16+(i/2)*(2*GD_TH+16);
        gd_raster(&c,GD_TW,GD_TH,part,GD_TW*2,GD_TW*2,GD_TH*2);
        for(int j=0;j<GD_TH*2;j++) for(int k=0;k<GD_TW*2;k++) {
            uint32_t p=part[j*GD_TW*2+k]; px[(y+j)*W+x+k]=gd_mix(0xff080d25,p,p>>24);
        }
    }
    snprintf(path,sizeof path,"%s/Guide-Pages.png",dir);write_png(path,px,W,H);
    for(int i=0;i<HW*HH;i++) px[i]=0xff080d25;
    for(int i=0;i<4;i++) {
        hint_layout(&c,i?types[i-1]:-1);
        int w=i?HINT_PAD:HINT_KEYS;
        int x=16+(i%2)*(2*HINT_PAD+16)+(HINT_PAD-w),y=16+(i/2)*(2*HINT_H+16);
        gd_raster(&c,w,HINT_H,part,w*2,w*2,HINT_H*2);
        for(int j=0;j<HINT_H*2;j++) for(int k=0;k<w*2;k++) {
            uint32_t p=part[j*w*2+k]; px[(y+j)*HW+x+k]=gd_mix(0xff080d25,p,p>>24);
        }
    }
    snprintf(path,sizeof path,"%s/Startup-Controls.png",dir);write_png(path,px,HW,HH);
}
int main(int argc,char **argv) {
    const int types[]={SDL_CONTROLLER_TYPE_XBOXONE, SDL_CONTROLLER_TYPE_XBOX360, SDL_CONTROLLER_TYPE_PS3,
       SDL_CONTROLLER_TYPE_PS4,SDL_CONTROLLER_TYPE_PS5, SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO, SDL_CONTROLLER_TYPE_UNKNOWN};
    for (unsigned i=0;i<sizeof(types)/sizeof(*types);i++) check(types[i]);
    if(argc>1) preview(argv[1]);
    return 0;
}
