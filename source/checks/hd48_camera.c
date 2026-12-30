// Compare requested camera motion with actual field scroll and pointer RAM.
// Click inside both live margins using a projection from the displayed frame.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/gamepad.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "core/snes.h"
#include "core/wide.h"
#include "game/wram.h"
#include "game/guide_page.h"
#include "game/names.h"

extern void run_frame(void);
static int map, trial, step, rate, tick_count, drawn, switches;
static int pans, changed, drift, direct, clicks, accepted, denied, samples, left, right;
static int tx,ty;
#define CAMX (int16_t)ram16(0x7c)
#define CAMY (int16_t)ram16(0x7e)
#define CHECK(c) do { if(!(c)) {fprintf(stderr,"FAIL stage %02d trial %d step %d line %d %s, %dx, cam %d,%d cursor %d,%d guide %d busy %d width %d aim %d,%d status %d/%d requested %d,%d\n",map,trial,step,__LINE__,#c,rate,CAMX,CAMY,ram16(RAM_MAPCUR_X),ram16(RAM_MAPCUR_Y),guide_page(-1)&255,ram8(RAM_MAP_BUSY),ui_margin,ui_target_x,ui_target_y,ui_target_on,ui_target_failed,tx,ty);exit(1);} } while(0)

static void update(int x,int y,int speed,int draw) {
    int16_t pcm[4096];
    apu_playback(speed,100,100);
    for(int s=0;s<speed;s++) {
        ui_begin_tick(s,speed);
        ui_pan_x=x;ui_pan_y=y;g_joy[0]=0;
        g_ppu_skip_render=!draw || s+1<speed;
        run_frame();ui_end_frame();CHECK(!cpu.stp);
        tick_count++;
    }
    while(apu_take_samples(pcm,2048)){}
    if(draw) {CHECK(wide_rows==224 && wide_stage_hud);drawn++;}
}
static void restore(int margin) {
    char fn[1536];snprintf(fn,sizeof fn,"%s/field_%02d.state",getenv("STAGES"),map);
    CHECK(state_load(fn));names_start(NULL);ui_map_reset();ui_pointer_cancel();
    ui_begin_targets("map cursor");ui_change_margin(margin);
    rate=1+(trial+map)%4;tx=ty=0;
    for(step=0;step<6;step++) update(0,0,1,step==5);
    CHECK(ui_map_active() && ram8(0x15fc)==map && !ram8(RAM_MAP_BUSY));
}
static void project(int x,int y) {
    int mx,my,sx,sy;
    CHECK(ppu_m7_to_map(x,y,&mx,&my));
    CHECK(ppu_map_to_screen(mx,my,x,y,&sx,&sy) && sx==x && sy==y);
    samples++;
}
static void pan(void) {
    const int dir[][2]={{1,0},{0,1},{-1,0},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    const int levels[]={3550,8192,8193,9500,12300,17111,22200,26113,30100,32767,-1};
    const int widths[]={0,21,71,128};
    int d=trial%8,mag=levels[trial/8];
    restore(widths[(map+trial/8+d)%4]);
    GamePad pad={0};
    if(mag==-1) {
        // Apply the request normally produced by held WASD.
        tx=dir[d][0]*UI_PAN_FULL;ty=dir[d][1]*UI_PAN_FULL;direct++;
    } else {
        pad_camera(&pad,SDL_CONTROLLER_AXIS_RIGHTX,dir[d][0]*mag);
        pad_camera(&pad,SDL_CONTROLLER_AXIS_RIGHTY,dir[d][1]*mag);
        tx=pad.camera[0];ty=pad.camera[1];
        if(!tx&&!ty) drift++;
    }
    int cx=ram16(RAM_MAPCUR_X),cy=ram16(RAM_MAPCUR_Y);
    int originx=CAMX,originy=CAMY;
    for(step=0;step<10;step++) {
        if(step==3 && ((trial+map)%3==0)) {
            ui_change_margin(ui_margin?0:71);
            switches++;
        }
        int vx=step<7?tx:0,vy=step<7?ty:0,x=CAMX,y=CAMY;
        update(vx,vy,rate,1);
        int dx=CAMX-x,dy=CAMY-y;
        CHECK(abs(dx)<=6 && abs(dy)<=6);
        CHECK(vx?dx*vx>=0:!dx);
        CHECK(vy?dy*vy>=0:!dy);
        CHECK(ram16(RAM_MAPCUR_X)==cx && ram16(RAM_MAPCUR_Y)==cy);
        if(step==0 || step==4 || step==9) {
            int row=(map*23+trial*11+step*37)%224;
            project(-ui_margin,row);project(255+ui_margin,223-row);
        }
    }
    if(CAMX!=originx||CAMY!=originy) changed++;
    pans++;
}
static void edge(void) {
    int i=trial-88;
    int margin=(int[]){1,8,21,32,55,71,95,128}[(map+i/2)%8];
    restore(margin);
    int x=i%2?255+margin:-margin;
    if(i>=32) x+=(i%2?-1:1)*((map*5+i*7)%margin);
    int y=(i*71+map*33)%224;
    tx=x;ty=y;
    project(x,y);
    int mx,my; CHECK(ppu_m7_to_map(x,y,&mx,&my));
    int valid=(unsigned)mx<8*ram16(0x14d3) && (unsigned)my<8*ram16(0x14d5);
    int cx=CAMX,cy=CAMY,seen=0,rejected=0;
    ui_mouse_move(x,y);ui_mouse_click(x,y,UI_CLICK_LEFT);
    for(step=0;step<8;step++) {
        update(0,0,rate,1);
        CHECK(CAMX==cx && CAMY==cy);
        if(ui_target_on) {
            CHECK(abs(x-ui_target_x)<=1 && abs(y-ui_target_y)<=1);
            seen=1;
        }
        if(ui_target_failed)rejected=1;
        if((seen&&!ui_target_on)||rejected)break;
    }
    CHECK(valid ? seen && !rejected : rejected);
    if(valid) accepted++; else denied++;
    if(x<0) left++;else right++;
    clicks++;
}

int __wrap_headless_run(const Options *o) {
    CHECK(o->no_sram && o->no_mods && getenv("STAGES"));
    wide_capture=1;setbuf(stdout,NULL);
    for(map=0;map<29;map++) {
        int prev=changed;
        for(trial=0;trial<176;trial++) {
            if(trial<88)pan();else edge();
        }
        CHECK(changed>prev);
        printf("Field %02d 88 camera requests (%d with travel), 88 edge clicks.\n",map,changed-prev);
    }
    CHECK(pans==2552 && clicks==2552 && changed && denied && accepted && left==right);
    printf("PASS %d camera cases across all 29 stage checkpoints at 1x through 4x. %d ticks, %d rendered, %d width changes.\n",pans+clicks,tick_count,drawn,switches);
    printf("PASS %d pan trials including %d WASD requests and %d dead zone controls. %d moved. No sword motion, reversal or movement after release.\n",pans,direct,drift,changed);
    printf("PASS %d projection round trips. Margin clicks left %d right %d. %d playable targets and %d off-map rejections, zero camera movement.\n",samples,left,right,accepted,denied);
    return 0;
}
