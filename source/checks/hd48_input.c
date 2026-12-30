// Inject only SDL input, focus, device and clock events. Run the real frontend,
// simulation, PCM callback and software renderer. Never export game data.
#include "hd48_devices.inc"
#include "core/snes.h"

enum { SWITCHES=128, SPEED_CHANGES=SWITCHES/2 };
static int want_j, want_x, want_y, rate=1, tick, pending=-1, polled=-1;
static int mouse_x, mouse_y, next_rate, via_rt, by_hotkey, jumps[5][5];
static unsigned prior_motion, checksum, randomizer, initial_seed;
static unsigned long long samples;
static Uint64 polled_at;
static int game_ticks, first_hits, slow;
static unsigned draw(void) {
    unsigned x=randomizer;
    x^=x<<13; x^=x>>17; x^=x<<5;
    return randomizer=x;
}
static int sign48(int a){return (a>0)-(a<0);}
int __real_SDL_PollEvent(SDL_Event *);
int __wrap_SDL_PollEvent(SDL_Event *e) {
    int got=__real_SDL_PollEvent(e);
    if(got && e && e->type==SDL_USEREVENT && e->user.code>=8000){
        assert(e->user.code==8000+pending && polled+1==pending);
        polled_at=clock_us;polled=pending;
    }
    if(got && e && e->type==SDL_MOUSEMOTION && e->motion.xrel) {
        mouse_x=e->motion.x-ui_margin;mouse_y=e->motion.y;
    }
    return got;
}
int __real_pace_batch(const Pacing *,int);
int __wrap_pace_batch(const Pacing *p,int requested) {
    int actual=__real_pace_batch(p,requested);
    if(mode==48){
        if(actual!=rate)fprintf(stderr,"seed %u switch %d rate %d expected %d\n",initial_seed,pending,actual,rate);
        assert(actual==rate && !tick);
    }
    return actual;
}
void __wrap_run_frame(void) {
    if(mode==48){
        assert(tick<rate && g_ppu_skip_render==(tick+1<rate));
        if(!tick && pending>=0){
            assert(polled==pending && clock_us==polled_at && first_hits==pending);
            if(g_joy[0]!=want_j || sign48(ui_pan_x)!=want_x || sign48(ui_pan_y)!=want_y)
                fprintf(stderr,"switch %d joy %x vs %x pan %d,%d vs %d,%d\n",pending,g_joy[0],want_j,ui_pan_x,ui_pan_y,want_x,want_y);
            assert(g_joy[0]==want_j && sign48(ui_pan_x)==want_x && sign48(ui_pan_y)==want_y);
            if(pending&1) {
                int x,y;
                assert(ui_mouse_pos(&x,&y) && x==mouse_x && y==mouse_y);
                assert(ui_motion_serial()!=prior_motion);
            }
            first_hits++;
        }
        tick++;
    }
    hd40_frame();
}
int __wrap_output_queue(SDL_AudioDeviceID d,const void *ptr,Uint32 n) {
    if(mode==48){
        assert(n%4==0 && n>=520*4 && n<=541*4 && tick==rate);
        samples+=n/4;
        const Uint8 *pcm=ptr;
        for(Uint32 i=0;i<n;i+=13)checksum=checksum*16777619u^pcm[i];
    }
    int ret=hd40_queue(d,ptr,n); assert(ret==0); return ret;
}

