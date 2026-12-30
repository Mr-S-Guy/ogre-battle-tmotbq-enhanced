// Stand-alone synthetic renderer comparison and real SDL2 frontend exercise.
// No cartridge or installed data. Link to both versions of hdfont_render.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <SDL.h>
#include "platform.h"
#include "paths.h"
#include "hdfont.h"
#include "core/hdtext.h"
#include "savestate.h"
uint16_t g_joy[2]; uint32_t g_framebuf[256*240];
static HdCell cells[HD_MAX_CELLS];
static int count, frame, empties, nchecks, queue_err, stalls, limit, to_send;
static uint64_t sent, produced;
int ppu_hd_cells(const HdCell **out){*out=cells;return count;}
void ppu_hd_set_font(const uint8_t *f,const char*c){}
int g_hd_text=1;
int wide_capture,wide_rows,wide_stage_hud;
uint32_t wide_pixels[224][256];
int state_load(const char*p){return 1;}
int state_save(const char*p){return 1;}
void sram_save(void){}
uint32_t sram_sum(void){return 0;}
void baseline(const uint32_t*,int,uint32_t*);
static void scene(int n,int mode) {
    count=n;
    for(int i=0;i<256*224;i++)g_framebuf[i]=0xff000000u|(i*0x4321u);
    for(int i=0;i<n;i++){
        HdCell *c=cells+i;
        c->ch=hdfont_chars[i%strlen(hdfont_chars)];
        c->x=(i%32)*8;c->y=((i/32)%28)*8;
        uint32_t col=mode?0xff000000u|(i*274539u):0xffffddffu;
        for(int j=0;j<64;j++){
            c->px[j]=(j*7+i)%5==0 && j!=0 ? 3:0;
            g_framebuf[(c->y+j/8)*256+c->x+j%8]=c->px[j]?col:0xff001122u;
        }
        if(mode && i%7==0)g_framebuf[c->y*256+c->x+3]=0x00123456;
        if(mode && i%29==0)c->ch=0;
        if(mode && i%11==0)c->x=254;
    }
}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec*1e-6;}
static int cmp(const void*a,const void*b){double v=*(const double*)a-*(const double*)b;return (v>0)-(v<0);}
static int check(void){
    uint32_t *a=malloc(256*224*64*4),*b=malloc(256*224*64*4);
    const int n[]={0,48,320,896,2048};
    int cases=0;
    for(int s=1;s<=8;s++)for(int j=0;j<5;j++)for(int m=0;m<2;m++){
        scene(n[j],m);
        baseline(g_framebuf,s,a);hdfont_render(g_framebuf,s,b);
        if(memcmp(a,b,256*224*s*s*4)){fprintf(stderr,"pixel difference: %d %d %d\n",s,j,m);return 1;}
        cases++;
    }
    printf("%d pixel comparisons passed.\n",cases);
    scene(320,0);
    for(int s=3;s<=8;s+=5){
        double old[41],patch[41];
        for(int j=0;j<41;j++){
            g_framebuf[256*220]++;
            double t=now();baseline(g_framebuf,s,a);old[j]=now()-t;
            t=now();hdfont_render(g_framebuf,s,b);patch[j]=now()-t;
        }
        qsort(old,41,sizeof(double),cmp);qsort(patch,41,sizeof(double),cmp);
        printf("%dx, 320 cells, 41 frames, median CPU draw ms: upstream %.3f patched %.3f\n",s,old[20],patch[20]);
    }
    free(a);free(b);return 0;
}
// SDL's dummy display only supports software rendering.
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window*w,int i,Uint32 f){
    SDL_Renderer *r=SDL_CreateSoftwareRenderer(SDL_GetWindowSurface(w));
    if(!r){fprintf(stderr,"%s\n",SDL_GetError());exit(3);}return r;
}
Uint32 __real_output_depth(SDL_AudioDeviceID d);
Uint32 __wrap_output_depth(SDL_AudioDeviceID d){
    Uint32 q=__real_output_depth(d);
    if(++nchecks>1 && q==0)empties++;
    return q;
}
int __real_output_queue(SDL_AudioDeviceID,const void*,Uint32);
int __wrap_output_queue(SDL_AudioDeviceID d,const void*p,Uint32 n){
    int rc=__real_output_queue(d,p,n);
    if(rc||n!=to_send*4)queue_err++;
    sent+=n/4;return rc;
}
void run_frame(void){
    frame++;
    // 3 ms per frame, with one extra 20 ms delay every 25 frames.
    SDL_Delay(stalls && frame%25==0?23:3);
    g_framebuf[220*256]++;
    if(frame==limit-1){SDL_Event e={.type=SDL_QUIT};SDL_PushEvent(&e);}
}
int apu_take_samples(int16_t *out,int max){
    int n=(int)(frame*(32000.0/60.0988))-produced;
    if(n>max)abort();
    memset(out,0,n*4);produced+=n;return to_send=n;
}
int main(int argc,char**argv){
    if(argc==1)return check();
    paths_init(NULL,NULL);
    Options o={.hd_font=1,.scale=atoi(argv[1])};
    stalls=atoi(argv[2]);limit=atoi(argv[3]);
    scene(320,0);double t=now();int rc=frontend_run(&o);
    printf("%dx, frames=%d submitted=%llu produced=%llu queue_errors=%d empty_checks_after_first=%d duration_ms=%.0f\n",o.scale,frame,(unsigned long long)sent,(unsigned long long)produced,queue_err,empties,now()-t);
    return rc||frame!=limit||!sent||sent!=produced||queue_err;
}
void wide_mark_units(int margin) {}

// Synthetic frontend tests do not load any game screens. The full
// integration tests in hd22.c use the real engine's entry points.
#include "game/names.h"
#include "game/guide_page.h"
int guide_page(int focused_id){return GUIDE_PLAY;}
#include "game/name_session.h"
int names_inspect(NameCard *c){c->id=-1;return 0;}
int names_card(NameCard *c){c->id=-1;return 0;}
int names_read_only(void){return 0;}
int name_screen(void){return 0;}
void name_type(const char *text){}
void name_input_reset(void){}
int rename_active(void){return 0;}
int rename_begin(int slot){return 0;}
int rename_done(void){return 0;}
void rename_cancel(void){}
void rename_original(void){}
int rename_return(void){return 0;}
