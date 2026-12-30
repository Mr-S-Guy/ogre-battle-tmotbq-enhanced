// Replay the same casts at a constant width or with a changing viewport.
// No game data or saves are written. Compare each tick, not just the last one.
#include "video/ppu.c"
#include "game/names.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include <assert.h>
#include "hook.h"
void run_frame(void);
static uint32_t sample(const uint8_t *p,size_t n){
 uint32_t h=2166136261u;
 for(size_t j=0;j<n;j+=4) {
    uint32_t x; memcpy(&x,p+j,4);h=(h^x)*16777619u;
 }
 return h;
}
static unsigned flags[2], covered[2], affected[2];
void __real_ppu_render_line(int l);
void __wrap_ppu_render_line(int l){
    __real_ppu_render_line(l);
#ifdef HD47_PROBE
    if(l==1){memset(flags,0,sizeof flags);memset(covered,0,sizeof covered);memset(affected,0,sizeof affected);}
    if(l<=0 || l>224 || !combat_layout() || desk_rows!=l || inidisp!=15 || bgnba[0]!=0x30 || !((tm|ts)&2))return;
    for(int k=0;k<2;k++){
        int x=k?255:0,y=l-1;
        DeskWing *e=&wing[y][k];
        assert(e->count>=0 && e->count<=128);
        DeskSpellRow *r=&desk_spell[y];
        assert(r->count>=0 && r->count<=128 && r->start>=0 && r->count+r->start<=256);
        if ((ram8(0x1cf2)&127)==5 || (ram8(0x1cf2)&127)==6) {
            for (int d=0;d<e->count;d++)if(e->ink[d])
                assert((unsigned)((int16_t)bghofs[1]+(k?256+d:-1-d))<128u);
        }
        if(e->count)affected[k]++;
        for(int j=0;j<r->count;j++)if((r->start<128)==k && r->ink[j]){affected[k]++;break;}
        if(!lopq[1][x] || !lcol[1][x])continue;
        if(compose_pixel(pr_mode1h,10,x,3)==compose_pixel(pr_mode1h,10,x,1))continue;
        int m=(mosaic&2)?(mosaic>>4)+1:1;
        int u=bghofs[1]+(k?256-256%m:-m);
        int v=bgvofs[1]+l-(l-1)%m;
        if(!(wing_pixel(u,v)&32767))continue;
        // A collision is a review flag. Some effects end their hardware
        // window exactly at the edge and intentionally hide the next tile.
        int j=(k?0:255)-r->start;
        if ((j>=0 && j<r->count && r->ink[j]) || (e->count && e->ink[0])) covered[k]++;
        else flags[k]++;
    }
#endif
}
int __wrap_headless_run(const Options *o){
 char file[1024],lab[64];int code,t,n;
 int16_t pcm[4096];setbuf(stdout,NULL);wide_capture=1;qa_install();
 int cycle=getenv("CYCLE")?atoi(getenv("CYCLE")):0;
 assert(o->no_sram && o->no_mods);
 while(scanf("%1023s %63s %x %d %d",file,lab,&code,&t,&n)==5){
   assert(state_load(file));names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
   ui_change_margin(71);
   qa_reset(code,t);if(t==-2){cast.started=1;g_wram[0xdbe]=code;}
   int i=1,swaps=0;
   for(;i<=n;i++){
    int w=cycle==1?((int[]){71,0,128,0,21,0})[((i-1)/5)%6]:cycle==2?0:71;
    if(w!=ui_margin){ui_change_margin(w);swaps++;}
    ui_begin_tick(0,1);g_ppu_skip_render=0;g_joy[0]=(t==-2&&i<=81&&i>=17&&i%16==1)?128:0;run_frame();ui_end_frame();
    while(apu_take_samples(pcm,2048)){}
    assert(!cpu.stp);
    if(cast.ended)break;
    assert(combat_layout());
    uint32_t center=sample((uint8_t*)g_framebuf,256*224*4);
    uint32_t sides=sample((uint8_t*)wide_pixels,sizeof wide_pixels);
    int left=0,right=0;
#ifdef HD47_PROBE
    left=affected[0];right=affected[1];
#endif
    printf("%s %d %08x %08x %08x %d %d %d %d %u %u %u %u %u\n",lab,i,center,sample(g_wram,0x20000),sides,w,left,right,desk_rows,covered[0],covered[1],flags[0],flags[1],ram8(0x1cf2));
   }
   fprintf(stderr,"%s %d %d %d %02x\n",lab,i-1,cast.ended,swaps,cast.actual);
   assert(cast.ended);
 }return 0;
}
