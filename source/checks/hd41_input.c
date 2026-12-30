// Linux frontend regression. Every sampled command must be picked up on
// the very next input poll, then reach the first tick of the same batch.
// Simulate only devices and clock. Charge the same draw times to each
// version. Host CPU samples are observational and never drive this clock.
#define __wrap_SDL_Delay hd40_delay
#include "hd41_devices.inc"
#undef __wrap_run_frame
#undef __wrap_SDL_RenderPresent
#undef __wrap_SDL_Delay
#include "core/snes.h"
#include <stdint.h>
#include <time.h>

enum { COUNT=160 };
static int issued=-1, polled=-1, consumed=-1, batch, sub, req=1;
static int want_j, want_x, want_y, mouse_want, mx, my;
static int batches[5], slow, bykey, bypad, mouse_count, kb_rates, rt_rates;
static Uint64 queued_at, polled_at, simulated_wait, checks_cpu;
static Uint64 worst_wait, total_wait, rendered, peak_tick, tick_total;
static unsigned framehash=2166136261u, presenthash=2166136261u;
static unsigned before_serial;
static Uint64 poll_cpu, dispatch_cpu;
static Uint64 thread_cpu(void){
    struct timespec t;
    assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t));
    return t.tv_sec*1000000000ull+t.tv_nsec;
}
static int sign(int v){return (v>0)-(v<0);}
static void issue(int i) {
    int k=i%8, grp=i/8;
    assert(i==issued+1 && issued==consumed && i<COUNT);
    issued=i;
    queued_at=clock_us;
    SDL_Event e={.type=SDL_USEREVENT};
    e.user.code=9000+i;
    send(e);
    want_j=k==0 || k==6?0x100:k==2 || k==4?0x200:0;
    want_x=(k==2)-(k==4);
    want_y=-(k==0);
    keyboard[SDL_SCANCODE_RIGHT]=keyboard[SDL_SCANCODE_W]=k==0;
    keyboard[SDL_SCANCODE_LEFT]=keyboard[SDL_SCANCODE_A]=k==4;
    BUTTON(DPAD_LEFT,k==2);
    BUTTON(DPAD_RIGHT,k==6);
    AXIS(RIGHTX,k==2?24000:0);
    if(k==2){
        req=grp%4+1;
        if(grp%2){RT(1);rt_rates++;}
        else {key(SDLK_1+req-1);kb_rates++;}
    }
    if(k==3 && grp%2)RT(0);
    mouse_want=k==1 || k==5;
    if(mouse_want){
        before_serial=ui_motion_serial();
        mx=my=-9999;
        motion(145+(i*47)%93,1);mouse_count++;
    }
    bykey+=k==0 || k==4;
    bypad+=k==2 || k==6;
}
int __real_SDL_PollEvent(SDL_Event*);
int __wrap_SDL_PollEvent(SDL_Event *e) {
    int got=__real_SDL_PollEvent(e);
    if(got && e && e->type==SDL_USEREVENT && e->user.code>=9000){
        assert(e->user.code==9000+issued && polled+1==issued);
        polled=issued;polled_at=clock_us;poll_cpu=thread_cpu();
    }
    if(got && e && e->type==SDL_MOUSEMOTION && e->motion.xrel && mouse_want) {
        mx=e->motion.x-ui_margin; my=e->motion.y;
    }
    return got;
}
void __wrap_SDL_Delay(Uint32 ms) {
    // Sleep is allowed only between iterations, never from poll to game.
    if(issued>=0 && !quit_sent)assert(!sub && polled==consumed && !batch);
    hd40_delay(ms);
}
int __real_pace_batch(const Pacing *,int);
int __wrap_pace_batch(const Pacing *p,int rate) {
    assert(!quit_sent && !batch && !sub && polled==issued);
    assert(issued<0 || consumed+1==issued);
    if(rate!=req)fprintf(stderr,"step %d speed %d expected %d\n",issued,rate,req);
    assert(rate==req && rate>0 && rate<=4);
    batch=__real_pace_batch(p,rate);
    assert(batch==req);
    return batch;
}
void __wrap_run_frame(void) {
    assert(!quit_sent && sub<batch && !!g_ppu_skip_render==(sub+1<batch));
    if(sub==0 && issued>=0){
        assert(polled==issued && issued==consumed+1 && polled_at==clock_us);
        consumed=issued;dispatch_cpu=thread_cpu();
        if(g_joy[0]!=want_j || sign(ui_pan_x)!=want_x || sign(ui_pan_y)!=want_y)
            fprintf(stderr,"step %d got joy=%x pan=%d,%d expected=%x %d,%d\n",
                    issued,g_joy[0],ui_pan_x,ui_pan_y,want_j,want_x,want_y);
        assert(g_joy[0]==want_j && sign(ui_pan_x)==want_x && sign(ui_pan_y)==want_y);
        if(mouse_want) {
            int x,y,ok=ui_mouse_pos(&x,&y);
            if(!ok || x!=mx || y!=my || ui_motion_serial()==before_serial)
                fprintf(stderr,"step %d got mouse=%d,%d expected=%d,%d serial=%u->%u\n",
                    issued,x,y,mx,my,before_serial,ui_motion_serial());
            assert(ok && x==mx && y==my && ui_motion_serial()!=before_serial);
        }
        simulated_wait=clock_us-queued_at;
        total_wait+=simulated_wait;
        if(simulated_wait>worst_wait)worst_wait=simulated_wait;
    }
    sub++;
    Uint64 start=thread_cpu();hd40_frame();
    Uint64 elapsed=thread_cpu()-start;
    tick_total+=elapsed;
    if(elapsed>peak_tick)peak_tick=elapsed;
    framehash=(framehash^g_joy[0])*16777619u;
    for(int i=0;i<0x20000;i+=97)framehash=(framehash^g_wram[i])*16777619u;
}
// Capture all input measurements before the shell checks each audio log.
// A missed callback still fails the run, even if timing matched.
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
    assert(current && current==d && quit_sent && !playing);
    current=0;closes++;
}
int __real_apu_reserve(int16_t *,int);
int __wrap_apu_reserve(int16_t *sample,int n) {
    int got=__real_apu_reserve(sample,n);
    if(getenv("HD41_TRACE"))printf("RESERVE step=%d requested=%d got=%d balance=%d\n",steps,n,got,output_balance(current));
    return got;
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r){
    if(quit_sent) {
        assert(!batch && !sub && !playing && issued==COUNT-1 && consumed==issued);
        assert(rendered==COUNT+1 && blocks==(int)rendered);
        assert(frames==batches[1]+batches[2]*2+batches[3]*3+batches[4]*4);
        for(int i=1;i<=4;i++)assert(batches[i]>=32);
        assert(current && pulls && audible);
        OutputStats st=output_stats(current);
        fprintf(stderr,"callback continued=%u matched=%u joins=%u underruns=%u missing=%u\n",st.continued,st.reconciled,st.joins,st.underruns,st.missing);
        assert(st.continued>0);
        printf("PASS markers=%d first_tick_hits=%d keyboard=%d pad=%d mouse=%d speed_keys=%d speed_rt=%d extra_input_batches=0 poll_to_tick_sleeps=0\n",
            polled+1,consumed+1,bykey,bypad,mouse_count,kb_rates,rt_rates);
        printf("PASS presents=%llu ticks=%d batches=%d/%d/%d/%d slow_draws=%d frame_hash=%08x image_hash=%08x planned_wait_us=%llu longest_wait_us=%llu\n",
            (unsigned long long)rendered,frames,batches[1],batches[2],batches[3],batches[4],slow,framehash,presenthash,
            (unsigned long long)total_wait,(unsigned long long)worst_wait);
        printf("OBS host_thread_cpu_ms=%.3f game_cpu_ms=%.3f peak_tick_cpu_ms=%.3f\n",
             (thread_cpu()-checks_cpu)/1e6,tick_total/1e6,peak_tick/1e6);
        if(stick){SDL_JoystickClose(stick);stick=NULL;}
        __real_SDL_RenderPresent(r);
        return;
    }
    if(!rendered)checks_cpu=thread_cpu();
    assert(issued==consumed && batch && sub==batch && blocks==(int)rendered+1);
    // Include host emulation, reserve work and rendering up to the
    // presentation call. Exclude the test's own pixel readback and
    // imposed delay, neither of which describes real display latency.
    if(issued>=0)printf("CPU %d %llu %llu\n",issued,
        (unsigned long long)(dispatch_cpu-poll_cpu),
        (unsigned long long)(thread_cpu()-poll_cpu));
    int w,h;
    assert(!SDL_GetRendererOutputSize(r,&w,&h) && w>=64 && h>=64);
    Uint32 pixel[64*64];
    SDL_Rect rect={w/2-32,h/2-32,64,64};
    assert(!SDL_RenderReadPixels(r,&rect,SDL_PIXELFORMAT_ARGB8888,pixel,64*4));
    for(int i=0;i<64*64;i++)presenthash=(presenthash^pixel[i])*16777619u;
    __real_SDL_RenderPresent(r);
    if(issued>=0)printf("TRACE %d %d %d %llu %x %x\n",issued,batch,frames,(unsigned long long)simulated_wait,framehash,presenthash);
    batches[batch]++;batch=sub=0;
    int draw_us=steps>=20 && steps<34 ? 24700 :
                steps>=65 && steps<67 ? 78000 :
                steps>=115 && steps<126 ? 32700 : 2300;
    // The old original-font run observed a 200.52 ms write interval.
    // Separately inject that duration as one draw at the vulnerable point.
    if(getenv("HD41_HITCH") && (steps==65 || steps==66))
        draw_us=steps==65 ? 200520 : 2300;
    slow+=draw_us>16640;
    unsigned prev=output_stats(current).underruns;
    if(getenv("HD41_TRACE"))printf("DRAW step=%d duration=%d balance=%d refresh=%d\n",steps,draw_us,output_balance(current),output_needs_reserve(current,2048));
    advance(draw_us);
    if(output_stats(current).underruns>prev)fprintf(stderr,"underrun at step %d draw %d cumulative %u missing %u\n",steps,draw_us,output_stats(current).underruns,output_stats(current).missing);
    steps++;rendered++;
    if(issued+1<COUNT)issue(issued+1);
    else finish();
}
