// Reuse the virtual controllers, software renderer and pixel comparisons.
#define __wrap_SDL_RenderPresent old_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "game/names.h"
#include "game/name_session.h"

static int expected(const char *card) {
    static const struct { const char *name; int page; } cases[]={
        {"status",GUIDE_EDIT}, {"member",GUIDE_EDIT}, {"top",GUIDE_EDIT|GUIDE_UP},
        {"lord",GUIDE_EDIT|GUIDE_FIXED}, {"info",GUIDE_DETAIL|GUIDE_FIXED},
        {"info1",GUIDE_DETAIL|GUIDE_UP}, {"abilities",GUIDE_DETAIL|GUIDE_UP},
        {"squad",GUIDE_COMMAND|GUIDE_FIXED}, {"squad2",GUIDE_COMMAND},
        {"squad2hover",GUIDE_HEADER}, {"fixedheader",GUIDE_HEADER|GUIDE_FIXED},
        {"member2",GUIDE_MEMBER}, {"cycle2",GUIDE_HEADER|GUIDE_ALT},
        {"terrain",GUIDE_HEADER|GUIDE_ALT}, {"4350",GUIDE_NEW_NAME|GUIDE_EMPTY},
        {"yes",GUIDE_NAME_OK}
    };
    for (unsigned i=0;i<sizeof cases/sizeof *cases;i++)
        if (!strcmp(card,cases[i].name)) return cases[i].page;
    abort();
}

static void verify(SDL_Renderer *r,int page,Uint32 lit) {
    NameCard c;
    int id=page==GUIDE_FOCUS && names_card(&c) ? c.id : -1;
    int actual=guide_page(id);
    if (actual!=page) {
        fprintf(stderr,"case %s, frame %d (%s), page %d expected %d\n",
                getenv("CASE"),steps,ui_owner,actual,page);
        abort();
    }
    guide_inspect_page(r,device,lit,page);
    GuideActions actions=gd_actions(profiles[device].type,page);
    int confirm=profiles[device].south?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
    int cancel=profiles[device].south?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
    assert(actions.count>0 && actions.count<=8);
    for (int i=0;i<actions.count;i++) {
        const GuideRow *row=&actions.row[i];
        if (page&(GUIDE_FIXED|GUIDE_ALT))
            assert(strcmp(row->label,"RENAME") && strcmp(row->label,"FOCUS NAME"));
        if (!strcmp(row->label,"MENU HELP")) assert((page&GUIDE_PAGE_MASK)==GUIDE_COMMAND);
    }
    if ((page&GUIDE_PAGE_MASK)==GUIDE_RENAME) {
        int empty=!!(page&GUIDE_EMPTY);
        assert(actions.count==7+empty);
        assert(actions.row[1].button==confirm && actions.row[2].button==SDL_CONTROLLER_BUTTON_X);
        assert(!strcmp(actions.row[2].label,"ERASE") && actions.row[2].dim==empty);
        if (empty) assert(actions.row[6].button==cancel && !strcmp(actions.row[6].label,"CANCEL"));
        assert(actions.row[3].button==SDL_CONTROLLER_BUTTON_START && actions.row[3].dim==empty);
        assert(actions.row[4].button==SDL_CONTROLLER_BUTTON_BACK && !strcmp(actions.row[4].label,"CANCEL"));
        assert(actions.row[5].button==SDL_CONTROLLER_BUTTON_Y && !strcmp(actions.row[5].label,"ORIGINAL"));
    }
}

