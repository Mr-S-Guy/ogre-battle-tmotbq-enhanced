#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "core/snes.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "ui/ui.h"
void run_frame(void);
static void tick(const char *file,int warm,int margin) {
    assert(state_load(file));names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");ui_change_margin(margin);
    int16_t pcm[4096];
    for(int i=0;i<warm;i++){
        ui_begin_tick(0,1);g_ppu_skip_render=0;g_joy[0]=0;run_frame();ui_end_frame();
        while(apu_take_samples(pcm,2048)){}
    }
}
static unsigned char a[400000],b[400000];
static uint32_t center[224*256],sides[224*256];
static int delta(const uint32_t *x,const uint32_t *y,int m) {
    int count=0;
    for(int j=0;j<224;j++)for(int i=0;i<256;i++)if((i<m || i>=256-m)&&x[256*j+i]!=y[256*j+i])count++;
    return count;
}
int __wrap_headless_run(const Options *o) {
    wide_capture=1;
    char file[1024],lab[64];int warm;
    int failures=0,cases=0;
    while(scanf("%1023s %63s %d",file,lab,&warm)==3){
        for (int p=0;p<3;p++) {
            int src=p==0?0:71,dst=p==0?71:p==1?0:12;
            tick(file,warm,dst);
            memcpy(center,g_framebuf,sizeof center);memcpy(sides,wide_pixels,sizeof sides);
            tick(file,warm,src);
            StateIO sa={a,0,sizeof a,1,0};ppu_state(&sa);assert(!sa.err);
            ui_change_margin(dst);wide_repaint_map();
            StateIO sb={b,0,sizeof b,1,0};ppu_state(&sb);assert(!sb.err);
            int status=sa.pos==sb.pos&&!memcmp(a,b,sa.pos);
            int dc=delta(center,wide_center(),128),ds=delta(sides,wide_pixels[0],dst);
            printf("%s %d %d %d %d %d %d %d %d %d\n",lab,warm,src,dst,ui_world_active,wide_stage_hud,wide_rows,status,dc,ds);
            failures+=!status||dc||ds;cases++;
        }
        fflush(stdout);
    }
    fprintf(stderr,"%d cases %d failures\n",cases,failures);
    return failures!=0;
}
