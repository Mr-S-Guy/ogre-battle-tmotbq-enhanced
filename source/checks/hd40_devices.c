// Real SDL2 software rendering, virtual joysticks, game and frontend.
// The device clock, focus, device loss and driver failures are simulated.
// Nothing writes to the player's profile or records audio or pictures.
#define __wrap_SDL_RenderPresent prior_present
#define __wrap_run_frame prior_frame
#define __wrap_SDL_SetWindowFullscreen prior_fullscreen
#include "hd17.c"
#undef __wrap_run_frame
#undef __wrap_SDL_RenderPresent
#undef __wrap_SDL_SetWindowFullscreen
#include "platform/audio_output.h"
#include "wide.h"
#include <dirent.h>

static int rounds, panx, pany, joy, bad, fail_full, saved, restored;
static int connects, disconnects, changes, devices, targets, modes, images;
static int before, initial, layouts[7], new_epoch;
// A run of late frames exercises a different failure path from a
// single stall. Entries specify virtual draw time and consecutive draws.
static const struct {int us,count;} bursts[]={
#if defined(HD41_DEEP)
    {36000,30},
#elif defined(HD40_LONG_BURSTS)
    {24700,44},{29000,28},{32700,21},{38600,16},{42000,14},{57000,9},
#else
    {24700,16},{26200,15},{29300,12},{32700,9},{34500,8},{38600,6},
    {42000,5},{50100,4},{53400,4},{65500,3},{79500,2},{90000,2},
    {32700,13},{24700,26},{35500,11},{42700,8},{57000,5},{122000,2}
#endif
};
#ifdef HD40_LONG_BURSTS
enum { PERIOD=128 };
#else
enum { PERIOD=72 };
#endif
enum { STALLS=sizeof bursts/sizeof bursts[0] };
static int pad_opens,pad_closes,fd_baseline=-1;
static Uint8 keyboard[SDL_NUM_SCANCODES];
const Uint8 *__wrap_SDL_GetKeyboardState(int *count) {
    if(count)*count=SDL_NUM_SCANCODES;
    return keyboard;
}
static int fd_count(void) {
    DIR *d=opendir("/proc/self/fd");
    if(!d)return -1;
    int n=0;struct dirent *entry;
    while((entry=readdir(d)))if(entry->d_name[0]!='.')n++;
    closedir(d);
    return n;
}
SDL_GameController *__real_SDL_GameControllerOpen(int);
SDL_GameController *__wrap_SDL_GameControllerOpen(int index) {
    SDL_GameController *p=__real_SDL_GameControllerOpen(index);
    if(p)pad_opens++;
    assert(pad_opens-pad_closes<=4);
    return p;
}
void __real_SDL_GameControllerClose(SDL_GameController *);
void __wrap_SDL_GameControllerClose(SDL_GameController *p) {
    assert(p && pad_opens>pad_closes);
    pad_closes++;
    __real_SDL_GameControllerClose(p);
}
static void check_result(int ok,const char *message) {
    if(ok) return;
    fprintf(stderr,"FAILED mode %d step %d: %s\n",mode,steps,message);
    ++bad;
    if(bad>=5) abort();
}
void __wrap_run_frame(void) {
    joy=g_joy[0];panx=ui_pan_x;pany=ui_pan_y;
    prior_frame();
}
int __wrap_history_save(void){saved++;return 1;}
int __wrap_history_load(int slot){(void)slot;restored++;return 0;}

