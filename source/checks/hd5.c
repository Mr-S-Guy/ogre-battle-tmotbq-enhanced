// HD5 synthetic checks. Drive the port's actual PPU, UI and game hooks.
// Any request to move the camera in response to a click is a test failure.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "snes.h"
#include "hooks.h"
#include "wide.h"
#include "game/wram.h"
#include "ui/ui.h"
extern uint8_t *ppu_vram(void), *ppu_oam(void);
extern uint16_t *ppu_cgram(void);
static void word(int r,int v) {ppu_write(r,v&255);ppu_write(r,v>>8);}
static void ramword(int r,int v) {g_wram[r]=v;g_wram[r+1]=v>>8;}
static HookFn move,edge,read_cmd,project,rect,town,sprite;
static void camera(int x,int y) {
    word(13,x);word(14,y);
    for(int i=1;i<=224;i++) ppu_render_line(i);
}
static void scene(void) {
    ppu_reset();ppu_write(0,15);ppu_write(5,7);ppu_write(0x2c,1);
    word(0x1b,256);word(0x1c,0);word(0x1d,0);word(0x1e,256);
    word(0x1f,0);word(0x20,0);
    for(int i=0;i<16384;i++) {
        ppu_vram()[2*i]=(17*i+3*(i/128))&255;
        ppu_vram()[2*i+1]=(i*37+i/64)&255;
    }
    for(int i=0;i<256;i++)ppu_cgram()[i]=(i*373)&32767;
    for(int i=0;i<128;i++)ppu_oam()[4*i+1]=230;
}
static void check_picture(void) {
    static uint32_t base[256*224],outer[224][256];
    scene();wide_capture=0;camera(300,250);memcpy(base,g_framebuf,sizeof base);
    wide_capture=1;camera(300,250);assert(wide_rows==224&&!memcmp(base,g_framebuf,sizeof base));
    memcpy(outer,wide_pixels,sizeof outer);
    wide_capture=0;
    for(int d=-128;d<=128;d+=256) {
        camera(300+d,250);
        for(int y=0;y<224;y++) for(int x=0;x<128;x++)
            assert(outer[y][x+(d<0?128:0)]==g_framebuf[y*256+x+(d>0?128:0)]);
    }
    puts("57,344 center pixels unchanged and 57,344 new terrain pixels match shifted reference views.");
    wide_capture=1;camera(300,250);
    for(int y=0;y<224;y++) {
        word(0x1b,192+y);word(0x1d,32);ppu_render_line(y+1);
        for(int x=-71;x<=326;x++){
            int X,Y;assert(ppu_m7_to_map(x,y,&X,&Y));
            assert(X>=0 && X<1024 && Y>=0 && Y<1024);
            int t=ppu_vram()[2*((Y>>3)*128+(X>>3))];
            int c=ppu_cgram()[ppu_vram()[2*(64*t+8*(Y%8)+X%8)+1]];
            int r=c&31,g=c>>5&31,b=c>>10&31;
            uint32_t rgb=0xff000000u|((r*8+r/4)<<16)|((g*8+g/4)<<8)|(b*8+b/4);
            assert(rgb==((unsigned)x<256?g_framebuf[y*256+x]:wide_pixels[y][x&255]));
        }
    }
    puts("89,152 variable-scale map samples match, including the seams.");
    scene();ppu_write(0x2c,17);ppu_write(1,0x62);
    memset(ppu_vram()+0x8000,255,64);memset(ppu_vram()+0x8200,255,64);ppu_cgram()[143]=31;
    for(int i=0;i<2;i++){
        uint8_t *o=ppu_oam()+4*i;
        o[0]=i?32:216;o[1]=96;o[2]=0;o[3]=0x30;
    }
    ppu_oam()[512]=5;
    camera(300,250);
    for(int i=0;i<2;i++)for(int j=0;j<16;j++)for(int k=0;k<16;k++)
        assert(wide_pixels[96+j][(i?32:216)+k]==0xffff0000u);
    puts("Synthetic 16x16 sprites at x=-40 and x=288 passed.");
    ramword(0x14ed,-40);ramword(0x1517,96);
    ramword(0x14ed+2,-52);ramword(0x1517+2,70);
    ramword(0x14ed+20,286);ramword(0x1517+20,132);
    wide_mark_units(71);
    assert(wide_pixels[104][224]==0xffff0000u);
    assert(wide_pixels[78][212]==0xff398cedu && wide_pixels[140][38]==0xffda483au);
    puts("Culled friendly and enemy markers passed. Existing sprite preserved.");
}
static int poll(HookFn f) {cpu.s=0x1f00;return f();}
static void check_hud(void) {
    ui_map_reset(); ui_change_margin(71);
    wide_capture=1;scene();
    ppu_write(0x2c,16);ppu_write(1,0x62);
    // A synthetic pair of opaque 32x32 sprites, no game assets.
    memset(ppu_vram()+0x9000,255,2048);
    ppu_cgram()[223]=31;
    for(int i=0;i<223;i++)ppu_cgram()[i]=0;
    uint8_t *o=ppu_oam();
    uint8_t pair[]={208,16,0x80,0x3a,208,48,0x84,0x3a};
    memcpy(o+192,pair,8);o[524]=10;
    uint8_t before[544];memcpy(before,o,sizeof before);
    for(int m=0;m<=128;m++) {
        ui_change_margin(m);
        for(int y=16;y<80;y++) {
            ppu_render_line(y+1);
            int start=m?216+m:208;
            for(int x=0;x<256+m;x++) {
                uint32_t c=x<256 ? g_framebuf[256*y+x]:wide_pixels[y][x-256];
                if ((c==0xffff0000u)!=(x>=start && x<start+32)) {fprintf(stderr,"bad m=%d x=%d y=%d start=%d c=%08x\n",m,x,y,start,c);abort();}
            }
        }
    }
    assert(!memcmp(before,o,sizeof before));
    o[198]=0x85;camera(300,250);
    assert(g_framebuf[16*256+208]==0xffff0000u);
    ui_change_margin(71);
    for (int x=-128;x<384;x++) {
        cpu.x=x;cpu.a=83;ramword(0x1f01,0xb875);
        int kept=poll(sprite);
        assert(kept==((x<=-64&&x>=-86)||(x>=256&&x<327)));
        if(kept) assert(cpu.pc==0xf5fa && (int16_t)cpu.x<0 && (cpu.x&511)==(x&511));
        cpu.x=x;cpu.a=1;assert(!poll(sprite));
        cpu.a=83;ramword(0x1f01,0x4321);assert(!poll(sprite));
    }
    puts("Paired HUD objects at 129 widths, OAM preservation, unrelated sprites and unit culling passed.");
}
static int command(int browse) {
    ramword(0x1f03,browse?0xac90:0);
    if(!poll(read_cmd))return 0;
    return cpu.a&255;
}
static void test_order(int x,int y,int unit,int cancel) {
    int camx=300,camy=300,tx=camx+x,ty=camy+y;
    ui_map_reset();ui_pointer_leave();ui_change_margin(71);
    memset(g_wram,0,sizeof g_wram);
    ramword(0x14d3,128);ramword(0x14d5,128);
    ui_begin_targets("map cursor");command(unit>=0);
    camera(camx,camy);
    ui_mouse_move(x,y);ui_mouse_click(x,y,UI_CLICK_LEFT);
    int confirms=0;
    for(int t=0;t<80;t++) {
        g_frame_count++;
        if(unit>=0){
            if(t&&t<12&&!(t%3))tx++;
            ramword(0x14ed+2*unit,tx-camx-8);ramword(0x1517+2*unit,ty-camy-8);
        }
        if(t==2 && cancel==1)ui_pointer_leave();
        if(t==2 && cancel==2)ui_begin_targets("options");
        if(t==2 && cancel==3)ui_map_reset();
        if(t==2 && cancel==4){ui_mouse_click(x,y,UI_CLICK_RIGHT);}
        if(t==1 && !cancel)ui_mouse_move(128,110);
        g_wram[RAM_MAP_BUSY]=(t%6==2);
        poll(move);
        assert(!poll(edge));
        // Equivalent of the projection return in 00:B301, and the two
        // possible entrances to the original occupant loop.
        cpu.x=cpu.y=0;
        assert(!poll(project));
        if(ui_target_on)assert(cpu.x==tx && cpu.y==ty+1);
        int cmd=command(unit>=0);
        if(cmd==1) {
            int cx=ram16(RAM_MAPCUR_X),cy=ram16(RAM_MAPCUR_Y);
            assert(cx>=8&&cx<=231&&cy>=8&&cy<=199);
            cpu.x=cpu.y=0;
            assert(!poll(project));
            assert(cpu.x==tx && cpu.y==ty+1);
            for (int choice=0;choice<2;choice++) {
                memset(g_wram+0x18,0,8);
                assert(!poll(choice?town:rect));
                assert((int16_t)ram16(0x18)==tx-camx-16 && (int16_t)ram16(0x1a)==tx-camx);
                assert((int16_t)ram16(0x1c)==ty-camy-16 && (int16_t)ram16(0x1e)==ty-camy);
            }
            confirms++;
        }
        ui_end_frame();
        if(t>=6 && !ui_target_on)break;
    }
    assert(!ui_target_on && !ui_target_failed && confirms==!cancel);
}
int main(void) {
    g_rptr[1]=g_wram+0x1000;
    hooks_install_all();
    move=hook_find(HOOK_KEY(0,0xb1e0,1,0));
    edge=hook_find(HOOK_KEY(0,0xb590,1,0));
    read_cmd=hook_find(HOOK_KEY(0,0xaf87,1,0));
    project=hook_find(HOOK_KEY(0,0xb301,1,0));
    rect=hook_find(HOOK_KEY(0,0xb40a,1,0));
    town=hook_find(HOOK_KEY(0,0xb3fe,1,0));
    sprite=hook_find(HOOK_KEY(0,0xf5f0,1,0));
    check_picture();check_hud();scene();wide_capture=1;
    int xs[]={-71,-70,-33,-1,0,7,232,255,256,310,325,326};
    int ys[]={0,7,40,110,199,207,223};
    for(int i=0;i<12;i++) for(int j=0;j<7;j++)test_order(xs[i],ys[j],-1,0);
    for(int i=0;i<20;i++)test_order(i&1?-58:309,110,i,0);
    for(int i=1;i<=4;i++)test_order(-53,98,-1,i);
    puts("84 terrain targets, 20 moving unit slots and four interruptions passed without a single camera step.");
    test_order(-26,116,0,0); test_order(285,116,0,0);
    ui_map_reset();ui_change_margin(71);
    ui_mouse_move(-71,110);ui_mouse_click(-71,110,UI_CLICK_LEFT);
    for (int i=0;i<12;i++) {
        g_frame_count++;
        poll(move); assert(!poll(edge)); command(0); ui_end_frame();
    }
    for(int i=0;i<140;i++){g_frame_count++;ui_end_frame();}
    assert(!ui_map_active());poll(move);assert(!poll(edge));
    puts("Stationary edge click stays locked across 140 frames without a cursor poll.");
    ui_mouse_move(-69,110);poll(move);assert(poll(edge)&&(int16_t)cpu.x==-6);
    ui_mouse_move(324,110);poll(move);assert(poll(edge)&&(int16_t)cpu.x==6);
    ui_mouse_move(1,110);poll(move);assert(!poll(edge));
    ui_mouse_move(255,110);poll(move);assert(!poll(edge));
    ramword(0x14d3,32);ramword(0x14d5,32);
    ui_mouse_move(309,110);ui_mouse_click(309,110,UI_CLICK_LEFT);
    poll(move); assert(!ui_target_on && ui_target_failed && !command(0));
    ui_map_reset();ui_change_margin(0);cpu.x=45;cpu.y=62;
    assert(!poll(project) && cpu.x==45 && cpu.y==62);
    puts("Invalid terrain rejected, narrow projection unchanged.");
    puts("Outer edge scrolling and internal boundary guards passed.");
    return 0;
}