// Use exactly the production renderer in both columns. Only draw the
// overlay itself so previews never include save-specific names or assets.
static void preview(const char *path) {
    const int types[]={SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    enum { PAD=24,W=GD_TW*4+PAD*3,H=GD_TH*6+PAD*4 };
    static uint32_t out[W*H];
    static GuideCanvas card;
    for(int i=0;i<W*H;i++) out[i]=0x080d25;
    for(int row=0;row<3;row++) for(int col=0;col<2;col++) {
        gd_pad_layout(&card,types[row],0,col?GUIDE_RENAME:GUIDE_EDIT);
        int x0=PAD+(PAD+2*GD_TW)*col,y0=PAD+(PAD+2*GD_TH)*row;
        static uint32_t img[4*GD_TW*GD_TH];
        gd_raster(&card,GD_TW,GD_TH,img,2*GD_TW,2*GD_TW,2*GD_TH);
        for(int y=0;y<GD_TH*2;y++) for(int x=0;x<GD_TW*2;x++) {
            uint32_t pixel=img[y*2*GD_TW+x];
            int k=(y+y0)*W+x0+x;
            out[k]=gd_mix(out[k],pixel,pixel>>24);
        }
    }
    __real_write_png(path,out,W,H);
}

static void test(SDL_Renderer *r) {
    const char *scene=getenv("CASE");
    const Profile *p=&profiles[device];
    int accept=p->south ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B;
    static NameCard start;
    static int before;
    switch (steps) {
    case 2: before=frames; LT(1); break;
    case 5: assert(frames==before); verify(r,expected(scene),0); LT(0); break;
    case 8:
        guide_inspect(r,-1,0);
        if (!strcmp(scene,"status")) {
            assert(names_card(&start));
            BUTTON(Y,1);
        } else {
            printf("PASS %s guide on %s, matched rendered pixels and closed on release.\n",p->name,scene);
            finish();
        }
        break;
    case 10: BUTTON(Y,0); break;
    case 11: LT(1); break;
    case 14: verify(r,GUIDE_FOCUS,0); LT(0); break;
    case 17: press(accept,1); break;
    case 20: press(accept,0); break;
    case 24: assert(rename_active()); before=frames; LT(1); break;
    case 28: {
        verify(r,GUIDE_RENAME|GUIDE_EMPTY,0);
        SDL_Event e={.type=SDL_TEXTINPUT};
        SDL_strlcpy(e.text.text,"X",sizeof e.text.text);
        assert(SDL_PushEvent(&e)>0);
        break;
    }
    case 30: assert(frames==before && !ram8(0x442)); LT(0); break;
    case 31: {
        assert(frames>before);
        SDL_Event e={.type=SDL_TEXTINPUT};
        SDL_strlcpy(e.text.text,"B",sizeof e.text.text);
        assert(SDL_PushEvent(&e)>0);
        break;
    }
    case 36: assert(ram8(0x442)==1); before=frames; LT(1); break;
    case 37:
        assert(ram8(0x442)==1 && ram8(0x85a)=='B');
        assert(frames==before); verify(r,GUIDE_RENAME,0);
        BUTTON(LEFTSHOULDER,1); BUTTON(RIGHTSHOULDER,1); BUTTON(A,1); break;
    case 40:
        assert(!saves && loads<=1 && frames==before && !g_joy[0]);
        verify(r,GUIDE_RENAME,0);
        BUTTON(LEFTSHOULDER,0); BUTTON(RIGHTSHOULDER,0); BUTTON(A,0); break;
    case 41: BUTTON(Y,1); break;
    case 44: verify(r,GUIDE_RENAME,1u<<SDL_CONTROLLER_BUTTON_Y); LT(0); break;
    case 46: assert(rename_active() && !g_joy[0]); BUTTON(Y,0); break;
    case 50: assert(rename_active()); BUTTON(BACK,1); break;
    case 52: BUTTON(BACK,0); break;
    case 58: {
        NameCard c;
        assert(!rename_active() && names_card(&c) && c.id==start.id && !strcmp(c.name,start.name));
        printf("PASS %s card, focus, empty, live typing, blocked shortcuts, wide, %s cancelled without changing the name.\n",
               p->name,guide_layout(p->type).back);
        if (device==1 && getenv("HD23_PREVIEW")) preview(getenv("HD23_PREVIEW"));
        finish(); break;
    }
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    if(!quit_sent) { test(r); assert(++steps<60); }
    __real_SDL_RenderPresent(r);
}
