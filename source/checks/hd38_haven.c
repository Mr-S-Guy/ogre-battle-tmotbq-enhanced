// Cold start through the optional FIRESEAL scenario using game inputs only.
// This test never loads a state, patches memory, changes a roster or sets a
// victory flag. The render interval only controls offline raster sampling.
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include "core/snes.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "game/guide_page.h"
#include "game/wram.h"
#include "ui/ui.h"

extern void run_frame(void);
enum { START=0x1000, A=128, B=0x8000, FIELD=9601 };
enum { BUTTON=-2, PAN=-1, HOVER=0, LEFT=1, RIGHT=2 };
typedef struct { int f,end,kind,x,y; } Input;
static const Input name[] = {
    {1760,1760,LEFT,140,92},
    {1770,1770,LEFT,188,92},
    {1780,1780,LEFT,172,108},
    {1790,1790,LEFT,116,92},
    {1800,1800,LEFT,188,108},
    {1810,1810,LEFT,116,92},
    {1820,1820,LEFT,52,92},
    {1830,1830,LEFT,68,108},
    {1840,1840,LEFT,188,140},
    {1900,1900,LEFT,60,191},
};
// Relative to FIELD. Deploy PATRISH and BALONE together, flying east over
// water. Select BALONE first at their destination. Target the enemy leader
// and attack from the east while the Lord defends the home castle.
static const Input field[] = {
    {10,10,RIGHT,128,100},
    {78,78,HOVER,86,118},
    {102,102,LEFT,86,118},
    {225,225,LEFT,110,44},
    {352,352,LEFT,128,100},
    {497,497,LEFT,64,175},
    {625,663,PAN,256,-256},
    {664,779,PAN,0,-256},
    {811,811,HOVER,148,158},
    {850,850,LEFT,148,158},
    {1040,1040,HOVER,86,118},
    {1070,1070,LEFT,86,118},
    {1202,1202,LEFT,110,76},
    {1345,1345,LEFT,128,100},
    {1490,1490,LEFT,64,175},
    {1626,1626,HOVER,148,158},
    {1670,1670,LEFT,148,158},
    {1820,1820,RIGHT,200,200},
    // Select BALONE, choose Leader, move to enemy HQ.
    {4315,4315,LEFT,148,158},
    {4410,4410,LEFT,136,118},
    {4472,4472,LEFT,127,118},
    {4530,4530,LEFT,114,92},
    {4620,4620,LEFT,110,118},
    {4710,4712,BUTTON,A,0},
    {4770,4808,PAN,-256,0},
    {4915,4915,LEFT,91,177},
    {5035,5071,PAN,256,0},
    // Do the same for PATRISH.
    {5192,5192,LEFT,167,158},
    {5275,5275,LEFT,127,118},
    {5340,5340,LEFT,114,92},
    {5405,5405,LEFT,110,118},
    {5480,5482,BUTTON,A,0},
    {5530,5563,PAN,-256,0},
    {5650,5650,LEFT,76,176},
    // Battle bar, Tarot, card and Confirm. Devil, Hermit, Justice, Lovers.
    {10592,10592,BUTTON,A,0},
    {10757,10757,LEFT,103,118},
    {10772,10772,LEFT,65,112},
    {10792,10792,BUTTON,A,0},
    {11673,11673,BUTTON,A,0},
    {11934,11934,LEFT,103,118},
    {11949,11949,LEFT,65,86},
    {11969,11969,BUTTON,A,0},
    {12753,12753,BUTTON,A,0},
    {12962,12962,LEFT,103,118},
    {12977,12977,LEFT,65,86},
    {12997,12997,BUTTON,A,0},
    {13380,13380,BUTTON,A,0},
    {13541,13541,LEFT,103,118},
    {13556,13556,LEFT,65,60},
    {13576,13576,BUTTON,A,0},
};
// Tap Confirm to advance the arrival, encounter and victory dialog boxes.
// These intervals are fixed inputs, independent of the current game state.
static const int advance[][2] = {
    {4130,4132},{4144,4146},{4200,4202},{6020,6022},
    {6034,6036},{9464,9466},{9478,9480},{9674,9676},
    {9688,9690},{9857,9858},{9870,9872},{9998,9998},
    {10010,10012},{10178,10180},{10192,10194},{10290,10292},
    {10304,10306},{10808,10808},{11984,11985},{15498,15500},
    {15512,15514},{15680,15682},{15694,15696},{15820,15822},
    {15834,15836},
};
#define LEN(a) (int)(sizeof(a)/sizeof((a)[0]))