static void send(SDL_Event e) { assert(SDL_PushEvent(&e)==1); }
static void win_event(Uint8 what) {
    SDL_Event e={.type=SDL_WINDOWEVENT};
    e.window.windowID=SDL_GetWindowID(window);
    e.window.event=what;send(e);
}
static void setfocus(int active) {
    focused=active;
    win_event(active?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST);
}
static void keyup(SDL_Keycode k) {
    SDL_Event e={.type=SDL_KEYUP};
    e.key.keysym.sym=k;send(e);
}
static void detach(void) {
    assert(stick && SDL_JoystickGetAttached(stick));
    SDL_JoystickClose(stick);stick=NULL;
    assert(!SDL_JoystickDetachVirtual(index_of_stick));
    disconnects++;
}
static void connect_next(void) {
    assert(!stick);
    device=(device+1)%7;attach(device);
    layouts[device]++;connects++;
}

// A device leaves a stale ID behind if the frontend misses its removal.
// Exercise the actual output queue and its callback on a controlled clock.
static SDL_AudioDeviceID current;
static SDL_AudioSpec speaker;
static Uint64 clock_us=1000000, next_pull;
static int playing, absent, opens, attempts, closes, pulls, audible, blocks;
static int fresh, disconnect_seen, waiting, lost;
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *name,int cap,const SDL_AudioSpec *spec,
                                             SDL_AudioSpec *result,int flags) {
    assert(!name && !current && !cap && !flags && spec->callback && spec->freq==32000 &&
           spec->channels==2 && spec->format==AUDIO_S16SYS && spec->samples==512);
    attempts++;
    if(absent || (mode==44 && !steps)) {
        SDL_SetError("Test output unavailable");
        return 0;
    }
    *result=speaker=*spec;
    fresh=1;playing=0;opens++;
    return current=700+opens;
}
void __wrap_SDL_LockAudioDevice(SDL_AudioDeviceID d){assert(d && d==current);}
void __wrap_SDL_UnlockAudioDevice(SDL_AudioDeviceID d){assert(d && d==current);}
void __wrap_SDL_PauseAudioDevice(SDL_AudioDeviceID d,int pause) {
    assert(d && d==current);
    if(!pause && !playing) {
        assert(output_depth(d)>=4*2048);
        next_pull=clock_us+16000;
    }
    playing=!pause;
}
void __wrap_SDL_CloseAudioDevice(SDL_AudioDeviceID d) {
    assert(d && d==current);
    OutputStats stats=output_stats(d);
    if(mode==47) {
        assert(blocks==STALLS*(PERIOD-1)+1 && stats.continued==stats.reconciled && stats.assisted);
        printf("PASS %d bursts at 4x, %u reserve frames, %u matched, %d audio blocks\n",
               STALLS,stats.continued,stats.reconciled,blocks);
    }
    assert(!stats.underruns && !stats.missing);
    current=0;playing=0;closes++;disconnect_seen=0;
}
int __real_output_queue(SDL_AudioDeviceID,const void *,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void *data,Uint32 n) {
    assert(d && d==current && data && n);
    if(disconnect_seen) lost++;
    if(fresh) {
        assert(!output_depth(d) && !output_balance(d) && output_needs_reserve(d,OUTPUT_SPARE));
        fresh=0;
    }
    blocks++;
    if(mode==47 && getenv("HD40_TRACE")) {
        OutputStats s=output_stats(d);
        fprintf(stderr,"%d %llu balance=%d reserve=%d assists=%u missing=%u\n",
                steps,(unsigned long long)clock_us,output_balance(d),output_needs_reserve(d,2048),s.assisted,s.missing);
    }
    return __real_output_queue(d,data,n);
}
static void advance(Uint64 usec) {
    clock_us+=usec;
    while(playing && !disconnect_seen && next_pull<=clock_us) {
        int16_t pcm[1024];
        speaker.callback(speaker.userdata,(Uint8 *)pcm,sizeof pcm);
        for(int i=0;i<1024;i++)if(pcm[i]){audible++;break;}
        next_pull+=16000;pulls++;
    }
}
Uint32 __wrap_SDL_GetTicks(void){return clock_us/1000;}
Uint64 __wrap_SDL_GetPerformanceCounter(void){return clock_us;}
Uint64 __wrap_SDL_GetPerformanceFrequency(void){return 1000000;}
void __wrap_SDL_Delay(Uint32 ms){advance(1000u*ms);}
static void audio_event(Uint32 type,Uint32 which,Uint8 capture) {
    SDL_Event e={.type=type};
    e.adevice.which=which;e.adevice.iscapture=capture;send(e);
}
static void unplug(int unavailable) {
    assert(current && !disconnect_seen);
    disconnect_seen=1;absent=unavailable;
    audio_event(SDL_AUDIODEVICEREMOVED,current,0);
}

