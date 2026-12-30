// Observe the native shop graphics queue. Compiled by hd40_shop.sh only.
// Redirect data accesses to the mirrored first page through the test
// wrappers. Keep page speed, open bus, fetches and the actual data.
// The corresponding control runs bypass these wrappers on every page.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "game/guide_page.h"
#include "res/crc32.h"

extern uint8_t *ppu_vram(void);
extern void __real_run_frame(void);
extern uint8_t __real_mmio_read(uint32_t a);
extern void __real_mmio_write(uint32_t a,uint8_t v);
enum { FIRST=0xf99, NINTH=0xfd9, AFTER=0xfe1, END=1350 };
static const int differences[]={0xfd9,0xfda,0xfdb,0xfde,0xfdf};
static int frame, enabled, alternate;
static uint8_t mirrored[4096], change[5];
static FILE *accesses,*samples;
static void log_access(uint32_t a,int write,uint8_t v){
    unsigned addr=a&4095;
    if(addr>=FIRST && addr<AFTER)
        fprintf(accesses,"%d %d %u %u %u %u\n",frame,write,addr,v,cpu.pb,cpu.pc);
}
uint8_t __wrap_mmio_read(uint32_t a){
    if(!mirrored[a>>12])return __real_mmio_read(a);
    uint8_t v=g_wram[a&4095];
    log_access(a,0,v);
    return g_mdr=v;
}
void __wrap_mmio_write(uint32_t a,uint8_t v){
    if(!mirrored[a>>12]){ __real_mmio_write(a,v);return; }
    log_access(a,1,v);
    g_wram[a&4095]=v;
}
static void init(void){
    const char *prefix=getenv("SHOP_PROBE"),*file=getenv("SHOP_ALTERNATE");
    if(!prefix)return;
    enabled=1;
    char name[4096];
    snprintf(name,sizeof name,"%s.frames",prefix);
    samples=fopen(name,"w");assert(samples);
    if(file){
        FILE *f=fopen(file,"rb");
        assert(f && fread(change,1,sizeof change,f)==sizeof change && fgetc(f)==EOF);
        assert(!fclose(f));
        alternate=1;
        return;
    }
    snprintf(name,sizeof name,"%s.access",prefix);
    accesses=fopen(name,"w");assert(accesses);
    for(int k=0;k<4096;k++) if(g_wptr[k]==g_wram && g_rptr[k]==g_wram){
        mirrored[k]=1;
        g_wptr[k]=g_rptr[k]=NULL;
    }
}
static void sample(void){
    uint8_t *w=g_wram;
    int money=w[0x1578]+(w[0x1579]<<8)+(w[0x157a]<<16);
    // Two full-WRAM signatures. Only the five experimentally swapped
    // bytes are normalized in the second one, without changing memory.
    uint32_t full=crc32_buf(w,sizeof g_wram),rest=crc32_buf(w,NINTH);
    rest=crc32_update(rest,w+0xfdc,2);
    rest=crc32_update(rest,w+0xfe0,sizeof g_wram-0xfe0);
    fprintf(samples,"%d %d %d %llu %08x %08x %08x %08x %08x %08x %08x %08x ",
            frame,money,guide_page(-1)&GUIDE_PAGE_MASK,(unsigned long long)g_cyc,
            crc32_buf(g_framebuf,256*224*sizeof *g_framebuf),crc32_buf(ppu_vram(),65536),
            crc32_buf(g_sram,sizeof g_sram),crc32_buf(w+0x157e,126),
            crc32_buf(w+0x800,0x790),crc32_buf(w+0x18af,84),rest,full);
    for(int i=0;i<5;i++)fprintf(samples,"%02x",w[differences[i]]);
    fputc('\n',samples);
}
void __wrap_run_frame(void){
    if(!frame)init();
    __real_run_frame();
    if(enabled){
        sample();
        if(frame==END){
            char fn[4096];snprintf(fn,sizeof fn,"%s.dump",getenv("SHOP_PROBE"));
            FILE *f=fopen(fn,"wb");assert(f);
            assert(fwrite(g_wram,1,sizeof g_wram,f)==sizeof g_wram);assert(!fclose(f));
        }
        if(frame==END && alternate) {
            // Causal test after the complete historical transaction.
            // Copy only the different bytes from the other input path.
            for(int i=0;i<5;i++){
                assert(g_wram[differences[i]]!=change[i]);
                g_wram[differences[i]]=change[i];
            }
        }
    }
    frame++;
}
