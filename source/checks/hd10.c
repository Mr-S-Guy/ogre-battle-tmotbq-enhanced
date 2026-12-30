// HD10 display lifetime, takeover and camera tests, no game data required.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "hooks.h"
#include "game/orders.h"
#include "game/wram.h"

static HookFn finish, camera, enter;
static uint8_t objects[544], page[4096], snapshot[0x20000];
enum { SLOT = 83, START = 65505 };

static void word(int a, int v) {
    g_wram[a] = (uint8_t)v;
    g_wram[a+1] = (uint8_t)((uint16_t)v >> 8);
}

static void submit(int spent, int valid) {
    cpu.x = 0xffff;
    cpu.s = 0x1fed;
    word(cpu.s+1, START);
    word(0x51, START + spent);
    word(0x1660, 0xffff);
    word(0x20, 0);
    g_wram[0x19a6] = valid ? 4 : 0;
    word(0x18d7, 222*16);
    word(0x1901, 289*16);
    word(0x1515, 104);
    word(0x153f, 45);
    assert(finish()==1 && cpu.pc==0xae01);
    word(0x1901, 0x7fff); // ordinary native cleanup
}

static OrderFlag at(int age) {
    word(0x51, START+age);
    return order_flag_for_frame(objects);
}

int main(void) {
    hooks_install_all();
    finish=hook_find(HOOK_KEY(0,0xadf2,1,0));
    camera=hook_find(HOOK_KEY(0,0xb7c5,1,0));
    enter=hook_find(HOOK_KEY(5,0x8000,1,0));
    assert(finish && camera && enter);
    g_rptr[0x00b]=page;
    for(int i=0;i<4;i++) {
        page[0x8ab+2*i]=(uint8_t)(17+i);
        page[0x8ac+2*i]=9;
    }
    objects[4*SLOT]=1;
    objects[4*SLOT+1]=224;
    objects[4*SLOT+2]=19;
    objects[4*SLOT+3]=9;
    objects[512+SLOT/4]=1 << (2*(SLOT%4));

    cpu.x=0xffff;
    word(0x1660,4);
    assert(!finish());
    int spent[]={1,6,43,119,120,121};
    for(unsigned n=0;n<sizeof spent / sizeof *spent;n++) {
        int t=spent[n];
        submit(t,1);
        for(int a=t+1;a<=125;a++) {
            OrderFlag m=at(a);
            if(a>120) {assert(m.slot==-1);continue;}
            assert(m.slot==SLOT && m.x==104 && m.y==45);
            assert(m.tile==17+(((START+a-1)/4)%4));
            assert(at(a).tile==m.tile); // another draw without advancing time
        }
    }
    puts("PASS original 120-tick deadline, six route lengths, all animation phases, pause and 16-bit wrap.");
    submit(6,0); assert(at(7).slot==-1);
    submit(6,1); assert(at(7).slot==SLOT);
    objects[4*SLOT+1]=60; assert(at(8).slot==-1);
    objects[4*SLOT+1]=224; assert(at(9).slot==SLOT);
    word(0x1901,1234); assert(at(10).slot==-1);
    word(0x1901,0x7fff); assert(at(11).slot==-1);
    submit(6,1); enter(); assert(at(7).slot==-1);
    submit(6,1); order_flag_clear(); assert(at(7).slot==-1);
    puts("PASS failed orders, native flag priority, destination preview, stage entry and reset.");
    submit(6,1);
    word(0x14,192);
    word(0x16,45312);
    word(0x1a,-149);
    word(0x1c,119);
    word(0x1e,339);
    word(0x51,START+30);
    Cpu before=cpu;
    memcpy(snapshot,g_wram,sizeof snapshot);
    assert(!camera());
    OrderFlag m=order_flag_for_frame(objects);
    assert(m.slot==SLOT && m.x==104 && m.y==45);
    assert(!memcmp(snapshot,g_wram,sizeof snapshot) && !memcmp(&before,&cpu,sizeof cpu));
    m=at(31);assert(m.x==100 && m.y==45);
    puts("PASS camera projection, one-frame display handoff and no CPU or WRAM changes.");
}