// SDL_RENDER_DEVICE_RESET invalidates all textures, unlike a target reset.
// Track live handles and fail any attempt to reuse a pre-reset texture.
static struct {SDL_Texture *t;int epoch;} textures[96];
SDL_Texture *__real_SDL_CreateTexture(SDL_Renderer *,Uint32,int,int,int);
SDL_Texture *__wrap_SDL_CreateTexture(SDL_Renderer *r,Uint32 f,int a,int w,int h) {
    SDL_Texture *t=__real_SDL_CreateTexture(r,f,a,w,h);
    if(t)for(int i=0;i<96;i++)if(!textures[i].t) {
        textures[i].t=t;textures[i].epoch=new_epoch;return t;
    }
    abort();
}
void __real_SDL_DestroyTexture(SDL_Texture *);
void __wrap_SDL_DestroyTexture(SDL_Texture *t) {
    for(int i=0;i<96;i++)if(t && textures[i].t==t)textures[i].t=NULL;
    __real_SDL_DestroyTexture(t);
}
static void legal(SDL_Texture *t) {
    for(int i=0;i<96;i++)if(t && textures[i].t==t) {
        check_result(textures[i].epoch==new_epoch,"pre-reset texture was reused");return;
    }
}
int __real_SDL_RenderCopy(SDL_Renderer *,SDL_Texture *,const SDL_Rect *,const SDL_Rect *);
int __wrap_SDL_RenderCopy(SDL_Renderer *r,SDL_Texture *t,const SDL_Rect *p,const SDL_Rect *q) {
    legal(t);return __real_SDL_RenderCopy(r,t,p,q);
}
int __real_SDL_RenderCopyEx(SDL_Renderer *,SDL_Texture *,const SDL_Rect *,const SDL_Rect *,double,const SDL_Point *,SDL_RendererFlip);
int __wrap_SDL_RenderCopyEx(SDL_Renderer *r,SDL_Texture *t,const SDL_Rect *p,const SDL_Rect *q,double a,const SDL_Point *c,SDL_RendererFlip f) {
    legal(t);return __real_SDL_RenderCopyEx(r,t,p,q,a,c,f);
}
int __real_SDL_SetWindowFullscreen(SDL_Window *,Uint32);
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags) {
    assert(w==window);
    if(fail_full){fail_full=0;return SDL_SetError("Test display unavailable");}
    int rc=__real_SDL_SetWindowFullscreen(w,flags);
    if(!rc){fs=!!flags;modes++;}
    return rc;
}

