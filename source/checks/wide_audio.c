// Isolated SDL frontend test with synthetic Mode 7 and stereo silence.
// No game data needed. Force a 1440p software surface with dummy drivers.
#define main benchmark_main
#define run_frame benchmark_frame
#define __wrap_SDL_CreateRenderer benchmark_renderer
#define wide_capture unused_capture
#define wide_rows unused_rows
#define wide_stage_hud unused_stage_hud
#define wide_pixels unused_pixels
#define wide_mark_units unused_mark
#define g_framebuf unused_framebuf
#define g_hd_text unused_text
#define ppu_hd_cells unused_cells
#define ppu_hd_set_font unused_font
#include "check.c"
#undef main
#undef run_frame
#undef __wrap_SDL_CreateRenderer
#undef wide_capture
#undef wide_rows
#undef wide_stage_hud
#undef wide_pixels
#undef wide_mark_units
#undef g_framebuf
#undef g_hd_text
#undef ppu_hd_cells
#undef ppu_hd_set_font
#include "ui/ui.h"
#include "../src/video/ppu.c"
#include <assert.h>
uint8_t g_wram[0x20000];
uint8_t *g_rom;
uint32_t g_rom_size, g_frame_count;
Place34 g_place[PLACE_MAX];
uint8_t *g_rptr[4096]; // Synthetic scene, no cartridge pages mapped.
static int wide_frames;
SDL_Renderer *__wrap_SDL_CreateRenderer(SDL_Window *w,int i,Uint32 flags){
    SDL_SetWindowSize(w,2560,1440);
    return benchmark_renderer(w,i,flags);
}
int __wrap_SDL_SetWindowFullscreen(SDL_Window *w,Uint32 f){return 0;}
void run_frame(void){
    benchmark_frame();
    if(frame==1){
        SDL_Event e={.type=SDL_KEYDOWN};e.key.keysym.sym=SDLK_F11;SDL_PushEvent(&e);
    }
    if(ui_margin==71)wide_frames++;
    ui_begin_targets("map cursor");
    m7hofs=280+frame%120;
    for(int y=1;y<=224;y++){m7a=192+y;ppu_render_line(y);}
}
int main(void){
    paths_init(NULL,NULL);
    Options o={.hd_font=1,.scale=3};
    limit=360;stalls=1;
    ppu_reset();inidisp=15;bgmode=7;tm=17;m7vofs=240;m7d=256;
    for(int i=0;i<65536;i++)vram[i]=(i*17+i/64)%256;
    for(int i=0;i<256;i++)cgram[i]=(i*373)&32767;
    int rc=frontend_run(&o);
    printf("2560x1440 software surface, frames=%d wide=%d submitted=%llu produced=%llu queue_errors=%d observed_empty=%d\n",frame,wide_frames,(unsigned long long)sent,(unsigned long long)produced,queue_err,empties);
    return rc||wide_frames<355||frame!=limit||!sent||sent!=produced||queue_err;
}