static void send_input(const Input *v) {
    if(v->kind==PAN) { ui_pan_x=v->x;ui_pan_y=v->y; }
    else if(v->kind==BUTTON) g_joy[0]|=v->x;
    else {
        ui_mouse_move(v->x,v->y);
        if(v->kind!=HOVER)ui_mouse_click(v->x,v->y,v->kind==RIGHT?UI_CLICK_RIGHT:UI_CLICK_LEFT);
    }
}

static int intro(int f) {
    if(f>=1200 && f<=1230)return START;
    if((f>=1260 && f<=1713 && f%30<=3) || (f>=2100 && f<=7173 && f%30<=3))return A;
    if(f>=7300 && f<=7303)return B;
    if(f>=7800 && f<=7803)return A;
    return 0;
}
static void route(int frame) {
    int g=frame-FIELD;
    ui_pan_x=ui_pan_y=0;
    g_joy[0]=intro(frame);
    for(int i=0;i<LEN(name);i++) if(frame==name[i].f)send_input(&name[i]);
    for(int i=0;i<LEN(advance);i++) if(g>=advance[i][0] && g<=advance[i][1])g_joy[0]|=A;
    for(int i=0;i<LEN(field);i++) if(g>=field[i].f && g<=field[i].end)send_input(&field[i]);
}

int __wrap_headless_run(const Options *o) {
    (void)o;
    int page=0,defeated=0,cleared=0,results=0,frames=0,rendered=0,previews=0;
    unsigned long long audio_frames=0;
    const char *env=getenv("HD38_HAVEN_INTERVAL");
    int interval=env?atoi(env):100;
    assert(interval>=1);
    for(int f=0;f<52000;f++) {
        route(f);
        if(results && f==results+20)g_joy[0]=A;
        // The port returns through the splash and intro after a soft reset.
        if(results && f>results+160 && f<results+800 && (f-results)%25==0) {
            ui_mouse_move(128,100);
            ui_mouse_click(128,100,UI_CLICK_LEFT);
        }
        g_ppu_skip_render=f%interval!=0;
        rendered+=!g_ppu_skip_render;
        run_frame();
        assert(!cpu.stp);
        int16_t samples[4096];
        int n;
        while((n=apu_take_samples(samples,2048))>0)audio_frames+=n;
        ui_end_frame();
        int previous=page;
        page=guide_page(-1)&GUIDE_PAGE_MASK;
        if(previous!=page && page==GUIDE_TAROT)previews++;
        frames=f+1;
        int boss=ram16(0x99a+2*100);
        if(f==FIELD-1) {
            printf("FIRESEAL battlefield frame %d stage %d boss %d\n",f,ram8(0x15fc),boss);fflush(stdout);
            assert(ram8(0x15fc)==29 && !ram8(0x1723+29) && boss==158);
        }
        if(f>=FIELD && !defeated && !boss) {
            assert(ram8(0x15fc)==29 && previews==4);
            defeated=f;
            printf("Boss defeated at frame %d\n",f);fflush(stdout);
        }
        if(f>=FIELD && !cleared && ram8(0x1723+29)==1) {
            assert(defeated && defeated<=f);
            cleared=f;
            printf("The game recorded victory at frame %d\n",f);fflush(stdout);
        }
        if(!results && page==GUIDE_RESULTS) {
            results=f;
            printf("Results reached at frame %d\n",f);fflush(stdout);
            assert(defeated && cleared);
        }
        if(results && (page==GUIDE_TITLE_NEW || page==GUIDE_TITLE_BOTH))break;
    }
    assert(results>cleared && cleared>=defeated && defeated>FIELD);
    assert((page==GUIDE_TITLE_NEW || page==GUIDE_TITLE_BOTH) && audio_frames>0);
    printf("PASS Dragon's Haven through results and title. %d ticks, %d rendered, %llu audio frames.\n",frames,rendered,audio_frames);
    return 0;
}
