#define _POSIX_C_SOURCE 200809L
#include "hd17_audio.c"
#include <time.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <SDL.h>
static double ms(clockid_t id) {
    struct timespec t;
    clock_gettime(id,&t);
    return (double)t.tv_sec*1000+(double)t.tv_nsec/1e6;
}
static int frames,held[400],presence[400];
static double cpu[400], elapsed[400], start, beginning;
static int compare(const void *a,const void *b) {
    return (*(const double*)a > *(const double*)b) - (*(const double*)a < *(const double*)b);
}
unsigned __real_output_depth(SDL_AudioDeviceID);
unsigned __wrap_output_depth(SDL_AudioDeviceID d) {
    double now=ms(CLOCK_MONOTONIC),tick=ms(CLOCK_THREAD_CPUTIME_ID);
    unsigned n=__real_output_depth(d);
    // SDL may query its queue several times during a single frame.
    if(f==frames) return n;
    assert(f==frames+1 && f<=360);
    if (frames) {
        cpu[frames]=tick-start;
        elapsed[frames]=now-beginning;
        held[frames]=frames%30>=7 && frames%30<=12;
        if(!n || elapsed[frames]>65)
            printf("Frame %d, LT %s, panel %s, queue %u, interval %.2f ms, main thread CPU %.2f ms\n",
              frames,held[frames]?"down":"up",presence[frames]?"drawn":"absent",n/4,elapsed[frames],cpu[frames]);
    }
    start=tick; beginning=now;
    frames++;
    if(frames==360) for(int j=0;j<=1;j++){
        int count=0,shows=0; double a[400]={0};
        for(int k=1;k<360;k++) if(held[k]==j) {
            assert(held[k] || !presence[k]);
            a[count++]=cpu[k];
            shows+=presence[k];
        }
        qsort(a,count,sizeof(double),compare);
        printf("LT %s, %d intervals, panel drawn %d, thread CPU ms median %.3f, P95 %.3f, max %.3f\n",j?"down":"up",count,shows,a[count/2],a[count*95/100],a[count-1]);
    }
    return n;
}
int __real_SDL_RenderCopy(SDL_Renderer *, SDL_Texture *,const SDL_Rect *,const SDL_Rect *);
int __wrap_SDL_RenderCopy(SDL_Renderer *r, SDL_Texture *t,const SDL_Rect *s,const SDL_Rect *d) {
    if(d&&d->w==246&&d->h==134)presence[frames]=1;
    return __real_SDL_RenderCopy(r,t,s,d);
}
