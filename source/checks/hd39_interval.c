// Exercise the actual SDL output callback with synthetic counters. These are
// sample counts measured around the short display interval in case 156.
// Supply other intervals as a list of frame counts, one per tick, if desired.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "platform/audio_output.h"
static int16_t block[2*2048],heard[1024];
int main(int argc,char **argv) {
    int measured[]={177,532,533,1314,0,283,533,532,533};
    int n=argc>1?argc-1:9;
    assert(SDL_Init(SDL_INIT_AUDIO)==0);
    SDL_AudioSpec spec={.freq=32000,.format=AUDIO_S16SYS,.channels=2,.samples=512},got;
    output_init(&spec,1);
    SDL_AudioDeviceID device=SDL_OpenAudioDevice(NULL,0,&spec,&got,0);
    assert(device && spec.callback && got.samples==512);
    int pulls=0,min=99999,checks=0;
    for(int phase=0;phase<512;phase++) {
        output_clear(device);
        int next=1,last=1;
        double timer=phase;
        for(int i=-1;i<n;i++) {
            int count=i<0?2048:argc>1?atoi(argv[i+1]):measured[i];
            assert(count>=0 && count<=2048);
            for(int j=0;j<count;j++,next++){block[j*2]=next;block[j*2+1]=-next;}
            if(count)assert(output_queue(device,block,count*4)==0);
            if(i<0)continue;
            // Assume a whole display tick even for the opening 3x substep.
            // No queue correction or reserve audio is used.
            timer+=32000./60.0988;
            while(timer>=512) {
                spec.callback(NULL,(Uint8*)heard,sizeof heard);
                for(int k=0;k<512;k++,last++)assert(heard[2*k]==last && heard[2*k+1]==-last);
                pulls++;timer-=512;
            }
            int depth=output_depth(device)/4;
            if(depth<min)min=depth;
            assert(depth==next-last);checks++;
        }
    }
    OutputStats stats=output_stats(device);
    assert(!stats.underruns && !stats.missing && !stats.assisted && min>0);
    printf("PASS 512 device phases, %d callback reads, %d depth checks, minimum %d stereo frames buffered, 0 missing or out of order. No reserve.\n",pulls,checks,min);
    SDL_CloseAudioDevice(device);SDL_Quit();return 0;
}
