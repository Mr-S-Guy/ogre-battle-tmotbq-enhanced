// Each independent entry checkpoint has the leader's unit at the base.
// Select it and make an actual MOVE with the original pad commands.
// Supply a light camera velocity after selection, then inspect the route.
#define __wrap_headless_run enter_map
#include "hd29_campaign.c"
#undef __wrap_headless_run
static int one_order(const char *dir,int id,int direction) {
    char path[2048];
    snprintf(path,sizeof path,"%s/%d.state",dir,id);
    assert(state_load(path));
    ui_map_reset(); ui_pointer_leave(); ui_begin_targets(NULL);
    ui_change_margin(71);
    int stable=0;
    for(int i=0;i<490;i++) {
        int aim=(guide_page(-1)&255)==GUIDE_TARGET && ui_map_active() && !ui_dialog_active();
        if(aim) {
            if(++stable==10) break;
        } else stable=0;
        tick(!aim && i%36==16?0x80:0,0,0);
    }
    if(stable!=10) {inspect(id,-1);return 1;}
    int x=ram16(0x7c), y=ram16(0x7e), cx=ram16(0x14de), cy=ram16(0x14e0);
    int mx=ram16(0x14e2),my=ram16(0x14e4);
    int vx=direction==0?-21:direction==1?21:0;
    int vy=direction==2?-21:direction==3?21:0;
    for(int f=0;f<132;f++) {
        tick(0,f<120?vx:0,f<120?vy:0);
        if((guide_page(-1)&255)!=GUIDE_TARGET || cx!=ram16(0x14de) || cy!=ram16(0x14e0)) return 2;
    }
    int u=ram16(0x14ed),v=ram16(0x1517),dx=ram16(0x14e2),dy=ram16(0x14e4);
    int ex=ram16(0x7c),ey=ram16(0x7e);
    if(ex==x && ey==y) return 3; // pan may have reached the map boundary
    if(dx==mx && dy==my) return 4;
    int committed=0;
    for(int f=0;f<119;f++) {
        tick(f<3?0x80:0,0,0);
        if(ex!=ram16(0x7c) || ey!=ram16(0x7e)) return 5;
        if(!committed && ram8(0x19a6)) {
            if(ram16(0x1905)!=16*dx || ram16(0x192d)!=16*dy) return 6;
            committed=1;
        }
        if(committed && (ram16(0x14ed)!=u || ram16(0x1517)!=v)) {
            printf("PASS stage %02d pan %d,%d, order %d,%d matched flag, first motion %d frames\n",
                   id,(int16_t)(ex-x),(int16_t)(ey-y),dx,dy,f+1);
            return 0;
        }
    }
    return committed?7:8;
}
int __wrap_headless_run(const Options *o) {
    const char *dir=getenv("SNAPSHOTS");
    assert(dir && o->no_sram && o->no_mods);
    wide_capture=1;
    int bad=0;
    for(int i=0;i<30;i++) {
        int id=(i*7)%30,rc=0;
        for(int d=0;d<4;d++) {
            rc=one_order(dir,id,d);
            if(rc!=3) break; // only a boundary can switch pan direction
            fprintf(stderr,"Map %02d boundary at direction %d\n",id,d);
        }
        if(rc) {fprintf(stderr,"FAIL stage %02d check %d\n",id,rc);bad++;}
        fflush(stdout);
    }
    return bad;
}
