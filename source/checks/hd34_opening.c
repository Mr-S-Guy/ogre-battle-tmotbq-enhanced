// Linux headless regression. Start from a title with New Game or Continue.
// Examine levels, state and title transitions only. No audio is exported.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "ui/ui.h"
#include "game/guide_page.h"
#include "game/title_screen.h"

extern uint32_t apu_hash(void);
void __real_run_frame(void);
static void hold(int blocks,int title,int commit) {
    static uint8_t wram[sizeof g_wram];
    memcpy(wram,g_wram,sizeof wram);
    uint64_t tick=g_cyc;
    uint32_t hash=apu_hash();
    int last=0,run=0,longest=0;
    for(int i=0;i<blocks;i++) {
        int16_t audio[1066];
        int frames=532+(i%2);
        apu_opening_audio(audio,frames,100,100,title);
        int level=0;
        for(int k=0;k<2*frames;k++)level+=abs(audio[k]);
        if(level>10000){last++;run=0;}else if(++run>longest)longest=run;
    }
    assert(!memcmp(wram,g_wram,sizeof wram) && g_cyc==tick && apu_hash()==hash);
    apu_opening_end(commit);
    if(!commit || !title)assert(apu_hash()==hash && !memcmp(wram,g_wram,sizeof wram));
    if(title){
        printf("Title hold %d blocks, %d audible, longest quiet interval %d blocks\n",blocks,last,longest);
        assert(last>blocks*9/10 && longest<90);
    }
    if(commit)title_menu_closed();
}
void __wrap_run_frame(void) {
    static int n,entered,resumed,choices,away,done;
    int delay=atoi(getenv("DELAY"));
    __real_run_frame();
    if(++n>11000){fprintf(stderr,"Title did not return, phase %d\n",away);abort();}
    if(!entered && ui_title_choices && g_wram[0xd3]==4 && apu_read_port(0)==2) {
        entered=1;choices=ui_title_choices;
        hold(4000,1,0); // opening state discarded on load
        hold(10900,1,1);
        return;
    }
    if(!entered)return;
    if(!resumed){
        assert(ui_title_choices==choices && g_wram[0x1c]<=2 && !g_wram[0x1d]);
        assert(apu_read_port(3)==g_wram[0xd2] && apu_read_port(0)==2);
        resumed=n;
    }
    if(n-resumed<=298)assert(guide_opening && g_wram[0xd3]==4);
    if(!away && g_wram[0xd3]==5 && guide_opening)away=n;
    if(!away)return;
    if(!done && n-away>=delay) {
        assert(guide_opening && !ui_title_choices);
        hold(4800,0,1);
        done=n;
    }
    if(done && ui_title_choices) {
        assert(choices==ui_title_choices && g_wram[0xd3]==4);
        printf("PASS %d title choices, natural demo, menu at offset %d, return after %d frames\n",choices,delay,n-done);
        exit(0);
    }
    if(done)assert(n-done<450);
}
