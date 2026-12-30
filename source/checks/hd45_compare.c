// Compile the same headless test against both builds. Each uses the same
// disposable start states. Compare all WRAM bytes after each noon.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
extern void run_frame(void);
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && getenv("STAGES") && getenv("SIDE"));
    int old=!strcmp(getenv("SIDE"),"old");
    int count=0,compatible=0,extended=0;
    for(int id=0;id<29;++id)for(int cleared=0;cleared<=1;++cleared)for(int rep=0;rep<=1;++rep){
        char path[1536],out[100];
        snprintf(path,sizeof path,"%s/field_%02d.state",getenv("STAGES"),id);
        assert(state_load(path));
        names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
        int start=cleared?0:ram16(0x1655);
        g_wram[0x1571]=11;g_wram[0x1572]=59;g_wram[0x1573]=0;
        g_wram[0x1657]=start;g_wram[0x1658]=0;
        g_wram[0x157c]=rep;g_wram[0x1723+id]=cleared;
        int ticks=0;
        while(ram16(0x1657)==start){
            assert(++ticks<=500);
            int16_t samples[4096];
            g_joy[0]=0;g_ppu_skip_render=1;
            ui_begin_tick(0,1);run_frame();ui_end_frame();names_frame();
            assert(!cpu.stp);
            while(apu_take_samples(samples,2048)){}
        }
        assert(ram16(0x1657)==start+1 && ram8(0x157c)==0);
        snprintf(out,sizeof out,"sample-%d.state",count);
        if(!old)assert(state_save(out));
        else{
            static unsigned char original[sizeof g_wram];
            FILE *f=fopen("wram","rb");assert(f && !fseek(f,(long)count*(sizeof g_wram+sizeof ticks),SEEK_SET));
            int other=0;
            assert(fread(&other,1,sizeof other,f)==sizeof other && other==ticks);
            assert(fread(original,1,sizeof original,f)==sizeof original && !fclose(f));
            assert(!memcmp(original,g_wram,sizeof original));
            assert(state_load(out)==rep);
            assert(!memcmp(original,g_wram,sizeof original));
            if(rep)compatible++;else extended++;
        }
        if(!old){
            FILE *f=fopen("wram","ab");assert(f);
            assert(fwrite(&ticks,1,sizeof ticks,f)==sizeof ticks);
            assert(fwrite(g_wram,1,sizeof g_wram,f)==sizeof g_wram && !fclose(f));
        }
        ++count;
    }
    if(old)printf("PASS HD44 and HD45 matched on exact tick counts and all WRAM bytes in %d noon scenarios. HD44 loaded %d unextended HD45 states and safely refused %d with a zero exception.\n",count,compatible,extended);
    return 0;
}
