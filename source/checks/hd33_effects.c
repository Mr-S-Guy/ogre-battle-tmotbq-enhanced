// Measure effects only. Do not write samples.
#include <stdio.h>
#include <math.h>
#include "snes.h"
void __real_run_frame(void);
void __wrap_run_frame(void) {
 static int16_t pcm[32000];
 for(int i=1;i<128;i++){
    double sum=0;int hit=0,end=0,peak=0;
    int n=apu_render_effect(i,pcm,16000);
    for(int j=0;j<n*2;j++){
        int x=pcm[j];if(x<0)x=-x;
        sum+=x*x;
        if(x>10){hit++;end=j/2;}
        if(x>peak)peak=x;
    }
    printf("%02x %d %d %d %d %.2f\n",i,n,hit,end,peak,n?sqrt(sum/n/2):0);
 }
 __real_run_frame();
}
