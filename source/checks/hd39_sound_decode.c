// Synthetic BRR boundary test. All shifts, filters and byte values,
// including a block whose payload wraps through the end of audio RAM.
#include <assert.h>
#include <stdio.h>
#include "audio/apu.c"
int main(void) {
    unsigned sum=2166136261u,n=0;
    for(int s=0;s<16;s++)for(int f=0;f<4;f++)for(int p=0;p<256;p++) {
        Voice v={.brr_addr=0xfffc};
        v.dec[13]=(int16_t)(p*59);
        v.dec[14]=(int16_t)(p*151);
        v.dec[15]=(int16_t)(p*811);
        aram[v.brr_addr]=(s<<4)|(f<<2);
        for(int x=0;x<8;x++)aram[(uint16_t)(v.brr_addr+x+1)]=(uint8_t)(p+17*x);
        brr_decode(&v);
        for(int x=0;x<16;x++){sum=(sum^(uint16_t)v.dec[x])*16777619u;n++;}
    }
    assert(n==262144 && sum==0x3dfd091du);
    printf("PASS %u synthetic BRR samples. Checksum %08x.\n",n,sum);
    return 0;
}