static void pad_changes(void) {
    int k=steps/7,phase=steps%7;
    if(k==rounds) {
        assert(!joy && !panx && !pany && !saved && !restored);
        for(int n=0;rounds>=7 && n<7;n++)assert(layouts[n]);
        assert(connects==2*rounds && disconnects==connects);
        printf("PASS controller cycles=%d attachments=%d detachments=%d dual-stick samples=%d disconnects with modifier held=%d\n",
               connects,connects,disconnects,k,k);
        finish();return;
    }
    switch(phase) {
    case 0:
        assert(!joy && !panx && !pany && SDL_GetWindowMouseRect(window));
        AXIS(LEFTX,26000); AXIS(RIGHTX,11500);break;
    case 1:
        assert(joy==0x100 && panx>0 && panx<UI_PAN_FULL && !pany);
        assert(!SDL_GetWindowMouseRect(window));
        initial=panx;AXIS(RIGHTX,32767);break;
    case 2:
        assert(joy==0x100 && panx>initial && panx==UI_PAN_FULL && !pany);
        detach();motion(160,1);connect_next();break;
    case 3:
        assert(!joy && !panx && !pany && SDL_GetWindowMouseRect(window));
        before=frames;LT(1);break;
    case 4:
        assert(frames==before && !SDL_GetWindowMouseRect(window));
        BUTTON(BACK,1);break;
    case 5:
        assert(frames==before && !saved && !restored);
        detach();break;
    case 6:
        // HD48 keeps an interrupted guide paused until explicit resume.
        assert(frames==before && !joy && !panx && !pany && !saved && !restored);
        key(SDLK_p);motion(193,1);connect_next();break;
    }
}
static void picture(SDL_Renderer *r,int w,int h) {
    Uint32 *pixels=malloc((size_t)w*h*4);
    assert(pixels && !SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,pixels,w*4));
    int count=0;
    for(int i=0;i<w*h;i+=19)count+=!!(pixels[i]&0xffffff);
    free(pixels);
    check_result(count>w*h/500,"blank or almost blank picture");
    images++;
}
static void display(SDL_Renderer *r) {
    int w,h,lw,lh;
    static int narrow;
    assert(!SDL_GetRendererOutputSize(r,&w,&h) && w>0 && h>0);
    SDL_RenderGetLogicalSize(r,&lw,&lh);
    int m=narrow?0:(int)((224LL*w+h)/(2*h))-128;
    if(m<0)m=0;
    if(m>WIDE_LIMIT)m=WIDE_LIMIT;
    assert(ui_margin==m && lw==256+2*m && lh==224);
    const SDL_Rect *clip=SDL_GetWindowMouseRect(window);
    assert(clip && clip->x>=0 && clip->y>=0 && clip->w>0 && clip->h>0);
    assert(clip->x+clip->w<=w && clip->y+clip->h<=h);
    if(steps%97==0 || w>=1920)picture(r,w,h);
    if(changes>=rounds && !fs) {
        printf("PASS display sizes=%d fullscreen transitions=%d device resets=%d target resets=%d sampled pictures=%d\n",
               changes,modes,devices,targets,images);finish();return;
    }
    int k=steps%40;
    if(k==2 || k==8)key(SDLK_ESCAPE);
    if(k==11 || k==19)key(SDLK_p);
    if(k==23)key(SDLK_SPACE);
    if(k==27)keyup(SDLK_SPACE);
    if(k==3 || k==5 || k==13 || k==17 || k==24 || k==26 || k==32 || k==36) {
        key(SDLK_F8);narrow=!narrow;
    }
    if(k==4 || k==14 || k==25 || k==37) {
        SDL_Event e={.type=SDL_RENDER_DEVICE_RESET};
        devices++;new_epoch++;send(e);
    }
    if(k==7 || k==20 || k==28) {
        SDL_Event e={.type=SDL_RENDER_TARGETS_RESET};
        targets++;send(e);
    }
    if(k==30) {fail_full=1;key(SDLK_F11);}
    if(k==15 || k==16) {key(SDLK_F11);return;}
    assert(!fs);
    static const int special[][2]={{256,224},{512,448},{800,600},{1280,720},{1920,1080},
        {2560,1440},{3440,1440},{3840,2160},{5120,1440},{900,1600},{320,240},{801,451}};
    int nw=256+(steps*137)%517,nh=224+(steps*91)%257;
    if(steps%401<12){nw=special[steps%401][0];nh=special[steps%401][1];}
    if(nw==w && nh==h)nw++;
    SDL_SetWindowSize(window,nw,nh);
    SDL_GetWindowSize(window,&w,&h);
    assert(w==nw && h==nh);
    changes++;
}

