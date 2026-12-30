#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "core/hooks.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
// Send the same base numbers used by each preview through the unmodified
// battle setup. The native routine is the oracle, not a duplicate formula.
#define __wrap_headless_run leader_check
#include "hd40_leader.c"
#undef __wrap_headless_run
static GuideCanvas card;
static int visible(const char *want) {
    for(int i=0;i<card.count;i++) if(strstr(card.lines[i].s,want))return 1;
    return 0;
}
static void compare_card(PauseMenu *m,int id,int pin) {
    BookPair p=book_pair(id,pin);
    assert(book_can_lead(p.lead) && p.member>0 && p.member<=81);
    if(pin)assert(pin==p.lead && p.member==id);
    if(id!=p.lead)assert(id==p.member);
    experiment(p.lead,p.member,0,0,0,0);
    int base[]={0x1f0ef,0x1f1d1,0x1f2b3}, stat[]={0xf24c,0xf2ec,0xf38c};
    int battle[]={0xf879,0xf88d,0xf8a1}, delta[]={p.str,p.agi,p.intel};
    for(int k=0;k<3;k++) {
        R[stat[k]+1]=g_rom[base[k]+p.lead];
        R[stat[k]+2]=g_rom[base[k]+p.member];
    }
    run(0x819f);
    run(0x83ad);
    run(0x83db);
    for(int k=0;k<3;k++) {
        assert(value(battle[k])==R[stat[k]+1]);
        assert(value(battle[k]+2)-R[stat[k]+2]==delta[k]);
    }
    assert(m->detail==2 && m->book_leader==pin);
    pm_choose_class(m,id);
    uint8_t before[sizeof g_wram];
    memcpy(before,g_wram,sizeof before);
    memset(&card,0,sizeof card);
    pm_paint(m,&card);
    assert(!memcmp(before,g_wram,sizeof before));
    char label[90];
    const char *stats[]={"STR","AGI","INT"};
    for(int k=0;k<3;k++){
        snprintf(label,sizeof label,"%s %+d",stats[k],delta[k]);
        assert(visible(label));
    }
    assert(visible(book_names[p.lead]) && visible(book_names[p.member]));
    assert(visible("Member stats only. +1 action each.")==(p.lead==34));
    assert(visible("Kiss x")== (id==71 || id==72));
    if(getenv("PAIR_CAPTURE") && (pin==0 || pin==34) && (id==34 || id==48 || id==71 || id==72 || id==5)) {
        uint32_t buf[840*976];
        gd_raster(&card,488,420,buf,976,976,840);
        char file[100];snprintf(file,sizeof file,"preview-%d-%d.bmp",pin,id);
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(buf,976,840,32,976*4,SDL_PIXELFORMAT_ARGB8888);
        assert(s && !SDL_SaveBMP(s,file));
        SDL_FreeSurface(s);
    }
}
int __wrap_headless_run(const Options *args) {
    (void)args;
    PauseMenu m={0};pm_init(&m);m.pw=488;m.ph=420;m.open=1;m.type=-1;
    pm_page(&m,PM_CLASSES);
    int leaders=0,total=0;
    for(int leader=0;leader<=81;leader++){
        if(leader && !book_can_lead(leader))continue;
        pm_nav(&m,0x40);assert(m.detail==1);
        pm_nav(&m,0x40);assert(m.detail==2);
        if(leader){
            leaders++;
            pm_choose_class(&m,leader);pm_nav(&m,0x80);
            assert(m.book_leader==leader);
        }
        for(int id=1;id<=81;id++) {
            compare_card(&m,id,leader);total++;
            if(!book_can_lead(id)){pm_nav(&m,0x80);assert(m.book_leader==leader);}
        }
        if(leader) {
            pm_choose_class(&m,leader);pm_nav(&m,0x80);assert(!m.book_leader);
        }
        pm_nav(&m,0x40);assert(m.detail==0);
    }
    printf("PASS %d example views for %d selectable leaders plus defaults. %d stat deltas matched battle setup. No roster writes.\n",total,leaders,3*total);
    return 0;
}
