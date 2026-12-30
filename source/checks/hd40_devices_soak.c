// Linux, SDL2 dummy drivers. Run the full frontend at its normal wall
// clock. All input enters the real event queue, both saves are fixtures,
// and the audio wrapper counts pulls without retaining or exporting PCM.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "core/snes.h"
#include "game/wram.h"
#include "game/name_session.h"
#include "game/names.h"
#include "game/title_screen.h"
#include "ui/ui.h"
#include "platform/platform.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "platform/audio_output.h"
#include "platform/pacing.h"
#include "platform/pad_guide.h"
#include "platform/pause_menu.h"

enum { OTHER, FIELD, FIGHT, ESC, LOAD, BOOT, WINDOWS };
static const char *const label[]={"other","map","combat","menu","load","startup"};
typedef struct {
    Uint64 duration, last_write, max_write;
    Uint64 cpu, game_cpu, reserve_cpu, reserve_peak, sleep;
    unsigned reserves, extended, longest;
    unsigned pictures,ticks,writes,empty,pulls,underruns,missing,assists,continued,matched,copies;
} Window;
static Window stats[WINDOWS];
static SDL_Window *window;
static SDL_AudioDeviceID device;
static SDL_AudioCallback driver;
static SDL_atomic_t callbacks;
static OutputStats snapshot;
static unsigned seen_pulls;
static int watch_input;
static Uint64 freq,origin,previous,load_begin,pause_begin,file_max,load_max,pause_max,pause_time,report_at;
static Uint64 previous_cpu;
static int phase=BOOT,seconds,width,height,quitting,primed,playing,loading=-1;
static int step,cycle,menu,rate_request,requested[]={1,1,1},batch,sub,last_rate;
static unsigned loads,load_starts,load_ends,quick,history,wheels,menus,samples,visible,render_errors;
static unsigned rates[5],scene_rates[3][5],changes,frames,active,paused,writes;
static Uint8 memory[sizeof g_wram];

static Uint64 now(void){return SDL_GetPerformanceCounter();}
static double ms(Uint64 t){return 1000.*(double)t/freq;}
static Uint64 cpu_ns(void) {
    struct timespec t;
    assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
    return (Uint64)t.tv_sec*1000000000ull+t.tv_nsec;
}
static int fds(void) {
    DIR *d=opendir("/proc/self/fd");
    assert(d);
    int n=0;
    while(readdir(d))n++;
    closedir(d);
    return n-3; // ignore the open directory and the dot entries
}
static long rss(void) {
    long size,pages;
    FILE *f=fopen("/proc/self/statm","r");assert(f && fscanf(f,"%ld%ld",&size,&pages)==2);
    fclose(f);return pages*sysconf(_SC_PAGESIZE)/1024;
}

// Read cumulative stats under the real device lock. A sample belongs to
// exactly one window. The pause starts with the load key dispatch and the
// load window ends at the first present after freshly primed playback.
static void account(int next) {
    OutputStats s=output_stats(device);
    unsigned pulls=SDL_AtomicGet(&callbacks);
    Uint64 t=now();
    Window *w=&stats[phase];
    w->duration+=t-previous;previous=t;
    Uint64 cpu=cpu_ns();w->cpu+=cpu-previous_cpu;previous_cpu=cpu;
    w->pulls+=pulls-seen_pulls;seen_pulls=pulls;
    w->underruns+=s.underruns-snapshot.underruns;
    w->missing+=s.missing-snapshot.missing;
    w->assists+=s.assisted-snapshot.assisted;
    w->continued+=s.continued-snapshot.continued;
    w->matched+=s.reconciled-snapshot.reconciled;
    snapshot=s;
    if(next!=phase)stats[next].last_write=0;
    phase=next;
}
static void progress(const char *tag) {
    account(phase);
    printf("%s seconds=%.3f phase=%s cycles=%d ticks=%u active=%u menus=%u wheel=%u loads=%u pulls=%u underruns=%u missing=%u render_errors=%u fds=%d rss_kb=%ld\n",
        tag,ms(previous-origin)/1000.,label[phase],cycle,frames,active,paused,wheels,loads,
        seen_pulls,snapshot.underruns,snapshot.missing,render_errors,fds(),rss());
}

