// HD32 controller guide. No game data required. Pass a PNG path to render
// the three user-facing layouts at the same scale as a 4x game window.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include "platform/pad_guide.h"
#include "res/png.h"
static GuideCanvas card,normal;

static void bindings(SDL_GameControllerType t,const char *face,const char *lt,
                     const char *rt,const char *back,const char *start,int south) {
    GuidePad p=guide_layout(t);
    assert(!strcmp(p.lt,lt) && !strcmp(p.rt,rt));
    assert(!strcmp(p.back,back) && !strcmp(p.start,start));
    assert((face && p.face && !strcmp(p.face,face)) || (!face && !p.face));
    assert(pad_south_confirm(t)==south);
    assert((!p.ps && !p.pro) || (p.ps && !strcmp(p.lb,"L1") && !strcmp(p.rb,"R1")) ||
           (p.pro && !strcmp(p.lb,"L") && !strcmp(p.rb,"R")));
    if (p.xbox) assert(!strcmp(p.lb,"LB") && !strcmp(p.rb,"RB"));
    const unsigned expected[SDL_CONTROLLER_BUTTON_MAX]={
        [SDL_CONTROLLER_BUTTON_A]=PAD_PAUSE,
        [SDL_CONTROLLER_BUTTON_BACK]=PAD_SELECT,
        [SDL_CONTROLLER_BUTTON_Y]=PAD_WIDE,
        [SDL_CONTROLLER_BUTTON_LEFTSHOULDER]=PAD_LOAD,
        [SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]=PAD_SAVE,
        [SDL_CONTROLLER_BUTTON_START]=PAD_FULL,
    };
    gd_pad_layout(&normal,t,0,0);
    unsigned tested=0;
    for (int i=0;i<SDL_CONTROLLER_BUTTON_MAX;i++) {
        GamePad pad={.type=t};
        unsigned cmd=0;
        assert(!pad_axis(&pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,8191));
        assert(pad_axis(&pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,8192));
        assert(pad_buttons(&pad,1u<<i,&cmd));
        // Select is delivered only once the left trigger comes up.
        assert(!!pad.select_pending==(i==SDL_CONTROLLER_BUTTON_BACK));
        assert(!(cmd&PAD_MENU));
        if(pad.select_pending)cmd|=PAD_SELECT;
        assert(cmd==expected[i]);
        if (!cmd) {
            // Unassigned chords are inert under either modifier.
            gd_pad_layout(&card,t,pad.buttons,0);
            assert(!memcmp(&card,&normal,sizeof card));
            // Releasing LT first cannot turn an unused chord into a game press.
            pad_axis(&pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,0);
            assert((pad.consumed&(1u<<i)) && !cmd);
            pad_buttons(&pad,0,&cmd);
            assert(!pad.consumed && !cmd);
            GamePad other={.type=t};
            pad_buttons(&other,(1u<<i)|(1u<<SDL_CONTROLLER_BUTTON_GUIDE),&cmd);
            assert(!cmd);
            continue;
        }
        assert(!(tested&cmd));
        tested|=cmd;
        gd_pad_layout(&card,t,pad.buttons,0);
        // The matching row lights up. Exactly one highlighted row, with a
        // different icon on the controller and a chord between the grips.
        int changed=0;
        for (unsigned k=0;k<PAD_SHORTCUT_COUNT;k++) {
            int lit=card.px[58+26*k][326]==0xfffff5a8;
            assert(lit==(expected[i]==pad_shortcuts[k].action));
            changed+=lit;
        }
        assert(changed==1);
        int body=0,chord=0;
        for(int y=42;y<GD_H-12;y++) for(int x=162;x<326;x++)
            if (card.px[y][x]!=normal.px[y][x]) {
                if (y<160) body++;
                else if(y<196) chord++;
                else assert(0);
            }
        assert(body && chord);
        cmd=0;
        assert(!pad_buttons(&pad,1u<<i,&cmd) && !cmd);
        pad_axis(&pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,4096);
        assert(!pad_modifier(&pad) && (pad.consumed&(1u<<i)));
        pad_buttons(&pad,0,&cmd);
        assert(!pad.consumed && !cmd);
    }
    assert(tested==(PAD_LOAD|PAD_SAVE|PAD_WIDE|PAD_FULL|PAD_PAUSE|PAD_SELECT));
    assert(PAD_SHORTCUT_COUNT==6);
    gd_pad_layout(&card,t,~0u,0);
    // Also paint every card and naming context with all buttons up and
    // down. A blocked shortcut must leave the rename layout untouched.
    const int pages[]={
        GUIDE_PLAY,GUIDE_TITLE_NEW,GUIDE_TITLE_BOTH,GUIDE_EDIT,
        GUIDE_EDIT|GUIDE_FIXED,GUIDE_EDIT|GUIDE_UP,GUIDE_DETAIL|GUIDE_FIXED,
        GUIDE_DETAIL|GUIDE_UP,GUIDE_COMMAND,GUIDE_COMMAND|GUIDE_FIXED,
        GUIDE_COMMAND|GUIDE_ALT,GUIDE_HEADER,GUIDE_HEADER|GUIDE_FIXED,
        GUIDE_HEADER|GUIDE_ALT,GUIDE_MEMBER,GUIDE_MEMBER|GUIDE_FIXED,
        GUIDE_MEMBER|GUIDE_ALT,GUIDE_ENEMY,GUIDE_FOCUS,GUIDE_NEW_NAME,
        GUIDE_NEW_NAME|GUIDE_EMPTY,GUIDE_NAME_OK,GUIDE_RENAME,GUIDE_RENAME|GUIDE_EMPTY
    };
    for (unsigned j=0;j<sizeof pages/sizeof *pages;j++) {
        GuideActions a=gd_actions(t,pages[j]);
        assert(a.count<=9 && a.count>0);
        gd_pad_layout(&normal,t,0,pages[j]);
        gd_pad_layout(&card,t,~0u,pages[j]);
        assert(normal.px[3][50]==0xffffffca && card.px[3][50]==0xffffffca);
        if ((pages[j]&GUIDE_PAGE_MASK)==GUIDE_RENAME) {
            for(unsigned i=0;i<PAD_SHORTCUT_COUNT;i++) {
                gd_pad_layout(&card,t,1u<<pad_shortcuts[i].button,pages[j]);
                int active=!!(pad_shortcuts[i].action&(PAD_WIDE|PAD_FULL|PAD_SELECT));
                assert(active==!!memcmp(&normal,&card,sizeof card));
            }
        }
    }
    printf("PASS %s (%s/%s) controller labels and six shortcuts, all other combinations inert, highlights, 24 contexts and rename shortcut limits.\n",p.title,back,start);
}