// A single OS event pump can deliver both halves of Alt-Tab. SDL focus
// getters then show only the final state. Events in between belong to
// another application and must not trigger a shortcut, save, or pause.
static void interrupts(void) {
    int k=steps%16;
    if(steps==rounds*16) {
        assert(!saved && !restored);
        printf("PASS %d focus loss/restore batches, %d foreground trigger and pause cycles\n",rounds*3,rounds);
        finish();return;
    }
    switch(k) {
    case 0:
        before=frames;
        setfocus(0);win_event(SDL_WINDOWEVENT_MINIMIZED);
        key(SDLK_F5);key(SDLK_F7);key(SDLK_F11);key(SDLK_F8);key(SDLK_ESCAPE);
        win_event(SDL_WINDOWEVENT_RESTORED);
        key(SDLK_F5); // visible again, still in the background
        setfocus(1);break;
    case 1:
        check_result(!saved && !restored && !fs && ui_margin>0 && frames==before+1,
                     "background keyboard actions in a combined focus batch");
        setfocus(0);LT(1);AXIS(RIGHTX,25400);AXIS(LEFTX,-24900);
        BUTTON(RIGHTSHOULDER,1);SDL_JoystickUpdate();setfocus(1);
        break;
    case 2:
        check_result(!saved && frames==before+2 && !joy && !panx,
                     "background controller actions in a combined focus batch");
        LT(0);AXIS(RIGHTX,0);AXIS(LEFTX,0);BUTTON(RIGHTSHOULDER,0);break;
    case 3:
        check_result(!joy && !panx,"held input leaked after restoration");
        motion(177,1);break;
    case 4:
        assert(SDL_GetWindowMouseRect(window));
        setfocus(0);break;
    case 5:
        assert(!SDL_GetWindowMouseRect(window) && SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE);
        LT(1);BUTTON(LEFTSHOULDER,1);AXIS(RIGHTY,32767);
        key(SDLK_ESCAPE);key(SDLK_F6);key(SDLK_F11);break;
    case 6:
        assert(!restored && !pany && !fs && !joy);
        setfocus(1);before=frames;break;
    case 7:
        assert(frames==before+1 && !joy && !pany && SDL_GetWindowMouseRect(window));
        LT(0);BUTTON(LEFTSHOULDER,0);AXIS(RIGHTY,0);break;
    case 8:before=frames;LT(1);break;
    case 9: assert(before==frames);BUTTON(BACK,1);break;
    case 10:assert(before==frames);BUTTON(BACK,0);LT(0);break;
    case 11:assert(before+1==frames && joy==0x2000);break;
    case 12:assert(!joy);BUTTON(BACK,1);before=frames;break;
    case 13:assert(before==frames);BUTTON(BACK,0);break;
    case 14:assert(before==frames);key(SDLK_ESCAPE);break;
    case 15:assert(before+1==frames && !joy);break;
    }
}