static void SDLCALL count_pull(void *p,Uint8 *dst,int n) {
    driver(p,dst,n);
    SDL_AtomicAdd(&callbacks,1);
}
SDL_AudioDeviceID __real_SDL_OpenAudioDevice(const char *,int,const SDL_AudioSpec *,SDL_AudioSpec *,int);
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *name,int cap,const SDL_AudioSpec *s,SDL_AudioSpec *out,int allow) {
    assert(!device && !cap && s->callback && s->freq==32000 && s->samples==512);
    SDL_AudioSpec spec=*s;
    driver=s->callback;spec.callback=count_pull;
    device=__real_SDL_OpenAudioDevice(name,cap,&spec,out,allow);
    assert(device && out->samples==512 && SDL_GetAudioDeviceStatus(device)==SDL_AUDIO_PAUSED);
    watch_input=getenv("HD41_TIMING")!=NULL;
    seconds=atoi(getenv("HD40_SECONDS"));
    freq=SDL_GetPerformanceFrequency();
    previous=origin=now();report_at=origin+freq*30;previous_cpu=cpu_ns();
    setvbuf(stdout,NULL,_IOLBF,0);
    printf("START seconds=%d size=%dx%d driver=%s video=%s\n",
           seconds,width,height,SDL_GetCurrentAudioDriver(),SDL_GetCurrentVideoDriver());
    return device;
}
void __real_SDL_PauseAudioDevice(SDL_AudioDeviceID,int);
void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID d,int pause) {
    assert(d==device);
    if(pause && !quitting) {
        assert(phase==LOAD && playing);
        pause_begin=now();load_starts++;
    }
    if(!pause)assert(!playing && output_depth(d)>=2048*4);
    __real_SDL_PauseAudioDevice(d,pause);
    playing=!pause;
    if(!pause) {
        assert(phase==BOOT || phase==LOAD);
        primed=1;
        if(phase==LOAD) {
            Uint64 elapsed=now()-pause_begin;
            pause_time+=elapsed;
            if(elapsed>pause_max)pause_max=elapsed;
        }
    }
}

SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window *,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int index,Uint32 flags) {
    (void)flags;
    window=w;
    height=atoi(getenv("HD40_HEIGHT"));width=height*16/9;
    SDL_SetWindowSize(w,width,height);
    return __real_SDL_CreateRenderer(w,index,SDL_RENDERER_SOFTWARE);
}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
int __real_SDL_RenderCopy(SDL_Renderer *,SDL_Texture *,const SDL_Rect *,const SDL_Rect *);
int __wrap_SDL_RenderCopy(SDL_Renderer *r,SDL_Texture *t,const SDL_Rect *a,const SDL_Rect *b) {
    int error=__real_SDL_RenderCopy(r,t,a,b);
    if(!quitting)stats[phase].copies++;
    if(error)render_errors++;
    return error;
}
int __real_SDL_UpdateTexture(SDL_Texture *,const SDL_Rect *,const void *,int);
int __wrap_SDL_UpdateTexture(SDL_Texture *t,const SDL_Rect *rect,const void *pixels,int pitch) {
    int error=__real_SDL_UpdateTexture(t,rect,pixels,pitch);
    if(error)render_errors++;
    return error;
}

