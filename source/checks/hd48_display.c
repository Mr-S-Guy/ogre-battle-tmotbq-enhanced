// Additional desktop aspect ratios. Compare the final SDL output with
// independent glyph rasters before and after native-width selection.
#define main original_display_suite
#include "hd26_render.c"
#undef main
int main(void) {
    assert(!SDL_Init(0));
    verify(1280,800,358,1);
    verify(1920,1200,358,1);
    verify(2560,1600,358,1);
    verify(3840,1080,512,1);
    verify(5120,1440,512,1);
    verify(1600,1200,298,1);
    verify(1280,1024,280,1);
    verify(1537,915,376,1);
    SDL_Quit();
    return 0;
}
