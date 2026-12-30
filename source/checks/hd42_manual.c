// Test the actual layout and raster code using temporary SDL surfaces.
// No game data, saves or screenshots are embedded in the test.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "core/hdtext.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include "platform/menu_pointer.h"
#include "platform/rename_ui.h"
// Include after book_map_icon.h in the test executable. Run immediately
// after loading an unmodified Stage 0 battlefield (field_00.state).
#include <stdio.h>
#include <stdint.h>
#include <string.h>

uint8_t *ppu_vram(void);
uint16_t *ppu_cgram(void);

static int verify_map_icons(void) {
    // Actual tile IDs in the stage's VRAM, independent of the guide's
    // pool offsets. The bottom two tiles are shared by both town colours.
    static const struct { int id, obj, tiles[4]; } cases[]={
        {BOOK_MAP_TOWN,    0,{6,7,8,9}},
        {BOOK_MAP_FRIENDLY,0,{4,5,8,9}},
        {BOOK_MAP_TEMPLE,  0,{128,129,130,131}},
        {BOOK_MAP_FLAG,    1,{0x88,0x89,0x98,0x99}},
        {BOOK_MAP_SWORD,   1,{0x64,0x65,0x74,0x75}}
    };
    static GuideCanvas canvas;
    const uint8_t *vr=ppu_vram();
    const uint16_t *cg=ppu_cgram();
    if(!vr || !cg || !g_rom || g_rom_size<0x56200)return 0;
    unsigned compared=0;
    for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++) {
        memset(&canvas,0,sizeof canvas);
        if(!book_map_icon(&canvas,cases[i].id,1,1,42))return 0;
        // Include the framing margins and one guard pixel on every side.
        for(int y=0;y<44;y++)for(int x=0;x<44;x++) {
            uint32_t expected=0;
            if(x>=6 && y>=6 && x<38 && y<38) {
                int u=(x-6)/2, v=(y-6)/2;
                int t=cases[i].tiles[2*(v/8)+u/8];
                int idx=0;
                if(cases[i].obj) {
                    int base=0x8000+32*t+2*(v%8);
                    for(int p=3;p>=0;p--)
                        idx=2*idx+((vr[base+(p/2)*16+p%2]>>(7-u%8))&1);
                } else {
                    idx=vr[2*(64*t+8*(v%8)+u%8)+1];
                }
                if(idx || !cases[i].obj) {
                    // OBJ palette 5 is fixed. Map lighting changes throughout
                    // the day, so compare against the guide's daylight set.
                    int off=0x56000+2*idx;
                    int color=cases[i].obj?cg[208+idx]:g_rom[off]+256*g_rom[off+1];
                    expected=0xff000000u;
                    for(int k=0;k<3;k++) {
                        unsigned value=(color>>(5*k))&31;
                        expected|=(value*8+value/4)<<(16-8*k);
                    }
                }
            }
            if(canvas.px[y][x]!=expected) {
                fprintf(stderr,"Map icon %d pixel %d,%d got %08x expected %08x\n",
                        cases[i].id,x,y,(unsigned)canvas.px[y][x],(unsigned)expected);
                return 0;
            }
            compared++;
        }
    }
    fprintf(stderr,"Map icon fidelity passed for 5 images, %u pixels including guards.\n",compared);
    return 1;
}