static void key(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYDOWN};e.key.keysym.sym=k;
    assert(SDL_PushEvent(&e)==1);
    e.type=SDL_KEYUP;assert(SDL_PushEvent(&e)==1);
}
static void wheel(int y) {
    SDL_Event e={.type=SDL_MOUSEWHEEL};e.wheel.y=y;e.wheel.preciseY=(float)y;
    assert(SDL_PushEvent(&e)==1);wheels++;
}
// Optional host timing. Record before the first poll of a frame, at
// the first game tick and just before presenting. No per-frame logging.
// The 60 s comparison needs about 3,600 entries in each process.
typedef struct { int scene,step,rate; Uint64 tick,present; } InputCost;
static InputCost input_cost[8192];
static int cost_count;
static Uint64 first_poll,first_tick;
int __real_SDL_PollEvent(SDL_Event *);
int __wrap_SDL_PollEvent(SDL_Event *e) {
    if(watch_input && !first_poll)first_poll=now();
    int received=__real_SDL_PollEvent(e);
    if(received && e && e->type==SDL_KEYDOWN) {
        if(loading!=-1 && phase!=LOAD) {
            assert(!menu && playing && (e->key.keysym.sym==SDLK_ESCAPE || e->key.keysym.sym==SDLK_F7));
            account(LOAD);load_begin=previous;primed=0;
        } else if(menu && phase!=ESC && e->key.keysym.sym==SDLK_ESCAPE)account(ESC);
    }
    return received;
}
int __real_history_load(int);
int __wrap_history_load(int slot) {
    assert(phase==LOAD && slot==loading);
    Uint64 t=now();
    int ok=__real_history_load(slot);
    t=now()-t;
    assert(ok);
    if(t>file_max)file_max=t;
    loads++;loading=-1;
    return ok;
}
static void load_next(void) {
    assert(loading==-1 && !menu && playing);
    loading=(++cycle)&1;
    if(!loading) {key(SDLK_F7);quick++;return;}
    // Home -> Save State -> second history position. These key presses
    // use the actual menu and the real slot files without a slot override.
    key(SDLK_ESCAPE);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);
    key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);history++;
}

int __real_pace_batch(const Pacing *,int);
int __wrap_pace_batch(const Pacing *p,int rate) {
    assert(!menu && !batch);
    int scene=pm_scene();
    assert(scene>=0 && scene<=2);
    if(phase!=LOAD && phase!=BOOT && phase!=scene)account(scene);
    if(rate_request) {
        requested[scene==FIGHT?FIGHT:FIELD]=rate_request;
        rate_request=0;
    }
    assert(rate==requested[scene] && rate>=1 && rate<=4);
    batch=__real_pace_batch(p,rate);
    assert(batch==rate);
    scene_rates[scene][rate]++;rates[rate]++;
    if(last_rate && last_rate!=rate)changes++;
    last_rate=rate;sub=0;
    return batch;
}
void __real_run_frame(void);
void __wrap_run_frame(void) {
    if(watch_input && !sub)first_tick=now();
    assert(!menu && ++sub<=batch && !!g_ppu_skip_render==(sub<batch));
    Uint64 cpu=cpu_ns();
    __real_run_frame();
    stats[phase].game_cpu+=cpu_ns()-cpu;
    frames++;stats[phase].ticks++;
}
static int last_generated, requested_length;
static unsigned trace_underruns, trace_missing;
static Uint64 trace_last_write;
static int floor_by_rate[3][5];
int __real_apu_reserve(int16_t *,int);
int __wrap_apu_reserve(int16_t *p,int n) {
    static int last_phase=-1;
    static unsigned last_write,streak;
    Window *w=stats+phase;
    streak=last_phase==phase && last_write+1==writes?streak+1:1;
    if(streak>w->longest)w->longest=streak;
    last_write=writes;last_phase=phase;
    Uint64 cpu=cpu_ns();
    int got=__real_apu_reserve(p,n);
    cpu=cpu_ns()-cpu;
    last_generated=got;requested_length=n;w->reserves++;w->extended+=n>OUTPUT_GAME_SPARE;w->reserve_cpu+=cpu;
    if(cpu>w->reserve_peak)w->reserve_peak=cpu;
    return got;
}
void __real_SDL_Delay(Uint32);
void __wrap_SDL_Delay(Uint32 delay) {
    Uint64 t=now();
    __real_SDL_Delay(delay);
    stats[phase].sleep+=now()-t;
}
int __real_output_queue(SDL_AudioDeviceID,const void *,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *pcm,Uint32 bytes) {
    assert(d==device && pcm && bytes && bytes%4==0);
    if(menu)assert(!batch && phase==ESC && !memcmp(memory,g_wram,sizeof memory));
    else assert(batch && batch==sub);
    Window *w=&stats[phase];
    Uint64 t=now();
    if(w->last_write && t-w->last_write>w->max_write)w->max_write=t-w->last_write;
    w->last_write=t;
    if(playing && !output_depth(d))w->empty++;

    int at=output_balance(d);
    OutputStats sr=output_stats(d);
    if(phase<=FIGHT && at<floor_by_rate[phase][batch])floor_by_rate[phase][batch]=at;
    if(sr.underruns>trace_underruns || at<=-9000 || (phase==FIGHT && at<0 && requested_length && !last_generated))
        printf("DETAIL t=%.3f cycle=%d step=%d scene=%s speed=%d delta_ms=%.2f balance=%d last_request=%d offered=%d new_underruns=%u new_missing=%u\n",
        ms(t-origin)/1000,cycle,step,label[phase],batch,ms(t-trace_last_write),at,requested_length,last_generated,sr.underruns-trace_underruns,sr.missing-trace_missing);
    trace_underruns=sr.underruns; trace_missing=sr.missing; trace_last_write=t;
    requested_length=last_generated=0;
    int result=__real_output_queue(d,pcm,bytes);
    assert(!result);writes++;w->writes++;
    return result;
}