static void audio_changes(void) {
    if(steps<10)return;
    int seq=(steps-10)/38;
    int phase=(steps-10)%38;
    if(seq==rounds) {
        assert(playing && current && !lost && pulls && audible && !disconnect_seen);
        assert(opens==rounds*3+1 && opens==closes+1);
        printf("PASS active+Esc+guide audio losses=%d successful opens=%d callback reads=%d nonzero reads=%d stale writes=%d\n",
               3*rounds,opens,pulls,audible,lost);
        finish();return;
    }
    switch(phase) {
    case 0:
        assert(playing && current);initial=opens;before=frames;
        audio_event(SDL_AUDIODEVICEREMOVED,current,1);
        audio_event(SDL_AUDIODEVICEREMOVED,current+20,0);
        audio_event(SDL_AUDIODEVICEADDED,0,0);break;
    case 1:
        assert(playing && opens==initial);
        unplug(0);break;
    case 2:check_result(opens==initial+1 && !playing && !lost,"active output did not reopen cleanly");break;
    case 7:
        assert(playing && frames>before);key(SDLK_ESCAPE);key(SDLK_RETURN);before=frames;break;
    case 8:assert(before==frames && playing);unplug(1);break;
    case 9:
        assert(!current && !playing);waiting=attempts;
        audio_event(SDL_AUDIODEVICEADDED,0,1);break;
    case 10:
        assert(!current && attempts==waiting);
        absent=0;audio_event(SDL_AUDIODEVICEADDED,0,0);break;
    case 11:
        assert(current && !playing && opens==initial+2);
        key(SDLK_DOWN);key(SDLK_LEFT);break;
    case 17:
        assert(before==frames && playing);
        key(SDLK_ESCAPE);key(SDLK_ESCAPE);break;
    case 18:
        assert(frames>before);key(SDLK_SPACE);before=frames;break;
    case 19:assert(!playing && !output_depth(current));unplug(0);break;
    case 20:assert(current && !playing && opens==initial+3 && !output_depth(current));break;
    case 23:assert(before==frames && !playing);keyup(SDLK_SPACE);break;
    case 32:assert(playing && frames>before);break;
    }
}
static void delayed_device(void) {
    switch(steps) {
    case 0:assert(!current && attempts);key(SDLK_ESCAPE);break;
    case 1:absent=0;audio_event(SDL_AUDIODEVICEADDED,0,0);break;
    case 2:check_result(!!current,"output connected after silent startup was ignored");break;
    case 9:assert(playing && opens==1);unplug(1);break;
    case 10:assert(!current);waiting=attempts;absent=0;break;
    case 11:assert(!current);advance(5500000);break;
    case 12:check_result(current && attempts==waiting+1,"no retry after delayed driver availability");break;
    case 22:assert(playing && pulls && audible);key(SDLK_ESCAPE);break;
    case 26:
        assert(current && playing && !lost && opens==2 && closes==1);
        puts("PASS silent startup, device added in Esc, delayed driver recovery without an add event");
        finish();break;
    }
}

