// Linux headless regression probe for hd40_enemy.py. Clone the live process
// before the two inputs diverge. This preserves CPU and device state, motion
// history, pending clicks and the UI caches omitted from a save state.
#include <unistd.h>
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "hooks.h"
#include "ui/ui.h"
#include "game/guide_page.h"

typedef struct {
    uint64_t cancel_at;
    uint32_t cancel, map_read, widget, page, tick, index;
    uint32_t xy, cost, collisions, wrong;
    uint8_t positions[84], sprites[84]; // captured at the native command read
    uint8_t wram[sizeof g_wram], sram[sizeof g_sram];
    uint32_t pixels[256*224];
} Sample;
static Sample *s;
static int offset, button;

HookFn __real_hook_find(uint32_t key);
HookFn __wrap_hook_find(uint32_t key) {
    if (s) {
        switch (key & 0xffffff) {
        case 0x02ed7e:  // widget_menu.c MENU_CANCEL
        case 0x02ec7a:  // prompts.c enemy status card: close
            if (s->cancel) abort();
            s->cancel=key & 0xffffff;
            s->cancel_at=g_cyc;
            break;
        case 0x00af87: // world_map.c READ_COMMAND
            if (s->map_read++) abort();
            memcpy(s->positions,g_wram+0x18af,sizeof s->positions);
            memcpy(s->sprites,g_wram+0x14ed,sizeof s->sprites);
            break;
        case 0x02ed39: ++s->widget; break; // widget_menu.c MENU_POLL
        }
    }
    return __real_hook_find(key);
}

// Independent multiplication oracle: capture the bytes actually written
// to the hardware, not the direct-page operands used by the repair. Track
// the device's shared product and division remainder through interruptions.
static int a, b, device, arg[2], factor[2], ready[2];
static int operation(void) {
    if (cpu.pb || cpu.d || cpu.s>0x1ffd) return -1;
    if (cpu.pc>=0xd4e7 && cpu.pc<=0xd4f8) return 1; // terrain cost
    if (cpu.pc>=0x8d74 && cpu.pc<=0x8d8a) {
        int ret=g_wram[cpu.s+1] | g_wram[cpu.s+2]<<8;
        if (ret==0xc7d6 || ret==0xc7e9) return 0; // X/Y components
    }
    return -1;
}
void __real_mmio_write(uint32_t addr, uint8_t value);
void __wrap_mmio_write(uint32_t addr, uint8_t value) {
    if ((addr&0xffff)>=0x4202 && (addr&0xffff)<=0x4206) {
        int id=operation();
        switch (addr&0xffff) {
        case 0x4202:
            a=value;
            if (id>=0) {arg[id]=value;ready[id]=1;}
            break;
        case 0x4203:
            device=a*value;
            if (id>=0 && ready[id]==1) {factor[id]=value;ready[id]=2;}
            break;
        case 0x4204: b=(b&0xff00)|value; break;
        case 0x4205: b=(b&0xff)|(value<<8); break;
        case 0x4206: device=value ? b%value : b; break;
        }
    }
    __real_mmio_write(addr,value);
}
uint8_t __real_mmio_read(uint32_t addr);
uint8_t __wrap_mmio_read(uint32_t addr) {
    static int low;
    uint8_t v=__real_mmio_read(addr);
    if (s && (addr&0xfffe)==0x4216) {
        int id=operation();
        if (id>=0) {
            if (ready[id]!=2) abort();
            int product=arg[id]*factor[id];
            int hi=addr&1;
            if (v!=((product>>(8*hi))&255)) ++s->wrong;
            if (!hi) low=v;
            else {
                if (id) ++s->cost; else ++s->xy;
                if (device!=product) {
                    ++s->collisions;
                    fprintf(stderr,"COLLISION %s t%+d %s %02X * %02X = %04X, shared register %04X, game read %04X\n",
                            button?"B":"right-click",offset,id?"terrain":"movement",
                            arg[id],factor[id],product,device,low|(v<<8));
                }
                ready[id]=0;
            }
        }
    }
    return v;
}

void __real_run_frame(void);
void __wrap_run_frame(void) {
    static int f, t, x, y, n;
    static Sample *records;
    if (!f) {
        const char *cfg=getenv("ENEMY_TRACE");
        if (!cfg) { __real_run_frame(); return; }
        int fd;
        struct stat st;
        if (sscanf(cfg,"%d %d %d %d %d",&fd,&t,&x,&y,&n)!=5 || n<42 || t<2) abort();
        size_t bytes=2*n*sizeof *records;
        if (fstat(fd,&st) || (size_t)st.st_size!=bytes) abort();
        records=mmap(NULL,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if (records==MAP_FAILED) abort();
    }
    const int i=f++ - t + 2;
    if (i<0) { __real_run_frame(); return; }
    if (!i) {
        // Keep the pointer stationary on either branch. A new mouse
        // movement at cancel time could also move the map cursor.
        ui_mouse_move(x,y);
        // Single-threaded, no SDL audio thread or save persistence. Run
        // the two branches sequentially so they never compete for CPU.
        pid_t pid=fork();
        if (pid<0) abort();
        if (pid>0) {
            int status;
            if (waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status)) abort();
        } else button=1;
    }
    if (i>=n || g_joy[0]) abort();
    if (button && i>=1 && i<=3) g_joy[0]=0x8000; // script t-1 through t+1, inclusive
    if (!button && i==2) ui_mouse_click(x,y,UI_CLICK_RIGHT);
    s=records+button*n+i;
    offset=i-2;
    __real_run_frame();
    if (cpu.stp) abort();
    s->page=guide_live & GUIDE_PAGE_MASK;
    s->tick=g_frame_count;
    s->index=f;
    memcpy(s->wram,g_wram,sizeof s->wram);
    memcpy(s->sram,g_sram,sizeof s->sram);
    memcpy(s->pixels,g_framebuf,sizeof s->pixels);
    s=NULL;
    if (button && i==n-1) _exit(0);
}
