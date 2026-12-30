// One process. Actual CPU/APU, render, accelerated batches, modal audio and
// SDL software menu rendering. No fast clock, no exported audio or game data.
#define HD40_AUDIO_BASE
#include "hd39_sound_transitions.c"
#ifndef HD40_DESKTOP
#include <dirent.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
static double stamp(void){
    struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return t.tv_sec+t.tv_nsec*1e-9;
}
static int fds(void){
    DIR *p=opendir("/proc/self/fd");assert(p);
    int n=0;while(readdir(p))n++;
    closedir(p);return n-3;
}
static long rss(void){
    long size,rss;
    FILE *p=fopen("/proc/self/statm","r");assert(p);
    assert(fscanf(p,"%ld%ld",&size,&rss)==2);fclose(p);return rss*sysconf(_SC_PAGESIZE)/1024;
}
#endif
static unsigned scenes_seen[3],renders,loads,panels,short_ticks,pauses;
static unsigned long long ticks;
static SDL_Renderer *r;
static void logline(const char *why,double elapsed) {
#ifdef HD40_DESKTOP
    OutputStats counters=output_stats(device);
    desktop_progress(why,elapsed,ticks,blocks,scenes_seen[1],scenes_seen[2],panels,loads,changes,
                     frames_out+menu_out,pulls,counters.underruns,counters.missing);
#else
    struct rusage ru;getrusage(RUSAGE_SELF,&ru);
    OutputStats v=output_stats(device);
    printf("%s t=%.3f ticks=%llu batches=%u field=%u combat=%u other=%u renders=%u panels=%u paused=%u loads=%u changes=%u frames=%llu muted=%llu pulls=%u underruns=%u missing=%u rss_kb=%ld max_kb=%ld fds=%d tiny=%u\n",
        why,elapsed,ticks,blocks,scenes_seen[1],scenes_seen[2],scenes_seen[0],renders,panels,menu_blocks,loads,changes,frames_out+menu_out,muted,pulls,v.underruns,v.missing,rss(),ru.ru_maxrss,fds(),short_ticks);
#endif
}
int __wrap_headless_run(const Options *o){
    assert(o->no_mods && o->no_sram && SDL_getenv("CHECKPOINTS"));
#ifndef HD40_DESKTOP
    setbuf(stdout,NULL);
#else
    // Build fixtures exclusively from the local installation. The setup
    // duration is deliberately excluded from the measured interval.
    desktop_prepare_start();
    tutorial(o);campaign(0);campaign(1);
    assert(wins==28 && completed()==0x1fffffff && page==GUIDE_RESULTS);
    desktop_prepare_end();
#endif
    unsigned seconds=SDL_getenv("SOAK")?atoi(SDL_getenv("SOAK")):86400;
    assert(!SDL_InitSubSystem(SDL_INIT_AUDIO|SDL_INIT_VIDEO));
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,800,448,32,SDL_PIXELFORMAT_ARGB8888);
    assert(s && (r=SDL_CreateSoftwareRenderer(s)));
    spec=(SDL_AudioSpec){.freq=32000,.format=AUDIO_S16SYS,.channels=2,.samples=512};
    output_init(&spec,1);
    SDL_AudioSpec got;
    device=SDL_OpenAudioDevice(NULL,0,&spec,&got,0);assert(device && got.samples==512);
    menu_audio_init(&preview);assert(preview.length==12000);
    pm_init(&menu);menu.open=1;
    static const int profiles[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,
        SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    unsigned rates[3]={0},cards=0,nonzero=0;
    double excluded=0;
    double start=stamp(),next=start,logat=start+60;
    double last=start;
    int prior=0,last_scene=-1;
    logline("START",0);
    for(;;) {
        int id=1+((loads/4)*17)%28;
        const char *kind=(const char *[]){"field","combat","save","world"}[loads%4];
        // The finale ends in credits, with no save or world screen.
        // Include the tutorial for those two samples. Never silently
        // replace a missing checkpoint from another stage.
        if(id==24 && loads%4>=2)id=0;
        char path[2048];
        snprintf(path,sizeof path,"%s/%s_%02d.state",SDL_getenv("CHECKPOINTS"),kind,id);
        if(access(path,R_OK))fprintf(stderr,"Required test state missing: %s\n",path);
        assert(state_load(path));
        ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
        wide_capture=1;ui_change_margin(loads%3==0?0:loads%3==1?71:120);
        begin_device();loads++;
        for(int i=0;i<900;i++) {
            int scene=pm_scene();assert((unsigned)scene<=2);
            int rate=scene?1+((i/59+loads+scene)%4):1;
            if(scene){
                int other=menu.values[4-scene];
                pm_rate(&menu,rate);
                assert(menu.values[scene+1]==rate && menu.values[4-scene]==other);
                rate=menu.values[scene+1];
                rates[scene]|=1u<<(rate-1);
            }
            if(rate!=prior)changes++;
            prior=rate;
            int m=(blocks/15)%101,fx=100-((blocks/42)%101);
            if(blocks%177==0)m=fx=0;
            if(i%149==0 || scene!=last_scene) {
                pm_page(&menu,panels%8);
                if(menu.page==PM_CLASSES){
                    pm_choose_class(&menu,1+(cards*37)%125);
                    menu.detail=cards%3;
                    if(menu.detail==2)menu.book_leader=34;
                    cards++;
                }
                pm_draw(&menu,r,profiles[(panels/8)%4]);
                assert(!menu.dirty && menu.menu.texture);
                SDL_RenderPresent(r);panels++;
                hold_menu(m,fx);pauses++;next+=4./60.0988;
            }
            last_scene=scene;
            apu_playback(rate,m,fx);
            int key=pulse(i);
            unsigned long long t=g_cyc;
            for(int j=0;j<rate;j++){
                ui_begin_tick(j,rate);g_joy[0]=key;
                g_ppu_skip_render=(j+1<rate);
                run_frame();ui_end_frame();assert(!cpu.stp);
                page=guide_page(-1)&GUIDE_PAGE_MASK;
                ticks++;frame++;
            }
            renders++;blocks++;scenes_seen[scene]++;
            int n=apu_take_samples(block,2048);
            assert(n>=0 && n<2048);
            if(!n) {assert(g_cyc-t<1000u*rate);short_ticks++;}
            if(n) {
                if(!m && !fx){assert(!absmax(block,n));muted+=n;}
                if((m || fx) && absmax(block,n))nonzero++;
                deliver(n);frames_out+=n;
            }
            next+=1./60.0988;
            double now=stamp();
            // A suspended process or blocked console must not complete
            // an endurance test just by sitting idle.
            double gap=now-last;
            last=now;
            if(gap>3.){
                start+=gap;logat+=gap;next=now;excluded+=gap;
                printf("Excluded %.2f idle seconds (total %.2f)\n",gap,excluded);
            }
#ifdef HD40_DESKTOP
            if(desktop_stop()) {
                logline("STOPPED",now-start);
                SDL_CloseAudioDevice(device);SDL_DestroyRenderer(r);SDL_FreeSurface(s);
                return 2;
            }
#endif
            if(now>=logat){logline("CHECK",now-start);logat+=60;}
            if(now-start>=seconds) {
                OutputStats v=output_stats(device);
                int failed=(v.underruns || v.missing || !pulls || !frames_out || !menu_out ||
                     (seconds>=90 && (!scenes_seen[1] || !scenes_seen[2])) ||
                     (seconds>=300 && (loads<4 || !nonzero || !fx_out || cards<3 ||
                       rates[1]!=15 || rates[2]!=15)) ||
                     (seconds>=3600 && loads<112));
                printf("Coverage: map speeds %x, combat speeds %x, class views %u, nonzero blocks %u, preview blocks %llu, idle excluded %.2f s\n",
                       rates[1],rates[2],cards,nonzero,fx_out,excluded);
                logline(failed?"FAILED":"FINISH",now-start);
                SDL_CloseAudioDevice(device);SDL_DestroyRenderer(r);SDL_FreeSurface(s);
                return failed;
            }
            if(next-now>0.001)SDL_Delay((unsigned)((next-now)*1000));
            if(now-next>0.5)next=now;
        }
    }
}