// Four simultaneous active slots. The fifth must be usable after one
// disconnects, even if that fifth device originally arrived while full.
static void overflow(void) {
    static SDL_Joystick *held[5];
    switch(steps) {
    case 0:
        held[0]=stick;
        for(int i=1;i<=4;i++) {attach(i);held[i]=stick;}
        break;
    case 1:assert(SDL_NumJoysticks()==5);AXIS(RIGHTX,32767);break;
    case 2:
        assert(!panx);AXIS(RIGHTX,0);
        SDL_JoystickClose(held[2]);assert(!SDL_JoystickDetachVirtual(2));break;
    case 3:assert(SDL_NumJoysticks()==4);AXIS(RIGHTX,31700);break;
    case 4:
        check_result(panx>0,"fifth controller remained ignored after a slot opened");
        AXIS(RIGHTX,0);break;
    case 5:
        assert(!panx);stick=held[0];LT(1);stick=held[3];BUTTON(RIGHTSHOULDER,1);before=frames;break;
    case 6:
        assert(frames==before && !saved);BUTTON(RIGHTSHOULDER,0);stick=held[0];LT(0);break;
    case 7:
        assert(frames==before+1 && !joy);
        for(int i=0;i<5;i++)if(i!=2)SDL_JoystickClose(held[i]);
        stick=NULL;
        for(int i=3;i>=0;i--)assert(!SDL_JoystickDetachVirtual(i));
        break;
    case 8:
        assert(!SDL_NumJoysticks() && !joy && !panx && !pany);
        puts("PASS fifth controller takes vacant slot, no cross-pad save, all disconnected");
        finish();break;
    }
}
static void layers(void) {
    switch(steps) {
    case 0:before=frames;LT(1);break;
    case 1:assert(frames==before);key(SDLK_ESCAPE);key(SDLK_RETURN);break;
    case 2:assert(frames==before);detach();motion(140,1);break;
    case 3:assert(frames==before && SDL_GetWindowMouseRect(window));key(SDLK_ESCAPE);break;
    case 4:assert(frames==before);key(SDLK_ESCAPE);break;
    case 5:
        assert(frames==before+1 && !joy);
        setfocus(0);
        keyboard[SDL_SCANCODE_RIGHT]=keyboard[SDL_SCANCODE_D]=1;
        keyboard[SDL_SCANCODE_RETURN]=keyboard[SDL_SCANCODE_X]=1;
        break;
    case 6:assert(!joy && !panx);setfocus(1);break;
    case 7:
        check_result(!joy && !panx,"background keyboard state moved, confirmed or panned on focus return");
        keyboard[SDL_SCANCODE_LEFT]=keyboard[SDL_SCANCODE_W]=1;
        break;
    case 8:
        assert(joy==0x0200 && pany<0 && !panx);
        memset(keyboard,0,sizeof keyboard);break;
    case 9:assert(!joy && !panx && !pany);keyboard[SDL_SCANCODE_RIGHT]=keyboard[SDL_SCANCODE_D]=1;break;
    case 10:assert(joy==0x0100 && panx>0);memset(keyboard,0,sizeof keyboard);break;
    case 11:
        assert(!joy && !panx && !pany);
        puts("PASS disconnect during Sounds with LT held, Esc back one level then resume, held and fresh keys");
        finish();break;
    }
}
static void late_frames(void) {
    int p=steps/PERIOD,q=steps%PERIOD;
    if(!steps)key(SDLK_4);
    if(p==STALLS){finish();return;}
    if(q>=20 && q<20+bursts[p].count)assert(frames==before+4);
    before=frames;
    if(q==PERIOD-12) {
        OutputStats s=output_stats(current);
        if(s.underruns)fprintf(stderr,"%d x %d us, underruns=%u missing=%u\n",
                               bursts[p].count,bursts[p].us,s.underruns,s.missing);
        assert(!s.underruns && !s.missing && s.continued==s.reconciled);
    }
    // Reprime the device between bursts without reloading the game.
    if(q==PERIOD-11 || q==PERIOD-10)key(SDLK_p);
}
void __real_SDL_Quit(void);
void __wrap_SDL_Quit(void) {
    assert(quit_sent && !current && opens==closes && pad_opens==pad_closes);
    printf("PASS balanced opens/closes for %d controllers and %d virtual outputs\n",pad_opens,opens);
    __real_SDL_Quit();
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if(!steps) { rounds=atoi(getenv("ROUNDS"));assert(rounds>0); }
    if(mode==40 && !quit_sent && !(steps%7)) {
        int n=fd_count();
        if(!steps)fd_baseline=n;
        assert(n==fd_baseline && pad_opens-pad_closes==1 && SDL_NumJoysticks()==1);
        if(steps==rounds*7)printf("PASS %d stable descriptor/handle checks, descriptors=%d\n",rounds+1,n);
    }
    if(quit_sent) {
        assert(!bad && !playing && !lost);
        assert(!SDL_GetWindowMouseRect(window) && SDL_ShowCursor(SDL_QUERY)==SDL_ENABLE);
        if(stick) {SDL_JoystickClose(stick);stick=NULL;}
    } else {
        switch(mode) {
        case 40:pad_changes();break;
        case 41:display(r);break;
        case 42:interrupts();break;
        case 43:audio_changes();break;
        case 44:delayed_device();break;
        case 45:overflow();break;
        case 46:layers();break;
        case 47:late_frames();break;
        default:abort();
        }
        assert(!bad);
        steps++;
    }
    __real_SDL_RenderPresent(r);
    int p=steps/PERIOD,q=steps%PERIOD;
    advance(mode==47 && p<STALLS && q>=20 && q<20+bursts[p].count ? bursts[p].us : 2300);
}
