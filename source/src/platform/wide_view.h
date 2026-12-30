// HD4. Use the original framebuffer and HD font at the center. Copy the
// two additional scanline strips from the same emulated frame.
#pragma once
#include "wide.h"
#include "ui/ui.h"
typedef struct {
    SDL_Texture *sides;
    int disabled, battlefield, refresh, retry;
} WideView;

static int view_update(WideView *v, SDL_Renderer *r) {
    // The map can still be visible while a unit menu, text box or the
    // destination preview has input. Remember the scene separately from
    // mouse capture and from the current window's presentation width.
    if (!wide_rows) v->battlefield = 0;
    else if (ui_map_active() || ui_destination_active() || wide_stage_hud)
        v->battlefield = 1;

    int margin=0, w=0, h=0;
    // A maximized, snapped or resized window can have just as much room
    // as desktop fullscreen. Size to its client area, excluding OS chrome.
    if (!v->disabled && wide_capture) {
        if (SDL_GetRendererOutputSize(r,&w,&h)!=0 || w<=0 || h<=0) {
            v->refresh=1;
            return 0; // a minimized or resizing desktop has no usable size yet
        }
        margin=(int)(((int64_t)w*224+h)/(2LL*h))-128;
        if (margin<1) margin=0;
        if (margin>WIDE_LIMIT) margin=WIDE_LIMIT;
        if (margin && !v->sides) {
            if (v->retry>0) --v->retry;
            else {
                v->sides=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,258,224);
                if (!v->sides) {
                    v->retry=60;
                    osd_show("WIDE TEXTURE ERROR");
                }
            }
            if (!v->sides) margin=0;
        }
    }
    int logical_w, logical_h;
    SDL_RenderGetLogicalSize(r,&logical_w,&logical_h);
    int width=256+2*margin;
    if (margin==ui_margin && !v->refresh && logical_w==width && logical_h==224) return 0;
    if (SDL_RenderSetLogicalSize(r,width,224)!=0) { v->refresh=1; return 0; }
    v->refresh=0;
    ui_change_margin(margin);
    return 1;
}

static void view_draw(WideView *v, SDL_Renderer *r, SDL_Texture *center) {
    int m=ui_margin;
    SDL_Rect c={m,0,256,224};
    if (m) {
        // SDL's software path truncates scaled widths independently of
        // x. Extend each strip one real terrain column beneath the center.
        static uint32_t strips[224][258];
        const uint32_t *frame=wide_center();
        SDL_Rect sl={128-m,0,m+1,224},sr={129,0,m+1,224};
        SDL_Rect l={0,0,m+1,224},right={255+m,0,m+1,224};
        if (ui_map_active()) wide_mark_units(m);
        for(int row=0;row<224;row++){
            memcpy(strips[row]+128-m,wide_pixels[row]+256-m,m*4);
            strips[row][128]=frame[row*256];
            strips[row][129]=frame[row*256+255];
            memcpy(strips[row]+130,wide_pixels[row],m*4);
        }
        ui_pointer_cover(NULL,strips);
        SDL_UpdateTexture(v->sides,NULL,strips,258*4);
        SDL_RenderCopy(r,v->sides,&sl,&l);
        SDL_RenderCopy(r,v->sides,&sr,&right);
    }
    SDL_RenderCopy(r,center,NULL,&c);
    if (m && ui_editor_active) {
        int x, y;
        const UiTarget *panel = ui_mouse_pos(&x,&y) ? ui_editor_hit(x,y) : NULL;
        if (panel) {
            SDL_Rect box={m+panel->x,panel->y,panel->w,panel->h};
            SDL_SetRenderDrawColor(r,255,224,128,255);
            SDL_RenderDrawRect(r,&box);
            SDL_SetRenderDrawColor(r,0,0,0,255);
        }
    }
    if(m && ui_target_on){
        int x=m+ui_target_x,y=ui_target_y;
        for(int i=0;i<2;i++){
            SDL_SetRenderDrawColor(r,i?255:0,i?229:0,i?112:0,255);
            SDL_Rect mark={x-5+i,y-5+i,11-2*i,11-2*i};
            SDL_RenderDrawRect(r,&mark);
        }
        SDL_SetRenderDrawColor(r,0,0,0,255);
    }
}
static void view_save(const char *path,const uint32_t *center,int s) {
    int m=ui_margin,w=(256+2*m)*s,h=224*s;
    uint32_t *out=malloc((size_t)w*h*4);
    if(!out) return;
    for(int y=0;y<h;++y) {
        uint32_t *p=out+y*w;
        memcpy(p+m*s,center+y*256*s,256*s*4);
        for(int i=0;i<m*s;i++) {
            p[i]=wide_pixels[y/s][256-m+i/s];
            p[(m+256)*s+i]=wide_pixels[y/s][i/s];
        }
    }
    write_png(path,out,w,h);
    free(out);
}