static void command(int i) {
    assert(i==pending+1 && i==first_hits);
    pending=i;
    SDL_Event e={.type=SDL_USEREVENT};
    e.user.code=8000+i; send(e);
    int pad=!(i&1);
    int dir=(int)(draw()%4);
    int pan=(int)(draw()%4);
    int angle=9000+draw()%23768;
    want_j=pad?0x100<<dir:0;
    want_x=(pan==0)-(pan==1);
    want_y=(pan==2)-(pan==3);
    // Opposite input alternates each frame. Deliberate deflection should
    // win over a zero-delta synthetic mouse event, not over genuine motion.
    BUTTON(DPAD_RIGHT,pad && dir==0); BUTTON(DPAD_LEFT,pad && dir==1);
    BUTTON(DPAD_DOWN,pad && dir==2); BUTTON(DPAD_UP,pad && dir==3);
    const int drift=(int)(draw()%6001)-3000;
    AXIS(LEFTX,drift);AXIS(LEFTY,-drift);
    AXIS(RIGHTX,pad?angle*want_x:drift); AXIS(RIGHTY,pad?angle*want_y:-drift);
    keyboard[SDL_SCANCODE_D]=!pad && pan==0; keyboard[SDL_SCANCODE_A]=!pad && pan==1;
    keyboard[SDL_SCANCODE_S]=!pad && pan==2; keyboard[SDL_SCANCODE_W]=!pad && pan==3;
    if(pad){
        next_rate=1+(rate+draw()%3)%4;
        // next_rate traverses all other choices, never the current one.
        int trigger=next_rate==1+rate%4 && (draw()&1);
        RT(trigger);
        if(trigger)via_rt++;
        else {key(SDLK_1+next_rate-1);by_hotkey++;}
        jumps[rate][next_rate]++;rate=next_rate;
        SDL_JoystickUpdate();motion(130+(int)(draw()%120),0);
    } else {
        RT(0);SDL_JoystickUpdate();
        prior_motion=ui_motion_serial();mouse_x=mouse_y=-9999;
        motion(145+(int)(draw()%96), (draw()&1)?1:-1);
    }
}
static void alternating(void) {
    if(!steps) {
        initial_seed=randomizer=atoi(getenv("SEED"));
        assert(initial_seed && SDL_GetWindowMouseRect(window));
    }
    assert(tick==rate && blocks==steps+1);
    game_ticks+=tick;tick=0;
    if(pending>=0) {
        assert(first_hits==pending+1 && SDL_ShowCursor(SDL_QUERY)==SDL_DISABLE);
        assert(!!SDL_GetWindowMouseRect(window)==(pending&1));
        if(!(pending&1))assert(!ui_menu_sword());
    }
    if(first_hits==SWITCHES) {
        OutputStats st=output_stats(current);
        assert(playing && current && pulls && audible && blocks==SWITCHES+1 && frames==game_ticks);
        assert(via_rt && by_hotkey && via_rt+by_hotkey==SPEED_CHANGES);
        assert(!st.underruns && !st.missing && st.assisted);
        int mask=0;
        for(int i=1;i<=4;i++)for(int j=1;j<=4;j++)
            if(jumps[i][j])mask|=1<<((i-1)*4+j-1);
        printf("PASS trace seed=%u profile=%d handoffs=%d first=%d hotkeys=%d rt=%d pairs=%x ticks=%d presents=%d stalls=%d stereo=%llu reads=%d continued=%u joins=%u pcm=%08x missing=%u underruns=%u\n",
            initial_seed,device,first_hits,first_hits,by_hotkey,via_rt,mask,frames,blocks,slow,samples,pulls,st.continued,st.joins,checksum,st.missing,st.underruns);
        finish();return;
    }
    int us=2000+(int)(draw()%6200);
    if(steps==20 || steps==68 || steps==101){us=78000+(int)(draw()%37000);slow++;}
    advance(us);
    command(steps);
}
static void interruption(void) {
    int round=steps/14;
    int k=steps%14;
    if(round==rounds){
        assert(!saved && !restored && !joy && !panx && !pany);
        printf("PASS focus profile=%d cycles=%d stopped_hidden=1 held_safe=1\n",device,rounds);
        finish();return;
    }
    int variant=round%6;
    int target=1+(variant+round/6)%4; // all 24 pause and speed combinations
    int via_space=(variant==2 || variant==4);
    int via_lt=(variant==3 || variant==5);
    int manual=variant>=4 || variant==1;
    if(k>=2 && k<=11 && (variant || (k>=4 && k<=8))) {
        if(frames!=before)fprintf(stderr,"focus variant=%d phase=%d frames=%d prior=%d\n",variant,k,frames,before);
        assert(frames==before);
    }
    switch(k) {
    case 0: key(SDLK_1+target-1);motion(180,1);break;
    case 1:
        before=frames;
        if(manual)key(SDLK_p);
        if(via_space)key(SDLK_SPACE);
        if(via_lt)LT(1);
        break;
    case 3:
        before=frames;setfocus(0);break;
    case 4:
        assert(!SDL_GetWindowMouseRect(window) && SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE);
        assert(!playing);
        key(SDLK_ESCAPE);key(SDLK_F5);key(SDLK_F7);
        keyboard[SDL_SCANCODE_X]=keyboard[SDL_SCANCODE_W]=1;
        AXIS(RIGHTX,26000);BUTTON(B,1);break;
    case 5:
        if(round&2){LT(0);keyup(SDLK_SPACE);}
        key(SDLK_1);break;
    case 8:setfocus(1);break;
    case 9:
        if(!variant)assert(frames==before+target && !joy && !panx && !pany);
        LT(0);keyup(SDLK_SPACE);break;
    case 11:
        if(variant)key(SDLK_p);
        before=frames;break;
    case 12:
        assert(frames==before+target && !joy && !panx && !pany);
        memset(keyboard,0,sizeof keyboard);BUTTON(B,0);AXIS(RIGHTX,0);break;
    case 13:assert(!joy && !panx && !pany);break;
    }
}
#include "hd48_input_drop.h"
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if(!steps)rounds=atoi(getenv("ROUNDS"));
    if(quit_sent){
        assert(!bad && !playing && !lost && !SDL_GetWindowMouseRect(window));
        if(stick){SDL_JoystickClose(stick);stick=NULL;}
    } else {
        if(mode==48)alternating();
        else if(mode==49)interruption();
        else if(mode==50)drop_guide();
        else abort();
        steps++;
    }
    __real_SDL_RenderPresent(r);
    if(mode!=48)advance(2300);
}
