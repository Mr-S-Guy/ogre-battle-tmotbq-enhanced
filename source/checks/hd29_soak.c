// Reuse one running engine across map loads. Visit all 30 maps in different
// orders. Replay both input streams, checking game state after every frame.
#define __wrap_headless_run open_one_map
#include "hd29_campaign.c"
#undef __wrap_headless_run
enum { N=256 };
static uint32_t reference[2][30][N];
int __wrap_headless_run(const Options *o) {
    const char *dir=getenv("SNAPSHOTS");
    assert(dir && o->no_sram && o->no_mods);
    wide_capture=1;
    for(int round=0;round<4;round++) {
        for(int i=0;i<30;i++) {
            int id=(i*7+round*11)%30;
            char path[2048];
            snprintf(path,sizeof path,"%s/%d.state",dir,id);
            assert(state_load(path));
            ui_map_reset(); ui_pointer_leave(); ui_begin_targets(NULL);
            assert(ram8(0x15fc)==id);
            int sx=ram16(0x14de),sy=ram16(0x14e0),moved=0;
            int a=ram16(0x7c), b=ram16(0x7e);
            int pattern=round%2;
            for(int f=0;f<N;f++) {
                if(f%32==0) ui_change_margin((f/32+pattern)%2?71:0);
                int s=(f/48+pattern)%2?1:-1, v=(f%48)*256/47;
                int dx=s*v,dy=((f/32)%3-1)*v;
                if(pattern){dy=-dx; dx=s*(256-v);}
                if(f<16 || f>=224) dx=dy=0;
                int px=ram16(0x7c), py=ram16(0x7e);
                tick(0,dx,dy);
                if(f>=16) {
                    if(!ui_map_active() || wide_rows!=224 || ram16(0x14de)!=sx ||
                       ram16(0x14e0)!=sy || ram8(0x15fc)!=id || !wide_stage_hud) {
                        inspect(id,f); return 2;
                    }
                    if(a!=ram16(0x7c) || b!=ram16(0x7e)) moved=1;
                    if(f>=232 && (px!=ram16(0x7c) || py!=ram16(0x7e))) {
                        fprintf(stderr,"Drift at stage %d frame %d\n",id,f);return 3;
                    }
                }
                uint32_t hash=state_hash();
                if(round<2) reference[pattern][id][f]=hash;
                else if(reference[pattern][id][f]!=hash) {
                    fprintf(stderr,"State mismatch on load %d at stage %d frame %d\n",round,id,f);return 4;
                }
            }
            if(!moved) return 5;
            printf("Pass %d stage %02d complete\n",round+1,id); fflush(stdout);
        }
    }
    printf("PASS 120 loads in one process, 30720 frames, 15360 frame hash comparisons, camera reversals, stops, width changes and stationary pointer.\n");
    return 0;
}
