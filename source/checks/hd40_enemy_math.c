// Synthetic register collisions in a dedicated process. Use the same
// byte writes/reads as the game but never advance the CPU or run a map.
#include <stdio.h>
#include <stdlib.h>
#include "snes.h"
#include "platform/platform.h"

static unsigned checks, controls;
static void expect(unsigned value, int control) {
    unsigned actual=mmio_read(0x4216);
    actual|=(unsigned)mmio_read(0x4217)<<8;
    if (actual!=value) {
        fprintf(stderr,"Mismatch PC=%02x:%04x d=%04x s=%04x actual=%04x expected=%04x\n",
                cpu.pb,cpu.pc,cpu.d,cpu.s,actual,value);
        abort();
    }
    if (control) ++controls; else ++checks;
}

static void collision(unsigned x, unsigned y, unsigned pc, unsigned ret, int kind) {
    cpu.d=0; cpu.pb=0; cpu.fm=0; cpu.s=0x1ffb; cpu.pc=pc;
    g_wram[0]=x; g_wram[2]=y; g_wram[4]=x;
    g_wram[cpu.s+1]=ret; g_wram[cpu.s+2]=ret>>8;
    mmio_write(0x4202,x);
    if (kind==0) mmio_write(0x4202,0x1b); // first factor overwritten
    mmio_write(0x4203,y);
    if (kind==1) { // product overwritten
        mmio_write(0x4202,0x1a); mmio_write(0x4203,0x2f);
    }
    if (kind==2) { // remainder in the shared register
        mmio_write(0x4204,0x00); mmio_write(0x4205,0x80); mmio_write(0x4206,0x34);
    }
    // Kind 3 is an ordinary read without a collision.
    unsigned raw=kind==0 ? 0x1b*y : kind==1 ? 0x1a*0x2f : kind==2 ? 0x8000%0x34 : x*y;
    expect(x*y,0);

    // Reads for unrelated code must still see the hardware register.
    cpu.pb=1; expect(raw,1); cpu.pb=0;
    cpu.pc=0x8500; expect(raw,1); cpu.pc=pc;
    cpu.fm=1; expect(raw,1); cpu.fm=0;
    cpu.d=16; expect(raw,1); cpu.d=0;
    if (pc==0x8d8a) { g_wram[cpu.s+2]=0; expect(raw,1); }
    cpu.s=0x1ffe; expect(raw,1);
}

int __wrap_headless_run(const Options *o) {
    (void)o;
    uint64_t before=g_cyc;
    for (unsigned i=0; i<256; i++)
        for (int kind=0; kind<4; kind++) {
            for (unsigned j=0; j<256; j++) {
                collision(i,j,0x8d8a,0xc7d6,kind);
                collision(i,j,0x8d8a,0xc7e9,kind);
            }
            collision(i,40,0xd4f8,0xd3bb,kind);
            collision(i,40,0xd4f8,0xd42b,kind);
        }
    if (g_cyc!=before) abort();
    printf("%u product checks and %u negative controls passed. No added emulated cycles.\n",checks,controls);
    return 0;
}
