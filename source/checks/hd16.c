// Check simultaneous menu and mouse pointers on the rendered frame without changing game
// input or writing back to the PPU. Run from a cold boot with hd16.sh.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "wide.h"
#include "ui/ui.h"
extern const char *ui_owner;
void __real_run_frame(void);
static uint32_t original[256*224], shown[256*224];

static void handoff(int x, int y, int off_x, int off_y) {
    memcpy(original,g_framebuf,sizeof original);
    ui_find_list_hand(g_framebuf);
    assert(ui_native_pointer);
    for (int i=0;i<3;i++) {
        int off=i==1;
        ui_pointer_choose(off?off_x:x,off?off_y:y,1,0,1,0);
        assert(ui_menu_sword());
        assert(ui_visible_pointer()==(!strcmp(ui_owner,"name entry") ? UI_POINTER_NAME : UI_POINTER_DECK));
        memcpy(shown,g_framebuf,sizeof shown);
        ui_pointer_cover(shown,NULL);
        assert(!memcmp(shown,original,sizeof shown));
        assert(!memcmp(original,g_framebuf,sizeof original));
    }
}
void __wrap_run_frame(void) {
    static int f;
    wide_capture=1;
    ui_change_margin(71);
    __real_run_frame();
    if (f<3400) {
        ui_pointer_choose(-20,50,1,0,0,0);
        if (!ui_menu_sword()) fprintf(stderr,"Startup cursor missing at %d (%s)\n",f,ui_owner);
        assert(ui_menu_sword());
        if (f==3399) puts("PASS opening through title, 3400 consecutive frames with no mouse motion.");
    }
    if (f==4350) {
        assert(!strcmp(ui_owner,"name entry"));
        handoff(52,76,124,76);
        handoff(188,140,212,140);
        handoff(52,76,-34,61);
        puts("PASS name grid gap, END, and widescreen margin. Fairy and sword both visible.");
    }
    if (f==9450) {
        handoff(40,16,39,16);
        handoff(223,143,224,143);
        handoff(155,143,155,144);
        puts("PASS tarot deck first and last card, outside edges and return with both pointers.");
    }
    if (f==10999) {
        ui_pointer_choose(125,105,1,0,0,0);
        assert(ui_menu_sword());
        puts("PASS world menu with no hand, idle sword visible.");
    }
    if (f==12200) {
        if (!ui_map_active() || !ui_native_pointer)
            fprintf(stderr,"Stage owner %s, map %d, native %d\n",ui_owner,ui_map_active(),ui_native_pointer);
        assert(ui_map_active() && ui_native_pointer);
        for (int x=-71;x<327;x++) {
            ui_pointer_choose(x,100,1,0,1,0);
            assert(!ui_menu_sword());
        }
        puts("PASS native map cursor across the full viewport.");
    }
    f++;
}
