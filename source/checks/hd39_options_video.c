// Exercise the production SDL launcher on SDL's dummy software video backend.
// Force one display failure per run. No screenshots or player files are used.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "ui/ui.h"

static int frames,software,accelerated,failed,saved;
static SDL_Window *window;
static SDL_Texture *picture;
static int is(const char *key) { return !strcmp(getenv("VIDEO_FAIL"),key); }
static void error(void) { failed++; SDL_SetError("forced display failure"); }
SDL_Window *__real_SDL_CreateWindow(const char*,int,int,int,int,Uint32);
SDL_Window *__wrap_SDL_CreateWindow(const char *title,int x,int y,int w,int h,Uint32 flags){
    if(is("window")){error();return NULL;}
    return window=__real_SDL_CreateWindow(title,x,y,w,h,flags);
}
SDL_Renderer *__real_SDL_CreateRenderer(SDL_Window*,int,Uint32);
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int index,Uint32 flags) {
    assert(w && w==window);
    if(flags&SDL_RENDERER_ACCELERATED) accelerated++;
    if(flags&SDL_RENDERER_SOFTWARE) software++;
    if(is("renderer")) {error();return NULL;}
    return __real_SDL_CreateRenderer(w,index,flags);
}
SDL_Texture *__real_SDL_CreateTexture(SDL_Renderer*,Uint32,int,int,int);
SDL_Texture *__wrap_SDL_CreateTexture(SDL_Renderer *r,Uint32 format,int access,int w,int h) {
    if(access==SDL_TEXTUREACCESS_STREAMING && w%256==0 && h==(w/256)*224){
        if((w==256 && is("initial")) || (w==512 && is("scaled"))){error();return NULL;}
        return picture=__real_SDL_CreateTexture(r,format,access,w,h);
    }
    return __real_SDL_CreateTexture(r,format,access,w,h);
}
int __real_SDL_LockTexture(SDL_Texture*,const SDL_Rect*,void**,int*);
int __wrap_SDL_LockTexture(SDL_Texture *t,const SDL_Rect *r,void **p,int *pitch) {
    if(t==picture && frames==2 && (is("lock")||is("upload"))) {
        error();return -1;
    }
    return __real_SDL_LockTexture(t,r,p,pitch);
}
int __real_SDL_UpdateTexture(SDL_Texture*,const SDL_Rect*,const void*,int);
int __wrap_SDL_UpdateTexture(SDL_Texture *t,const SDL_Rect *rect,const void *p,int pitch) {
    if(t==picture && frames==2 && is("upload")){error();return -1;}
    return __real_SDL_UpdateTexture(t,rect,p,pitch);
}
int __real_sram_save(void);
int __wrap_sram_save(void){saved++;return __real_sram_save();}
void __real_SDL_Quit(void);
void __wrap_SDL_Quit(void) {
    if(!is("window"))assert(window && software==1 && accelerated==1);
    if(is("normal")||is("lock"))assert(frames>=8 && failed==is("lock"));
    else {
        assert(failed>0);
        if(is("upload") || is("scaled"))assert(saved);
    }
    __real_SDL_Quit();
}
static void key(SDL_Keycode sym) {
    SDL_Event e={.type=SDL_KEYDOWN};
    e.key.keysym.sym=sym;assert(SDL_PushEvent(&e)==1);
}
SDL_Window *__wrap_SDL_GetMouseFocus(void){return window;}
SDL_Window *__wrap_SDL_GetKeyboardFocus(void){return window;}
void __real_SDL_RenderPresent(SDL_Renderer*);
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    assert(frames<12 && r);
    if(frames==0 || frames==2 || frames==7){
        SDL_RendererInfo info;
        assert(!SDL_GetRendererInfo(r,&info) && info.flags&SDL_RENDERER_SOFTWARE);
        int w,h;
        assert(!SDL_GetRendererOutputSize(r,&w,&h));
        Uint32 *pixels=calloc(w*h,sizeof(Uint32));
        assert(pixels && !SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,pixels,w*4));
        int n=0;
        for(int i=0;i<w*h;i++)n+=!!(pixels[i]&0xffffff);
        free(pixels);
        assert(n>w*h/12);
    }
    __real_SDL_RenderPresent(r);
    if(frames==2)SDL_SetWindowSize(window,640,360);
    if(frames==3){assert(ui_margin>0);key(SDLK_F8);}
    if(frames==4){assert(!ui_margin);key(SDLK_F8);key(SDLK_ESCAPE);}
    if(frames==5){assert(ui_margin>0);key(SDLK_ESCAPE);}
    if(frames==7){
        SDL_Event e={.type=SDL_QUIT};
        assert(SDL_PushEvent(&e)==1);
    }
    frames++;
}