static void next_command(void) {
    // Alternate field and fight fixtures every 360 presentations. Use
    // different rate orders in the two scenes, both directions of wheel
    // travel, and a separate Esc press for each layer of the menu.
    static const int change_at[]={7,30,60,89,186,219,253,287,321};
    for(int i=0;i<9;i++)if(step==change_at[i]) {
        rate_request=1+((i+cycle/2+(cycle&1)*2)&3);
        key(SDLK_1+rate_request-1);
    }
    if(step==111) {
        assert(!menu);memcpy(memory,g_wram,sizeof memory);
        menu=1;menus++;key(SDLK_ESCAPE);
        int down=3+((cycle+cycle/2)&1); // Reputation or Classes
        for(int i=0;i<down;i++)key(SDLK_DOWN);
        key(SDLK_RETURN);
    }
    if(step>=114 && step<174) {
        assert(menu);
        for(int i=0;i<4;i++)wheel((step/10)&1 ? 1 : -1);
    }
    if(step==175)key(SDLK_ESCAPE);
    if(step==179){menu=0;key(SDLK_ESCAPE);}
    if(step==359){load_next();step=0;}
    else step++;
}

void __real_SDL_RenderPresent(SDL_Renderer *);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if(!quitting && (step==45 || step==137 || step==239)) {
        int w,h,lw,lh;
        assert(!SDL_GetRendererOutputSize(r,&w,&h) && w==width && h==height);
        SDL_RenderGetLogicalSize(r,&lw,&lh);
        assert(lw==256+2*ui_margin && lh==224 && ui_margin>0);
        Uint32 pixels[32*16];
        SDL_Rect sample={w/2-16,h/2-8,32,16};
        assert(!SDL_RenderReadPixels(r,&sample,SDL_PIXELFORMAT_ARGB8888,pixels,32*4));
        int lit=0;
        for(int i=0;i<32*16;i++)lit+=!!(pixels[i]&0xffffff);
        samples++;visible+=lit>0;
        if(menu)assert(lit>0);
    }
    if(watch_input && !quitting && batch && (phase==FIELD || phase==FIGHT)
       && cost_count<8192) {
        assert(first_poll && first_tick>=first_poll);
        input_cost[cost_count++]=(InputCost){phase,step,batch,first_tick-first_poll,now()-first_poll};
    }
    first_poll=first_tick=0;
    __real_SDL_RenderPresent(r);
    if(quitting)return;
    stats[phase].pictures++;
    if(menu){assert(!batch && !memcmp(memory,g_wram,sizeof memory));paused++;}
    else {assert(sub==batch && batch);active++;}
    batch=0;
    assert(active+paused==writes);
    if(primed) {
        if(phase==LOAD) {
            Uint64 elapsed=now()-load_begin;
            if(elapsed>load_max)load_max=elapsed;
            load_ends++;
        }
        primed=0;account(pm_scene());
    }
    Uint64 t=now();
    if(t>=report_at){progress("CHECK");report_at=t+30*freq;}
    if(t-origin>=(Uint64)seconds*freq && phase!=LOAD && phase!=BOOT) {
        SDL_Event e={.type=SDL_QUIT};assert(SDL_PushEvent(&e)==1);quitting=1;return;
    }
    next_command();
}

