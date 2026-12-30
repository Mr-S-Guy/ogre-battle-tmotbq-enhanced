// The callback only copies ready PCM. No emulation, events or allocation.
// The producer holds SDL's device lock only for short memory operations.
#include "audio_output.h"
#include <string.h>

enum { CAPACITY=16384, JOIN=32 };
static struct {
    int enabled;
    int16_t queue[2*CAPACITY], spare[2*OUTPUT_SPARE];
    int head, size, length, used;
    OutputStats stats;
} audio;

static void SDLCALL read_audio(void *opaque,Uint8 *out,int bytes) {
    (void)opaque;
    int need=bytes/4;
    while(need && audio.size) {
        int n=CAPACITY-audio.head;
        if(n>audio.size)n=audio.size;
        if(n>need)n=need;
        memcpy(out,audio.queue+2*audio.head,4*n);
        out+=4*n; need-=n;
        audio.size-=n; audio.head=(audio.head+n)%CAPACITY;
    }
    if(need && audio.length>audio.used) {
        int n=audio.length-audio.used;
        if(n>need)n=need;
        memcpy(out,audio.spare+2*audio.used,4*n);
        out+=4*n; need-=n; audio.used+=n;
        audio.stats.assisted++;audio.stats.continued+=n;
    }
    if(need) {
        memset(out,0,4*need);
        audio.stats.underruns++;audio.stats.missing+=need;
    }
}

void output_init(SDL_AudioSpec *spec,int hd) {
    memset(&audio,0,sizeof audio);
    audio.enabled=hd;
    if(hd)spec->callback=read_audio;
}

void output_clear(SDL_AudioDeviceID d) {
    if(!audio.enabled) { SDL_ClearQueuedAudio(d); return; }
    SDL_LockAudioDevice(d);
    audio.head=audio.size=audio.used=audio.length=0;
    SDL_UnlockAudioDevice(d);
}

Uint32 output_depth(SDL_AudioDeviceID d) {
    if(!audio.enabled)return SDL_GetQueuedAudioSize(d);
    SDL_LockAudioDevice(d);
    int n=audio.size;
    SDL_UnlockAudioDevice(d);
    return 4*n;
}

// The next host write may start a new sound. Only suppress a sample
// already heard, and only on an exact stereo match. Keep any new sound
// and make a 1 ms transition from the continuation at the first change.
int output_queue(SDL_AudioDeviceID d,const void *data,Uint32 bytes) {
    if(!audio.enabled)return SDL_QueueAudio(d,data,bytes);
    if(bytes%4 || bytes>4*(OUTPUT_SPARE+CAPACITY) || (!data && bytes))return -1;
    const int16_t *src=data;
    int n=bytes/4;
    SDL_LockAudioDevice(d);
    int same=0;
    while(same<audio.used && same<n &&
          src[2*same]==audio.spare[2*same] && src[2*same+1]==audio.spare[2*same+1])same++;
    // An extended menu block can start with a long already-heard
    // prefix. Check only what will actually be stored in the ring.
    if(n-same>CAPACITY-audio.size) { SDL_UnlockAudioDevice(d); return -1; }
    audio.stats.reconciled+=same;
    int join=0;
    if(same<n && same<audio.used) {
        join=audio.length-audio.used;
        if(join>JOIN)join=JOIN;
        if(join>n-same)join=n-same;
        audio.stats.joins++;
    }
    int tail=(audio.head+audio.size)%CAPACITY;
    for(int i=same;i<n;i++) {
        int j=i-same;
        for(int c=0;c<2;c++) {
            int v=src[2*i+c];
            if(j<join)v=(v*(j+1)+audio.spare[2*(audio.used+j)+c]*(join-j-1))/join;
            audio.queue[2*tail+c]=(int16_t)v;
        }
        tail=(tail+1)%CAPACITY;
    }
    audio.size+=n-same;
    if(n && n<audio.length && !memcmp(audio.spare,src,4*n)) {
        audio.length-=n;
        audio.used-=same;
        memmove(audio.spare,audio.spare+2*n,4*audio.length);
    } else if(n) audio.length=audio.used=0;
    SDL_UnlockAudioDevice(d);
    return 0;
}

// How far the emulated driver is ahead of the last sample heard.
// A negative balance means playback used part of the continuation.
int output_balance(SDL_AudioDeviceID d) {
    SDL_LockAudioDevice(d);
    int n=audio.size-audio.used;
    SDL_UnlockAudioDevice(d);
    return n;
}

// The emulation thread is the only writer. Device pulls can grow used,
// but never replace an existing prefix between this check and the write.
int output_heard_prefix(SDL_AudioDeviceID d,const int16_t *pcm,int offset,int frames) {
    if(offset<0 || frames<0 || offset>OUTPUT_SPARE-frames)return 0;
    SDL_LockAudioDevice(d);
    int same=offset+frames<=audio.used && !memcmp(audio.spare+2*offset,pcm,4*frames);
    SDL_UnlockAudioDevice(d);
    return same;
}

int output_needs_reserve(SDL_AudioDeviceID d,int target) {
    SDL_LockAudioDevice(d);
    // During a run of late frames the device can already have played
    // part of this prediction. Only its unread suffix can cover a stall.
    // Refresh earlier when the normal queue is low enough that even
    // both buffers together cover fewer than six 16 ms device pulls.
    int remaining=audio.length-audio.used;
    int yes=remaining<target/2 || audio.size+remaining<6*512;
    SDL_UnlockAudioDevice(d);
    return yes;
}

void output_reserve(SDL_AudioDeviceID d,const int16_t *pcm,int n) {
    if(n<=0 || n>OUTPUT_SPARE)return;
    SDL_LockAudioDevice(d);
    // A device pull may have used a prefix while the producer worked.
    // Retain that position only if the continuation agrees to the sample.
    if(n>audio.used && (!audio.used || !memcmp(audio.spare,pcm,4*audio.used))) {
        memcpy(audio.spare,pcm,4*n);
        audio.length=n;
    }
    SDL_UnlockAudioDevice(d);
}

OutputStats output_stats(SDL_AudioDeviceID d) {
    SDL_LockAudioDevice(d);
    OutputStats s=audio.stats;
    SDL_UnlockAudioDevice(d);
    return s;
}