static GuideCanvas page;
static uint32_t image[424][GD_TW],reference[424][GD_TW];
static uint8_t before[sizeof g_wram];
static void validate_scroll(void) {
    int flags=0;
    PauseMenu menu={.pw=488,.ph=420,.page=PM_REP,.type=-1,.hover=-1};
    for(int off=0;off<=BOOK_END;off++) {
        pm_scroll(&menu,off);
        pm_paint(&menu,&page);
        assert(!page.clip_top && !page.clip_end);
        gd_raster(&page,GD_TW,424,image[0],GD_TW,GD_TW,424);
        if(!off)memcpy(reference,image,sizeof image);
        for(int y=0;y<424;y++) {
            if(y>=67 && y<331)continue;
            // The last position enables the optional story button.
            if(y>=331 && off==BOOK_END)continue;
            assert(!memcmp(image[y],reference[y],sizeof image[y]));
        }
        for(int i=0;i<page.count;i++){
            const GuideLine *l=page.lines+i;
            assert(!strstr(l->s,"  ") && !strstr(l->s,"Galf"));
            assert(gd_measure(l->s,l->size)<=l->limit);
            if(l->clip_end)assert(l->clip_top==67 && l->clip_end==331);
        }
        assert(!memcmp(before,g_wram,sizeof before));
    }
    for(size_t i=0;i<SDL_arraysize(handbook);i++) {
        const BookLine *l=handbook+i;
        if(l->style<=BOOK_MORE)continue;
        assert(i+2<SDL_arraysize(handbook) && l[1].style==BOOK_MORE && l[2].style==BOOK_MORE);
        flags|=1<<(l->style-BOOK_PLACES);
        pm_scroll(&menu,(int)i*BOOK_STEP);pm_paint(&menu,&page);
        int count=l->style==BOOK_PLACES || l->style==BOOK_PARTY?3:2;
        for(int j=0;j<count;j++) {
            int lit=0,x0=25+420*j/count;
            for(int y=77;y<123;y++)for(int x=x0+5;x<x0+51;x++)lit+=page.px[y][x]!=PM_BLUE;
            assert(lit>85);
        }
    }
    assert(flags==31);
    printf("PASS %d scroll positions. Both panel boundaries, natural spacing, spoiler gate and 5 illustrations checked.\n",BOOK_END+1);
}
static void validate_portraits(void) {
    for(int pass=0;pass<2;pass++)for(int id=1;id<=125;id++) {
        int k=pass?126-id:id;
        uint8_t pose[128][128]={{0}};
        assert(book_pose(k,pose));
        const BookPortrait *a=book_portrait(k);
        assert(a && !memcmp(a->px,pose,sizeof pose));
        int sizes[]={23,32,46,128};
        for(int s=0;s<4;s++) {
            int box=sizes[s],ink=0;
            memset(page.px,0,sizeof page.px);
            assert(book_icon(&page,k,4,4,box));
            for(int y=0;y<136;y++)for(int x=0;x<136;x++)if(page.px[y][x]) {
                assert(x>=4 && x<4+box && y>=4 && y<4+box);
                ink++;
            }
            assert(ink>=10);
        }
    }
    assert(class_fit(2)==55 && class_ali(20)==35 && class_ali(38)==55);
    assert(!memcmp(before,g_wram,sizeof before));
    puts("PASS 125 poses in both traversal orders and four box sizes. Knight, Mage and Rock Golem values verified.");
}
int __wrap_headless_run(const Options *o) {
    assert(o->load_state && state_load(o->load_state));
    memcpy(before,g_wram,sizeof before);
    book_labels();gd_prepare();
    assert(verify_map_icons());
    validate_portraits();
    validate_scroll();
    PauseMenu m={.pw=488,.ph=420,.page=PM_REP,.type=-1,.hover=-1,.pos=1};
    int tests=0;
    for(int u=0;u<25;u++)for(int t=0;t<g_wram[0x1603]+2;t++) {
        Forecast f=pm_forecast(u,t);if(!f.lead)continue;
        m.unit=u;m.town=t;pm_paint(&m,&page);
        int matched=0;
        for(int i=0;i<page.count;i++) {
            const GuideLine *l=page.lines+i;
            assert(gd_measure(l->s,l->size)<=l->limit);
            matched+=!strcmp(l->s,"Average ALI");
        }
        assert(matched==1);
        tests++;
    }
    assert(tests && !memcmp(before,g_wram,sizeof before));
    printf("PASS %d populated unit and town previews. Gameplay memory unchanged.\n",tests);
    return 0;
}
