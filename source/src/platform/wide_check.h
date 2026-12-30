// Optional real-installation check for HD40. Cold boot, no SRAM or mods,
// no file writes except the diagnostic log. See tools/stage_route.py,
// tests/run_unit_window_check.py and tests/run_stage6_city_check.py.
#pragma once
#include "wide.h"
#include "game/wram.h"
#include "game/orders.h"
extern uint8_t *ppu_oam(void);
#include "paths.h"
extern const char *ui_owner;
static int check_lock, check_x, check_y, check_drift, check_frames;
static void check_frame(void) {
    int16_t tmp[4096];
    g_joy[0]=0;
    run_frame();
    while(apu_take_samples(tmp,2048)>0) {}
    ui_end_frame();
    if (check_lock) {
        ++check_frames;
        if (ram16(0x7c) != check_x || ram16(0x7e) != check_y) ++check_drift;
    }
}
static void check_click(int x,int y) {
    ui_mouse_move(x,y);ui_mouse_click(x,y,UI_CLICK_LEFT);
}
static int check_wait(const char *owner,int frames) {
    for(int i=0;i<frames;i++){
        check_frame();
        if(!strcmp(ui_owner,owner)) return 1;
    }
    return 0;
}
static void check_snapshot(FILE *log,const char *message) {
    fprintf(log,"%s frame=%u owner=%s map_rows=%d camera=%u,%u unit0=%d,%d cursor=%u,%u target=%d,%d active=%d failed=%d dest=%u,%u route=%d\n",
        message,g_frame_count,ui_owner,wide_rows,ram16(0x7c),ram16(0x7e),
        (int16_t)ram16(0x14ed),(int16_t)ram16(0x1517),ram16(0x14e2),ram16(0x14e4),
        ui_target_x,ui_target_y,ui_target_on,ui_target_failed,
        ram16(0x1905),ram16(0x192d),ram8(0x19a6));
    fflush(log);
}
// Put a previously observed point in a new side strip by edge scrolling.
static int check_pan(int side,int mx,int my,int *x,int *y) {
    for(int i=0;i<260;i++){
        if(!ppu_map_to_screen(mx,my,*x,*y,x,y))return 0;
        if((side<0 && *x<=-22) || (side>0 && *x>=278)) {
            ui_mouse_move(128,110);
            for(int j=0;j<14;j++)check_frame();
            if(!ppu_map_to_screen(mx,my,*x,*y,x,y))return 0;
            return (*x>=-71 && *x<327 && (*x<0 || *x>=256) && (unsigned)*y<224);
        }
        ui_mouse_move(side<0?324:-68,110);
        check_frame();
    }
    return 0;
}
// A unit on a town can first open a two-icon choice before its
// command window. Use the real widget positions in both cases.
static int check_menu(FILE *log) {
    if (!check_wait("widget menu", 180)) return 0;
    int choice = 0;
    for (int frame = 0; frame < 180; ++frame) {
        check_frame();
        if (strcmp(ui_owner,"widget menu")) continue;
        int first = ram16(RAM_WIDGET_FIRST), end = ram16(RAM_WIDGET_END);
        if (first >= end || end > WIDGET_SLOTS) continue;
        int slot = -1;
        if (end-first == 2 && ram8(RAM_WIDGET_KIND+first) == 127) {
            if (choice) continue;
            choice = 1;
            slot = first;
        } else {
            for (int i=first; i<end; i++)
                if (ram8(RAM_WIDGET_KIND+i)==0 && ram8(RAM_WIDGET_Y+i)!=255) { slot=i; break; }
        }
        if (slot < 0) continue;
        int x=ram8(RAM_WIDGET_X+slot)+8, y=ram8(RAM_WIDGET_Y+slot)+10;
        int move = ram8(RAM_WIDGET_KIND+slot)==0;
        fprintf(log,"%s widget at %d,%d\n",move?"MOVE":"Unit in town",x,y);
        check_click(x,y);
        if (move) return 1;
    }
    return 0;
}
// Reopen the moving unit's MOVE submenu, choose the flag, then check
// that one side click returns to a usable map with the same order.
static int check_destination(FILE *log, int side) {
    int dx=ram16(0x1905), dy=ram16(0x192d);
    check_click((int16_t)ram16(0x14ed)+8,(int16_t)ram16(0x1517)+8);
    if (!check_menu(log)) return 0;
    for(int f=0;f<40;f++)check_frame();
    int icon=-1;
    int end=ram16(RAM_WIDGET_END);
    if(strcmp(ui_owner,"widget menu") || end>WIDGET_SLOTS)return 0;
    for(int i=ram16(RAM_WIDGET_FIRST);i<end;i++)
        if(ram8(RAM_WIDGET_KIND+i)==1 && ram8(RAM_WIDGET_Y+i)!=255)icon=i;
    if(icon<0)return 0;
    check_click(ram8(RAM_WIDGET_X+icon)+8,ram8(RAM_WIDGET_Y+icon)+10);
    for(int i=0;i<240;i++) {
        check_frame();
        if(ui_destination_active() && !ram8(RAM_MAP_BUSY))break;
    }
    for(int i=0;i<16;i++)check_frame();
    check_snapshot(log,"VIEW DESTINATION");
    if(!ui_destination_active() || ram8(RAM_MAP_BUSY) ||
       ram16(0x18d7)!=dx || ram16(0x1901)!=dy)return 0;
    int cx=ram16(0x7c), cy=ram16(0x7e);
    int edge=side<0?-71:326;
    ui_mouse_move(edge,100);
    ui_mouse_click(edge,100,side<0?UI_CLICK_LEFT:UI_CLICK_RIGHT);
    if(!check_wait("map cursor",90))return 0;
    for(int i=0;i<36;i++)check_frame();
    check_snapshot(log,side<0?"Left click returned":"Right click returned");
    if (!ui_map_active() || ui_destination_active() || ui_target_on || ui_target_failed ||
        ram16(0x1901)!=0x7fff || ram16(0x7c)!=cx || ram16(0x7e)!=cy ||
        ram16(0x1905)!=dx || ram16(0x192d)!=dy || !ram8(0x19a6))return 0;
    check_click((int16_t)ram16(0x14ed)+8,(int16_t)ram16(0x1517)+8);
    if(!check_wait("widget menu",150))return 0;
    check_snapshot(log,"Moving unit selected again");
    return 1;
}
static int check_run(FILE *log,int side){
    int intro=0, moved=0, boss_x=0, boss_y=0;
    for(int f=0;f<12180;f++){
        if(f==3400)check_click(90,127);
        if(f>=3500&&f<=4280&&(f-3500)%40==0)check_click(128,100);
        if(f==4400)check_click(52,92);
        if(f==4450)check_click(188,140);
        if(f==4560)check_click(60,191);
        if((f>=4900&&f<=9380&&(f-4900)%40==0) ||
           (f>=9800&&f<=10880&&(f-9800)%40==0))check_click(75,191);
        if(f==9500||f==9600||f==9700)check_click(100,50);
        if(f==11000){ui_mouse_move(128,100);ui_mouse_click(128,100,UI_CLICK_RIGHT);}
        if(f==11200){wide_capture=1;check_click(196,104);}
        check_frame();
        if (f>=11200 && wide_rows && !ui_map_active()) {
            if (!intro) {
                if (!wide_stage_hud) return 0;
                ui_change_margin(71);
                boss_x=ram16(0x7c);
                boss_y=ram16(0x7e);
                check_snapshot(log,"Battlefield before map control");
            }
            ++intro;
            if (ram16(0x7c)!=boss_x || ram16(0x7e)!=boss_y) moved=1;
        }
    }
    fprintf(log,"Opening battlefield frames before control %d, scripted pan %d\n",intro,moved);
    if (intro<150 || !moved) return 0;
    check_frame();
    check_snapshot(log,"Stage 0");
    if(!ui_map_active() || wide_rows<32)return 0;
    int x=131,y=116,ux,uy,dx,dy;
    if(!ppu_m7_to_map(x,y,&ux,&uy) || !check_pan(side,ux,uy,&x,&y))return 0;
    check_x=ram16(0x7c);
    check_y=ram16(0x7e);
    check_lock=1;
    fprintf(log,"Selecting at %d,%d\n",x,y);
    check_snapshot(log,"Unit at side");
    int start_x=ram16(0x14ed),start_y=ram16(0x1517);
    check_click(x,y);
    if(!check_menu(log))return 0;
    check_snapshot(log,"Unit commands");
    for(int i=0;i<360;i++){
        check_frame();
        if(ui_map_active() && wide_rows>=32)break;
        if(i%30==29 && (!strcmp(ui_owner,"map: terrain info box") ||
            !strncmp(ui_owner,"text window:",12) || !strncmp(ui_owner,"message window:",15))) check_click(105,60);
    }
    check_snapshot(log,"MOVE");
    if(!ui_map_active() || check_drift)return 0;
    // Stay in the very same camera pose. The route begins on the unit's
    // side of the screen and ends well outside the native cursor range.
    y=60;
    if (!ppu_m7_to_map(x,y,&dx,&dy) || (unsigned)x<256) return 0;
    fprintf(log,"Ordering at %d,%d, expected world position %d,%d\n",x,y,dx,dy);
    int prev_x=ram16(0x1905),prev_y=ram16(0x192d);
    if(ram8(0x19a6))return 0;
    check_click(x,y);
    for(int i=0;i<420;i++){
        check_frame();
        int ax=ram16(0x1905),ay=ram16(0x192d);
        if(!ram8(0x19a6) || !ax || ax==0x7fff || (ax==prev_x && ay==prev_y))continue;
        check_snapshot(log,"Route created");
        fprintf(log,"Accepted world position %d,%d\n",ax>>4,ay>>4);
        if(ax!=dx*16 || ay!=dy*16)return 0;
        int first_step=0;
        for(int j=1;j<=72;j++){
            check_frame();
            if(!first_step && (ram16(0x14ed)!=start_x || ram16(0x1517)!=start_y))
                first_step=i+1+j;
        }
        fprintf(log,"Frames from destination click to first visible unit movement %d\n",first_step);
        if(!first_step || first_step>=120)return 0;
        OrderFlag flag = order_flag_for_frame(ppu_oam());
        fprintf(log,"Moving with flag at %d,%d (slot %d) after 72 more frames\n",flag.x,flag.y,flag.slot);
        if (flag.slot<0 || abs(flag.x-x)>6 || abs(flag.y+14-y)>6 || ram16(0x1901)!=0x7fff) return 0;
        check_lock=0; // VIEW DESTINATION deliberately moves the camera.
        if (check_drift || ui_target_failed ||
            (ram16(0x14ed)==start_x && ram16(0x1517)==start_y)) return 0;
        return check_destination(log,side);
    }
    return 0;
}
int wide_check(int side) {
    char path[1300];
    paths_user_file(path,sizeof path,side<0?"hd40-left.log":"hd40-right.log");
    FILE *out=fopen(path,"w");
    if(!out)return 3;
    fprintf(out,"HD40 Stage 0, %s side. No save data loaded.\n",side<0?"left":"right");
    fflush(out);
    int ok=check_run(out,side);
    fprintf(out,"Selection and order frames %d, frames with camera movement %d\n",check_frames,check_drift);
    check_snapshot(out,ok?"PASS":"INCONCLUSIVE");
    fclose(out);
    return ok?0:2;
}
