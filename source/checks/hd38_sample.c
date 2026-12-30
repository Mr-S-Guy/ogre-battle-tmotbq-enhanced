// Offline runner for the longer input checks. Run all CPU and audio ticks.
// Draw every requested screenshot, save state, final frame and every 90th
// frame. Image-driven automation and strict hash checks draw every frame.
#include "platform/platform.h"
#include "core/snes.h"
static const Options *options;
static int frame;
extern void __real_run_frame(void);
extern int __real_headless_run(const Options *);
int __wrap_headless_run(const Options *o) {
    frame=0;options=o;
    return __real_headless_run(o);
}
void __wrap_run_frame(void) {
    const Options *o=options;
    if(o) {
        int draw=o->auto_dismiss || o->do_hash || frame%90==0 || frame+1>=o->frames ||
                 frame==o->trace_frame || frame==o->oam_frame;
        for(int i=0;i<o->nshots;i++)draw |= o->shots[i].f==(uint32_t)frame;
        for(int i=0;i<o->nss;i++) draw |= o->sstates[i].f==(uint32_t)frame;
        for(int i=0;i<o->nhw;i++) draw |= o->hwdumps[i].f==(uint32_t)frame;
        g_ppu_skip_render=!draw;
        frame++;
    }
    __real_run_frame();
}