static void preview(const char *path) {
    const SDL_GameControllerType types[]={SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    enum { PAD=24, W=GD_TW*2+PAD*2, H=3*GD_TH*2+4*PAD };
    static uint32_t out[W*H];
    for (int i=0;i<W*H;i++) out[i]=0x080d25;
    for (int i=0;i<3;i++) {
        gd_pad_layout(&card,types[i],0,0);
        int y0=PAD+(PAD+2*GD_TH)*i;
        static uint32_t img[4*GD_TW*GD_TH];
        gd_raster(&card,GD_TW,GD_TH,img,2*GD_TW,2*GD_TW,2*GD_TH);
        for(int y=0;y<GD_TH*2;y++) for(int x=0;x<GD_TW*2;x++){
            uint32_t pixel=img[y*2*GD_TW+x];
            int k=(y+y0)*W+PAD+x;
            out[k]=gd_mix(out[k],pixel,pixel>>24);
        }
    }
    write_png(path,out,W,H);
}
int main(int argc,char **argv) {
    bindings(SDL_CONTROLLER_TYPE_XBOXONE,"ABXY","LT","RT","VIEW","MENU",1);
    bindings(SDL_CONTROLLER_TYPE_XBOX360,"ABXY","LT","RT","BACK","START",1);
    bindings(SDL_CONTROLLER_TYPE_PS3,NULL,"L2","R2","SELECT","START",1);
    bindings(SDL_CONTROLLER_TYPE_PS4,NULL,"L2","R2","SHARE","OPTIONS",1);
    bindings(SDL_CONTROLLER_TYPE_PS5,NULL,"L2","R2","CREATE","OPTIONS",1);
    bindings(SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,"BAYX","ZL","ZR","-","+",0);
    bindings(SDL_CONTROLLER_TYPE_UNKNOWN,NULL,"LT","RT","BACK","START",0);
    if (argc>1) preview(argv[1]);
    return 0;
}
