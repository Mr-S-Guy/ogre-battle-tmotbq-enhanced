#define SDL_MAIN_HANDLED
#include <assert.h>
#include <SDL.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "platform/platform.h"
#include "res/png.h"
#include "platform/map_pointer.h"
#include "platform/menu_pointer.h"
uint32_t g_framebuf[256*240];
#include "platform/wide_view.h"
int wide_capture,wide_rows,wide_stage_hud;
uint32_t wide_pixels[224][256];
void osd_show(const char *s){abort();}
void wide_mark_units(int m){}
static uint32_t pixels[256*224];
// Read the actual pixels at all four extremes, including flipped
// variants. An unrelated hand must not hide the sword or remain behind it.
static void menu_tips(void) {
    SDL_Window *win=SDL_CreateWindow("HD16",0,0,398,224,0);
    assert(win);
    SDL_Renderer *r=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
    assert(r && !SDL_RenderSetLogicalSize(r,398,224));
    SDL_Texture *sword=make_sword(r);
    assert(sword);
    ui_map_reset();
    ui_change_margin(71);
    MenuPointer p={.valid=1};
    const char *start[]={"splash text","copyright text","intro scene","story scroll"};
    for (int i=0;i<4;i++) {
        ui_begin_targets(start[i]);
        menu_pointer_prepare(&p,r,1,0,8000,1000);
        assert(ui_menu_sword()); // never moved
    }
    ui_begin_targets("options");
    ui_add_target(0,0,16,16,1);
    uint32_t col=0;
    SDL_SetRenderDrawColor(r,12,45,78,255);
    for (int j=0;j<4;j++) {
        int x=j&1 ? 397:0, y=j&2 ? 223:0;
        p.x=x; p.y=y;
        ui_mouse_move(x-71,y);
        menu_pointer_prepare(&p,r,1,0,8000,1000);
        assert(ui_menu_sword());
        SDL_Rect hit={x,y,1,1};
        assert(!SDL_RenderClear(r));
        menu_pointer_draw(r,sword,&p);
        assert(!SDL_RenderReadPixels(r,&hit,SDL_PIXELFORMAT_ARGB8888,&col,4));
        assert((col&0xffffff)==0x0b0811);
        hit.x+=x?-1:1;
        hit.y+=y?-1:1;
        assert(!SDL_RenderReadPixels(r,&hit,SDL_PIXELFORMAT_ARGB8888,&col,4));
        assert((col&0xffffff)==0xf7ffff);
        ui_pointer_pixel(UI_POINTER_MENU,7,5,0xff102030);
        menu_pointer_prepare(&p,r,1,0,8000,1000);
        assert(ui_menu_sword());
        ui_pointer_cover(pixels,NULL);
        assert(pixels[5*256+7]==0xff102030);
        p.x=78; p.y=5;
        menu_pointer_prepare(&p,r,1,0,8000,1000);
        assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_NONE);
        hit=(SDL_Rect){78,5,1,1};
        assert(!SDL_RenderClear(r));
        menu_pointer_draw(r,sword,&p);
        assert(!SDL_RenderReadPixels(r,&hit,SDL_PIXELFORMAT_ARGB8888,&col,4));
        assert((col&0xffffff)==0x0b0811);
        ui_pointer_frame();
    }
    ui_begin_targets("name entry");
    ui_add_target(44,68,16,16,0);
    ui_pointer_pixel(UI_POINTER_NAME,48,70,0xff101010);
    ui_pointer_pixel(UI_POINTER_STAGE,90,70,0xff010203);
    ui_pointer_pixel(UI_POINTER_INACTIVE,91,70,0xff020304);
    ui_draw_overlay(pixels);
    // The click lifetime and the presentation lifetime are independent.
    for (int j=0;j<6;j++) {
        ui_end_frame();
        ui_pointer_choose(59,83,1,0,1,0);
        assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_NAME);
        ui_pointer_choose(60,83,1,0,1,0);
        assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_NAME);
        ui_pointer_choose(44,68,1,0,1,0);
        assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_NAME);
        pixels[70*256+48]=0xffeeeeee;
        ui_pointer_cover(pixels,NULL);
        assert(pixels[70*256+48]==0xffeeeeee);
        assert(pixels[70*256+90]==0xff010203 && pixels[70*256+91]==0xff020304);
    }
    ui_end_frame(); ui_end_frame();
    ui_pointer_choose(59,83,1,0,1,0);
    assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_NONE);
    ui_pointer_cover(pixels,NULL);
    assert(pixels[70*256+48]==0xff101010);
    ui_pointer_frame();
    ui_begin_dialog("dialogue");
    p.last_use=1000;
    menu_pointer_prepare(&p,r,1,0,3999,1000); assert(ui_menu_sword());
    menu_pointer_prepare(&p,r,1,0,4000,1000); assert(!ui_menu_sword());
    menu_pointer_prepare(&p,r,1,1,1010,1000); assert(ui_menu_sword());
    menu_pointer_prepare(&p,r,0,0,1010,1000); assert(!ui_menu_sword());
    p.pad=1;
    menu_pointer_prepare(&p,r,1,0,1010,1000); assert(!ui_menu_sword());
    ui_begin_targets("map cursor");
    ui_pointer_pixel(UI_POINTER_STAGE,-70,1,0xffaaffdd);
    ui_pointer_pixel(UI_POINTER_STAGE,326,2,0xff123456);
    ui_pointer_choose(-70,1,1,0,1,0); assert(!ui_menu_sword());
    ui_pointer_choose(326,2,1,1,1,0); assert(ui_menu_sword());
    static uint32_t test_strips[224][258];
    ui_pointer_cover(NULL,test_strips);
    assert(test_strips[1][58]==0xffaaffdd && test_strips[2][200]==0xff123456);
    // Mixed frames during menu entry must keep only the live icon hand.
    // Test the literal tip and hilt orientation in the SDL output.
    ui_pointer_frame();
    ui_begin_targets("widget menu");
    ui_add_target(95,111,16,16,1);
    ui_pointer_pixel(UI_POINTER_ICON,103,123,0xff010203);
    ui_pointer_pixel(UI_POINTER_STAGE,160,130,0xff111222);
    p=(MenuPointer){.x=174,.y=118,.valid=1};
    menu_pointer_prepare(&p,r,1,0,8100,1000);
    assert(ui_menu_sword() && ui_visible_pointer()==UI_POINTER_ICON);
    assert(!SDL_RenderClear(r));
    menu_pointer_draw(r,sword,&p);
    for (int dy=-1;dy<=1;dy++) {
        SDL_Rect hit={p.x+(dy!=0),p.y+dy,1,1};
        assert(!SDL_RenderReadPixels(r,&hit,SDL_PIXELFORMAT_ARGB8888,&col,4));
        assert((col&0xffffff)==(dy<0?0xf7ffff:dy==0?0x0b0811:0x0c2d4e));
    }
    ui_pointer_cover(pixels,NULL);
    assert(pixels[123*256+103]!=0xff010203 && pixels[130*256+160]==0xff111222);
    ui_begin_dialog("battle tarot card: use / back");
    ui_pointer_choose(103,118,1,0,1,0);
    ui_pointer_cover(pixels,NULL);
    assert(ui_menu_sword() && pixels[123*256+103]==0xff010203);
    ui_map_reset();
    ui_change_margin(0);
    SDL_DestroyTexture(sword);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    puts("PASS small sword tip at four corners, paired selectors and stale cursor removal, startup, idle, F6, pause, wings, keyboard and menu expiry.");
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    menu_tips();
    const int sizes[][2]={{1920,1080},{2560,1440},{3840,2160},{1920,1200},{1280,720}};
    for(int i=0;i<5;i++){
        int w=sizes[i][0],h=sizes[i][1];
        SDL_Window *win=SDL_CreateWindow("hd6",0,0,w,h,0);
        SDL_Renderer *r=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);assert(r);
        assert(!SDL_RenderSetLogicalSize(r,256,224));
        WideView v={0};MapPointer p={0};
        ui_map_reset();wide_capture=1;wide_rows=224;wide_stage_hud=0;
        assert(view_update(&v,r) && !v.battlefield); // the intro uses decorative margins
        wide_stage_hud=1;
        assert(!view_update(&v,r) && v.battlefield && !ui_map_active());
        wide_stage_hud=0;
        assert(!view_update(&v,r) && !ui_map_active());
        ui_begin_targets("map cursor");
        assert(!view_update(&v,r));
        int m=ui_margin;
        assert(m==(i==3?51:71));
        SDL_Texture *tex=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,256,224);
        for(int n=0;n<224;n++)for(int x=0;x<256;x++){
            wide_pixels[n][x]=x<128?0xff2040ff:0xffff3020;
            g_framebuf[256*n+x]=pixels[256*n+x]=0xff30ff30;
        }
        SDL_UpdateTexture(tex,NULL,pixels,1024);
        SDL_RenderClear(r);view_draw(&v,r,tex);SDL_RenderPresent(r);
        SDL_Surface *sf=SDL_GetWindowSurface(win);assert(sf&&sf->format->BytesPerPixel==4);
        uint32_t *line=(uint32_t*)((uint8_t*)sf->pixels+(h/2)*sf->pitch);
        int bad=0;
        for(int x=3;x<w-3;x++) {
            float lx,ly;SDL_RenderWindowToLogical(r,x,h/2,&lx,&ly);
            int gx=(int)lx-m;
            uint32_t c=line[x]&0xffffff;
            if(!c) {printf("gap %d at %d, logical x=%f\n",w,x,lx);bad++;}
            if(gx < -1)assert(c==0xff3020);
            if(gx>0&&gx<255)assert(c==0x30ff30);
            if(gx>256)assert(c==0x2040ff);
        }
        assert(!bad);
        for(int j=0;j<=1;j++){
            ui_mouse_move(j?255+m:-m,100);map_sync(&p,win,r,1);
            assert(p.active && p.rect.w>=w-6);
            float lx,ly;SDL_RenderWindowToLogical(r,j?p.rect.x+p.rect.w-1:p.rect.x,h/2,&lx,&ly);
            assert((int)lx==(j?255+2*m:0));
        }
        ui_begin_targets("widget menu");map_sync(&p,win,r,1);assert(p.active);
        assert(!view_update(&v,r));
        v.disabled=1;assert(view_update(&v,r)&&ui_margin==0);
        v.disabled=0;assert(view_update(&v,r) && ui_margin==m);
        SDL_SetWindowSize(win,768,672);
        assert(view_update(&v,r) && !ui_margin);
        SDL_SetWindowSize(win,w,h);
        assert(view_update(&v,r) && ui_margin==m);
        assert(!SDL_RenderSetLogicalSize(r,256,224));
        assert(view_update(&v,r) && ui_margin==m);
        wide_rows=0;
        assert(!view_update(&v,r) && ui_margin==m && !v.battlefield);
        wide_rows=224;
        assert(!view_update(&v,r) && ui_margin==m);
        ui_begin_targets("map: view destination");
        assert(!view_update(&v,r) && ui_margin==m && v.battlefield);
        ui_map_reset();wide_rows=0;
        assert(!view_update(&v,r) && ui_margin==m && !v.battlefield);
        map_release(&p,win);
        SDL_DestroyTexture(tex);SDL_DestroyTexture(v.sides);
        SDL_DestroyRenderer(r);SDL_DestroyWindow(win);
        printf("%dx%d logical width %d, both edges reachable, no gaps, intro, menu, resize, viewport reset, flag, toggle and exit passed.\n",w,h,256+2*m);
    }
    SDL_Quit();return 0;
}
