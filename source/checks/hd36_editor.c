// Exercise every occupied widget on the opening roster, both view widths.
// Each test is disposable. No save file or ROM image is written.
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "core/cpu.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "game/names.h"
#include "game/name_session.h"
#include "ui/ui.h"
void run_frame(void);
static uint32_t pixels[256*224*4];
static void ticks(int count) {
    int16_t pcm[4096];
    while(count--) {
        ui_begin_tick(0,1);
        g_joy[0]=0;
        run_frame();
        ui_end_frame();
        while(apu_take_samples(pcm,2048)) {}
    }
}
static void restore(const char *file,int margin) {
    assert(state_load(file));
    ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    wide_capture=1;ui_change_margin(margin);
    ticks(12);
}
static void check_pixel(int x,int y,int mode,int gold) {
    int s=mode==2?2:1;
    memset(pixels,0,sizeof pixels);
    if(mode)ui_hd_overlay(pixels,s);else ui_draw_overlay(pixels);
    assert((pixels[(256*s*y+x)*s]==0xffffe080u)==gold);
}
static void hover(int x,int y,int left,int top,int mode) {
    ui_mouse_move(x,y);
    ticks(18);
    for(int t=0;t<60;t++) {
        ticks(1);
        check_pixel(left,top,mode,1);
    }
    ui_pointer_leave();
    ticks(1);check_pixel(left,top,mode,0);
}
static void open_card(int x,int y) {
    ui_mouse_move(x,y);ticks(22);
    ui_mouse_click(x,y,UI_CLICK_LEFT);ticks(120);
}
static void check_member(int i,int want) {
    int x=ram8(RAM_WIDGET_X+i),y=ram8(RAM_WIDGET_Y+i);
    ui_mouse_move(x+6,y+8);ticks(26);
    NameCard c;
    assert(ram16(RAM_WIDGET_FOCUS)==i);
    assert(names_inspect(&c) && c.id==want && c.x==152 && c.y==31);
}
static void changing_army(const Options *o) {
    for(int n=1;n<=3;n++){
        restore(o->load_state,0);
        for(int i=n;i<5;i++)g_wram[0xe81+5+i]=0xff;
        open_card(36,112);assert(ram16(RAM_WIDGET_END)==n);
        for(int i=0;i<n;i++)check_member(i,5+i);
    }
    puts("PASS reduced 1-, 2- and 3-member squads in View Status.");
    restore(o->load_state,71);
    ui_mouse_move(287,52);
    for(int i=0;i<60;i++) {
        ticks(1);assert(ui_editor_hit(287,52));
        check_pixel(248,52,1,0);
    }
    open_card(287,52);assert(ram16(RAM_WIDGET_END)==8);
    for(int i=0;i<8;i++)check_member(i,ram8(RAM_STOCK+i));
    NameCard c;
    assert(names_card(&c) && rename_begin(c.id));
    name_type("RESERVE\n");
    for(int t=0;t<90 && !rename_done();t++)ticks(1);
    assert(rename_done() && rename_return());
    ticks(15);
    assert(names_card(&c) && !strcmp(c.name,"RESERVE"));
    puts("PASS 60 steady wide Stock hits, 8 real reserve cards, last member renamed and retained.");
    // Stage a full Stock page with an ordinary recruit either side of
    // a new story character, then open it through the normal UI.
    restore(o->load_state,0);
    for(int i=0;i<22;i++)g_wram[RAM_STOCK+i]=5+i;
    g_wram[RAM_STOCK+22]=0xff;
    g_wram[RAM_PANEL_ITEM+1]=0xf0;
    int special=16;
    g_wram[0x7ba+special]=106;
    memcpy(g_wram+0xc7e + 2*special,g_rom+0x88000+2*1674,2);
    open_card(36,112);assert(ram16(RAM_WIDGET_END)==22);
    for(int i=0;i<22;i++)check_member(i,i==11?-1:5+i);
    assert(!rename_begin(special));
    puts("PASS 22-member Stock page, 21 editable and 1 story character visibly locked.");
    // Exercise the visible badge predicate as well as the lower-level
    // identity policy. Use ordinary current classes and fixed birth names.
    for(int page=0;page<2;page++){
        restore(o->load_state,0);
        for(int i=0;i<22;i++){
            int id=5+i,index=1650+page*22+i;
            g_wram[RAM_STOCK+i]=id;
            memcpy(g_wram+0xc7e + 2*id,g_rom+0x88000+2*index,2);
        }
        g_wram[RAM_STOCK+22]=0xff;
        g_wram[RAM_PANEL_ITEM+1]=0xf0;
        open_card(36,112);assert(ram16(RAM_WIDGET_END)==22);
        for(int i=0;i<22;i++)check_member(i,-1);
    }
    puts("PASS Locked Name card state for all 44 fixed identities with ordinary current classes.");
}
int __wrap_headless_run(const Options *o) {
    changing_army(o);
    if(getenv("STOCK_ONLY"))return 0;
    for(int width=0;width<=1;width++) {
        for(int mode=0;mode<=2;mode++) {
            restore(o->load_state,71*width);
            hover(39,116,8,94,mode);
            hover(119,116,88,94,mode);
            ui_mouse_move(39,116);ticks(12);ui_clear_editor_sides();
            // On the next owner's first draw no old rectangle may remain.
            ui_begin_targets(NULL);check_pixel(8,94,mode,0);
        }
        printf("PASS %d margin, 360 stable roster draws, normal and HD at scales 1 and 2, leave and owner clear.\n",width*71);
        int total=0,editable=0,locked=0,counts[6]={0};
        unsigned seen[100]={0};
        for(int slot=0;slot<7;slot++) {
            restore(o->load_state,71*width);
            int x=36+80*(slot/3),y=48+64*(slot%3);
            ui_mouse_move(x,y);ticks(22);
            ui_mouse_click(x,y,UI_CLICK_LEFT);ticks(120);
            int n=ram16(RAM_WIDGET_END);
            assert(n>0 && n<=5);counts[n]++;
            for(int i=0;i<n;i++) {
                x=ram8(RAM_WIDGET_X+i);y=ram8(RAM_WIDGET_Y+i);
                hover(x+6,y+8,x,y+2,1);
                NameCard card;
                assert(ram16(RAM_WIDGET_FOCUS)==i);
                assert(names_inspect(&card) && card.x==152 && card.y==31);
                total++;
                if(!slot && !i) {
                    assert(card.id==-1 && !names_card(&card) && !rename_begin(0));
                    locked++; continue;
                }
                assert(card.id>0 && card.id<100 && !seen[card.id]++);
                assert(names_allowed(card.id) && names_card(&card));
                editable++;
                if(!width)continue;
                int id=card.id;
                assert(rename_begin(id));
                name_type("HD36\n");
                for(int t=0;t<90 && !rename_done();t++)ticks(1);
                assert(rename_done() && rename_return());
                ticks(15);
                assert(names_card(&card) && card.id==id && card.changed && !strcmp(card.name,"HD36"));
            }
        }
        assert(counts[4]==3 && counts[5]==4 && total==32 && editable==31 && locked==1);
        printf("PASS %d margin, %d cards in 3 columns, %d editable, %d locked, %d completed native renames, %d steady member draws.\n",
               width*71,total,editable,locked,width*editable,60*total);
    }
    return 0;
}