void __real_SDL_CloseAudioDevice(SDL_AudioDeviceID);
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
    assert(d==device && quitting && !playing);
    progress("DONE");
    for(int i=0;i<cost_count;i++){
        InputCost c=input_cost[i];
        printf("TIMING %s %d %d %.6f %.6f\n",label[c.scene],c.step,c.rate,ms(c.tick),ms(c.present));
    }
    for(int j=FIELD;j<=FIGHT;j++)printf("BALANCE %s 1x=%d 2x=%d 3x=%d 4x=%d\n",label[j],floor_by_rate[j][1],floor_by_rate[j][2],floor_by_rate[j][3],floor_by_rate[j][4]);
    unsigned misses=0,shortfall=0,images=0,queued=0,ticks=0,game_misses=0;
    for(int i=0;i<WINDOWS;i++){
        Window *w=stats+i;
        printf("WINDOW kind=%s seconds=%.3f presents=%u ticks=%u copies=%u writes=%u empty_checks=%u max_write_ms=%.2f pulls=%u assists=%u continued=%u matched=%u underruns=%u missing=%u\n",
               label[i],ms(w->duration)/1000.,w->pictures,w->ticks,w->copies,w->writes,w->empty,ms(w->max_write),
               w->pulls,w->assists,w->continued,w->matched,w->underruns,w->missing);
        printf("COST kind=%s main_cpu_ms=%.2f game_cpu_ms=%.2f reserve_cpu_ms=%.2f reserve_peak_cpu_ms=%.2f intentional_delay_ms=%.2f predictions=%u extended=%u longest_streak=%u\n",
               label[i],w->cpu/1e6,w->game_cpu/1e6,w->reserve_cpu/1e6,w->reserve_peak/1e6,ms(w->sleep),
               w->reserves,w->extended,w->longest);
        misses+=w->underruns;shortfall+=w->missing;
        if(i<=FIGHT)game_misses+=w->underruns;
        images+=w->pictures;queued+=w->writes;ticks+=w->ticks;
    }
    printf("LOADS total=%u F7=%u through_menu=%u paused=%u primed=%u total_paused_ms=%.2f max_paused_ms=%.2f max_window_ms=%.2f max_read_ms=%.2f\n",
           loads,quick,history,load_starts,load_ends,ms(pause_time),ms(pause_max),ms(load_max),ms(file_max));
    printf("GRAPHICS samples=%u nonblank=%u errors=%u menu_entries=%u menu_presents=%u wheel=%u\n",samples,visible,render_errors,menus,paused,wheels);
    printf("RATES changes=%u total=%u/%u/%u/%u map=%u/%u/%u/%u combat=%u/%u/%u/%u\n",
        changes,rates[1],rates[2],rates[3],rates[4],scene_rates[1][1],scene_rates[1][2],scene_rates[1][3],scene_rates[1][4],
        scene_rates[2][1],scene_rates[2][2],scene_rates[2][3],scene_rates[2][4]);
    printf("AUDIO gameplay_underruns=%u menu_underruns=%u load_underruns=%u startup_underruns=%u missing=%u\n",
           game_misses,stats[ESC].underruns,stats[LOAD].underruns,stats[BOOT].underruns,shortfall);
    assert(images==active+paused && queued==writes && ticks==frames);
    assert(misses==snapshot.underruns && shortfall==snapshot.missing);
    assert(loads==quick+history && loads==load_starts && loads==load_ends && quick && history);
    assert(visible>0 && menus && wheels && !stats[ESC].ticks && stats[ESC].pictures==paused && seen_pulls>0);
    for(int kind=FIELD;kind<=FIGHT;kind++)for(int i=1;i<=4;i++)assert(scene_rates[kind][i]);
    __real_SDL_CloseAudioDevice(d);
}
