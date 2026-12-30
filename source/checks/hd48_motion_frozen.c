// Exercise the paused-view cache between consecutive samples. Start each
// capture from the real game, poison the previous display buffers, restore
// without running the CPU, and toggle away and back to the original width.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "core/snes.h"
#include "core/wide.h"
#include "core/hdtext.h"
#include "game/wram.h"
#include "game/names.h"
#include "ui/ui.h"
extern void run_frame(void);
static int map,clock_type,tick,world,margin,restores,checked,sky,faces,zoom,clocked;
#define CHECK(c) do { if(!(c)) {fprintf(stderr,"FAIL stage %d world %d clock %d tick %d width %d src %d line %d %s\n",map,world,clock_type,tick,ui_margin,margin,__LINE__,#c);exit(1);} }while(0)
static uint8_t state[2][700000],cache[WIDE_PREVIEW_LIMIT];
static uint32_t center[224*256],out[224][256];
static HdCell glyph[HD_MAX_CELLS];static int nc;
static size_t serial(int i) {
    StateIO s={state[i],0,sizeof state[i],1,0};
    snes_state(&s);ppu_state(&s);dma_state(&s);apu_state(&s);
    CHECK(!s.err);return s.pos;
}
static void validate(void) {
    const HdCell *cell;int dc=0,ds=0;
    for(int y=0;y<224;y++)for(int x=0;x<256;x++){
        int p=y*256+x;
        dc+=wide_center()[p]!=center[p];
        if(x<margin || x>=256-margin)ds+=out[y][x]!=wide_pixels[y][x];
    }
    if(dc||ds)fprintf(stderr,"Pixel differences %d center, %d visible margins.\n",dc,ds);
    CHECK(!dc&&!ds);
    CHECK(ppu_hd_cells(&cell)==nc && (!nc || !memcmp(glyph,cell,nc*sizeof *cell)));
    checked++;
}
static void probe(void) {
    const HdCell *cell;
    size_t size=serial(0);
    int n=wide_pack_view(cache);CHECK(n>0 && n<=WIDE_PREVIEW_LIMIT);
    memcpy(center,wide_center(),sizeof center);memcpy(out,wide_pixels,sizeof out);
    nc=ppu_hd_cells(&cell);CHECK(nc>=0 && nc<=HD_MAX_CELLS);
    if(nc)memcpy(glyph,cell,nc*sizeof *cell);
    // Drop the disposable display, retaining simulated state only.
    CHECK(!wide_restore_view(NULL,0));
    memset(wide_pixels,0x5e,sizeof wide_pixels);
    CHECK(wide_restore_view(cache,n));
    validate();
    ui_change_margin(margin?0:71);wide_repaint_map();
    ui_change_margin(margin);wide_repaint_map();
    validate();
    CHECK(serial(1)==size && !memcmp(state[0],state[1],size));
    restores++;
}
static void trial(void) {
    char fn[1536];snprintf(fn,sizeof fn,"%s/%s_%02d.state",getenv("STAGES"),world?"world":"field",map);
    CHECK(state_load(fn));names_start(NULL);ui_map_reset();ui_pointer_cancel();
    ui_begin_targets(world?NULL:"map cursor");
    static const int widths[]={0,21,71,128},hour[]={5,11,17,23};
    margin=widths[(clock_type+map)%4];ui_change_margin(margin);
    if(!world) {g_wram[0x1571]=hour[clock_type];g_wram[0x1572]=59;g_wram[0x1573]=0;}
    int did_zoom=0,crossed=0,old=ram16(0x14bb);
    for(tick=0;tick<74;tick++){
        int16_t pcm[4096];
        int render=tick==2||tick==7||tick==11||tick==16||tick==28||tick==37||tick==50||tick==73;
        ui_begin_tick(0,1);
        g_ppu_skip_render=!render;
        g_joy[0]=(!world && tick==31 && clock_type%2==0)?0x10:0;
        if(tick>=35 && (world || clock_type%2))ui_pan_x=tick<55?140:-232;
        run_frame();ui_end_frame();CHECK(!cpu.stp);
        while(apu_take_samples(pcm,2048)){}
        if(!render)continue;
        if(!world && ram8(0x1571)==(hour[clock_type]+1)%24)crossed=1;
        if(!world && ram16(0x14bb)!=old)did_zoom=1;
        if(world)faces++;
        else if(map==16 || (map>=25 && map<=27))sky++;
        probe();
    }
    if(!world){zoom+=did_zoom;clocked+=crossed;}
}
int __wrap_headless_run(const Options *o) {
    CHECK(o->no_mods && o->no_sram && getenv("STAGES"));
    wide_capture=1;
    for(world=0;world<=1;world++)for(map=0;map<29;map++) {
        if(world&&map==24)continue;
        for(clock_type=0;clock_type<(world?1:4);clock_type++)trial();
    }
    CHECK(zoom && clocked && faces && sky && restores==1152 && checked==2304);
    printf("PASS %d frozen display restores, %d frame comparisons including width round trips. Center, visible margins and serialized system state matched.\n",restores,checked);
    printf("%d world-map samples, %d floating-map samples. %d field sequences changed zoom, %d crossed a seeded hour boundary.\n",faces,sky,zoom,clocked);
    return 0;
}
