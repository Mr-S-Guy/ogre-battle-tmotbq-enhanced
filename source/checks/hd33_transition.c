#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include "res/png.h"
void __real_run_frame(void);
// Headless frontend probe. Keep the batch size and sound-clock changes
// paired just as they are in frontend.c. Never write settings to disk.
extern const char *ui_owner;
void __wrap_run_frame(void) {
    static int n,last=-1,screen=-1,batch,left,saw,back,field;
    static PauseMenu m;
    static uint8_t options[5];
    if(!n) {
        pm_init(&m);
        memcpy(options,g_wram+0x1659,5);
        m.values[2]=atoi(getenv("MAP"));
        m.values[3]=atoi(getenv("FIGHT"));
        m.open=1;
    }
    int s=pm_scene(),view=ppu_speed_surface();
    if(!left){
        batch=s?m.values[s+1]:1;
        left=batch;
        apu_playback(batch,100,100);
    }
    if (s!=last || view!=screen){
        fprintf(stderr,"%d %02x/%02x/%02x scene %d surface %d rate %d\n",n,
                g_wram[0xca],g_wram[0xcb],g_wram[0xcc],s,view,s?m.values[s+1]:1);
        if(s) {
            int a=m.values[2],b=m.values[3];
            pm_page(&m,PM_SPEED);
            assert(m.row==s-1);
            pm_rate(&m,0);
            assert(m.values[s+1]==(s==1?a:b)%4+1);
            assert(m.values[4-s]==(s==1?b:a));
            pm_rate(&m,s==1?a:b);
            assert(!memcmp(options,g_wram+0x1659,5));
        }
        last=s;screen=view;
    }
    if(view==2 && s==2 && g_wram[0xca]==7 && g_wram[0xcb]==4)saw=1;
    if(saw && view==1 && s==1)back=1;
    if(back && ui_owner && strstr(ui_owner,"map cursor"))field++;
    ui_begin_tick(batch-left,batch);
    g_ppu_skip_render=--left>0;
    __real_run_frame();
    n++;
    if(n==atoi(getenv("N"))) {
        fprintf(stderr,"fight %d map %d cursor frames %d\n",saw,back,field);
        assert(saw && back && (field || getenv("STAGE_CLEAR")));
        assert(!memcmp(options,g_wram+0x1659,5));
        assert(m.values[2]==atoi(getenv("MAP")) && m.values[3]==atoi(getenv("FIGHT")));
        printf("PASS map %dx combat %dx, independent hotkeys, fight and map return, original Options preserved\n",m.values[2],m.values[3]);
    }
}
