// Integration checks. Run against the player's local game in a throwaway user folder.
#define __wrap_SDL_RenderPresent legacy_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include <sys/stat.h>

static void capture(SDL_Renderer *r,const char *name) {
    if(!getenv("SHOTS"))return;
    int w,h;SDL_GetRendererOutputSize(r,&w,&h);
    Uint32 *p=malloc((size_t)w*h*4);
    assert(p && !SDL_RenderReadPixels(r,NULL,SDL_PIXELFORMAT_ARGB8888,p,w*4));
    char path[1250];snprintf(path,sizeof path,"%s/%s.png",getenv("SHOTS"),name);
    __real_write_png(path,p,w,h);free(p);
}
static void saved_games(void) {
    char path[1250],time[60];
    uint32_t old=g_frame_count;
    for(int i=0;i<7;i++){g_frame_count=old+i;assert(history_save());}
    for(int i=0;i<5;i++) {
        assert(history_read(i,time,sizeof time)==1 && history_load(i));
        assert(g_frame_count==old+6-i);
    }
    paths_user_file(path,sizeof path,"ogre.state.tmp");
    assert(!mkdir(path,0700));
    assert(!history_save());
    remove(path);
    assert(history_load(0) && g_frame_count==old+6);
    paths_user_file(path,sizeof path,"bad.state");
    FILE *f=fopen(path,"wb");assert(f);
    fputs("OGRS0001broken",f);fclose(f);
    assert(!state_load(path) && g_frame_count==old+6);
    assert(!history_load(5));
    paths_user_file(path,sizeof path,"ogre.state.4");
    FILE *corrupt=fopen(path,"r+b");
    assert(corrupt && !fseek(corrupt,4096,SEEK_SET));
    int oldbyte=getc(corrupt);
    assert(!fseek(corrupt,4096,SEEK_SET) && putc(oldbyte^1,corrupt)!=EOF);
    assert(!fclose(corrupt));
    assert(!history_load(4) && g_frame_count==old+6);
    puts("PASS 7 writes, latest 5 kept in order, failed write, truncation and checksum rejection");
}
static int has_text(const GuideCanvas *c,const char *needle) {
    for(int k=0;k<c->count;k++)if(strstr(c->lines[k].s,needle))return 1;
    return 0;
}
// Exercise the actual labels drawn on the pause menu, with the same screen
// open while switching devices. Keep the expected button legends independent.
static void menu_hints(void) {
    static GuideCanvas canvas;
    static const struct {
        int type;
        const char *browse, *close, *cancel, *cycle, *detail, *accept, *parent;
    } inputs[]={
        {-1,"Q / E","Esc","Z","1-4","R","Enter","F"},
        {SDL_CONTROLLER_TYPE_XBOX360,"LB / RB","BACK","B","RT","Y","A","X"},
        {SDL_CONTROLLER_TYPE_XBOXONE,"LB / RB","VIEW","B","RT","Y","A","X"},
        {SDL_CONTROLLER_TYPE_PS3,"L1 / R1","SELECT","Circle","R2","Triangle","Cross","Square"},
        {SDL_CONTROLLER_TYPE_PS4,"L1 / R1","SHARE","Circle","R2","Triangle","Cross","Square"},
        {SDL_CONTROLLER_TYPE_PS5,"L1 / R1","CREATE","Circle","R2","Triangle","Cross","Square"},
        {SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,"L / R","Minus","B","ZR","X","A","Y"},
        {SDL_CONTROLLER_TYPE_UNKNOWN,"LB / RB","BACK","Bottom","RT","Top","Right","Left"}
    };
    PauseMenu m={0};pm_init(&m);m.pw=488;m.open=1;
    for(size_t i=0;i<SDL_arraysize(inputs);i++) {
        char want[128];
        m.type=inputs[i].type;m.ph=340;m.context=GUIDE_PLAY;
        pm_page(&m,PM_CONTROLS);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s change tabs.",inputs[i].browse);
        assert(has_text(&canvas,want) && has_text(&canvas,"Now") && has_text(&canvas,"Naming"));
        assert(!has_text(&canvas,"M4") && !has_text(&canvas,"M5"));
        assert(has_text(&canvas,m.type<0?"Esc or Z goes back.":"goes back."));
        assert(pm_tabs(&m,NULL)==5);
        for(int tab=0;tab<5;tab++){
            pm_go(&m,PM_TAB+tab);pm_paint(&m,&canvas);
            assert(m.pos==tab);
        }
        pm_flip(&m,1);assert(m.pos==0);
        pm_nav(&m,0x80);assert(m.pos==1);
        pm_nav(&m,0x20);assert(!m.pos);
        pm_nav(&m,0x8000);assert(m.page==PM_HOME);
        m.ph=320;
        pm_page(&m,PM_SOUNDS);pm_paint(&m,&canvas);
        assert(has_text(&canvas,m.type<0?"Drag the gem":"choose a bar"));
        pm_page(&m,PM_SPEED);pm_paint(&m,&canvas);
        assert(has_text(&canvas,inputs[i].cycle));
        m.ph=420;
        pm_page(&m,PM_REP);pm_scroll(&m,BOOK_END);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"Show examples   /   %s",inputs[i].detail);
        assert(has_text(&canvas,want));
        pm_page(&m,PM_CLASSES);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s stats",inputs[i].detail);
        assert(has_text(&canvas,want));
        pm_nav(&m,0x80);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s follows it. %s returns to the list.",
                 inputs[i].accept,inputs[i].cancel);
        assert(has_text(&canvas,want));
        pm_nav(&m,0x80);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s parent",inputs[i].parent);
        assert(has_text(&canvas,want));
        pm_nav(&m,0x4000);assert(m.book_index==1);
        pm_nav(&m,0x40);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s opens Bonuses. %s skip four classes.",
                 inputs[i].detail,inputs[i].browse);
        assert(has_text(&canvas,want));
        pm_nav(&m,0x40);pm_paint(&m,&canvas);
        snprintf(want,sizeof want,"%s returns to Paths.",inputs[i].detail);
        assert(m.detail==2 && has_text(&canvas,want));
        pm_go(&m,PM_BACK);assert(m.page==PM_CLASSES && !m.detail);
        pm_go(&m,PM_BACK);assert(m.page==PM_HOME && m.open);
    }
    puts("PASS Controls, Sounds, Speed, Reputation and Classes prompts on all eight input profiles.");
}
static void cards(void) {
    menu_hints();
    static GuideCanvas canvas;
    PauseMenu menu={0};
    pm_init(&menu);
    menu.pw=488;menu.ph=420;pm_page(&menu,PM_CLASSES);
    int art=0,edges=0;
    for(int id=1;id<=125;id++) {
        pm_choose_class(&menu,id);menu.detail=0;pm_paint(&menu,&canvas);
        menu.detail=1;pm_paint(&menu,&canvas);
        int a[8],n=book_targets(id,a);
        for(int k=0;k<n;k++)assert(a[k]>=1 && a[k]<=77);
        edges+=n;
        art+=book_icon(&canvas,id,0,0,128);
        if(id==1)assert(n==7 && a[0]==2 && a[6]==19);
        if(id==56)assert(n==1 && a[0]==57);
        assert(!strchr(book_names[id],'{') && !strstr(book_names[id],"Class "));
    }
    printf("PASS %d paths, 125 cards, %d sprites\n",edges,art);
    pm_page(&menu,PM_REP);
    assert(art==125);
    pm_scroll(&menu,BOOK_END);
    pm_paint(&menu,&canvas);
    assert(has_text(&canvas,"Spoiler warning") && !has_text(&canvas,"Galf"));
    pm_nav(&menu,0x80);
    assert(menu.pos && !menu.reveal);
    pm_nav(&menu,0x8000);
    assert(!menu.pos && menu.scroll==BOOK_END);
    pm_nav(&menu,0x40);
    pm_paint(&menu,&canvas);
    assert(has_text(&canvas,"Galf"));
    pm_page(&menu,PM_HOME);
    pm_paint(&menu,&canvas);
    assert(!menu.reveal && !has_text(&canvas,"Galf") && !has_text(&canvas,"ALI"));
    pm_page(&menu,PM_REP);
    for (int i=0;i<120;i++) {
        pm_paint(&menu,&canvas);
        assert(!has_text(&canvas,"Galf"));pm_nav(&menu,0x400);
    }
    assert(menu.scroll==BOOK_END);
    pm_nav(&menu,0x40);assert(menu.reveal);
    pm_nav(&menu,0x800);assert(!menu.reveal && menu.scroll==BOOK_END-BOOK_STEP);
    SDL_Event wheel={.type=SDL_MOUSEWHEEL};
    wheel.wheel.y=1;pm_event(&menu,&wheel,1);assert(menu.scroll==BOOK_END-3*BOOK_STEP);
    wheel.wheel.direction=SDL_MOUSEWHEEL_FLIPPED;
    pm_event(&menu,&wheel,1);assert(menu.scroll==BOOK_END-BOOK_STEP);
    pm_paint(&menu,&canvas);
    SDL_Event click={.type=SDL_MOUSEBUTTONDOWN};
    click.button.button=SDL_BUTTON_LEFT;
    click.button.x=pm_left(&menu)+230;click.button.y=pm_top(&menu)+35;
    pm_event(&menu,&click,1);assert(!menu.scroll && menu.drag==3);
    SDL_Event move={.type=SDL_MOUSEMOTION};
    move.motion.x=click.button.x;move.motion.y=pm_top(&menu)+180;
    pm_event(&menu,&move,1);assert(menu.scroll==BOOK_END);
    click.type=SDL_MOUSEBUTTONUP;pm_event(&menu,&click,1);assert(!menu.drag);
    pm_page(&menu,PM_CLASSES);
    pm_go(&menu,1); // Knight
    for(int row=1;row<=117;row++) {
        assert(menu.book_index==2 && menu.book_top==row);
        pm_event(&menu,&wheel,1);
    }
    assert(menu.book_index==2 && menu.book_top==117);
    pm_paint(&menu,&canvas);
    click.type=SDL_MOUSEBUTTONDOWN;click.button.x=pm_left(&menu)+82;
    click.button.y=pm_top(&menu)+36;pm_event(&menu,&click,1);
    assert(menu.book_index==2 && menu.book_top==1 && menu.drag==3);
    move.motion.x=click.button.x;pm_event(&menu,&move,1);
    assert(menu.book_index==2 && menu.book_top==117);
    click.type=SDL_MOUSEBUTTONUP;pm_event(&menu,&click,1);
    SDL_Event k={.type=SDL_KEYDOWN};
    k.key.keysym.sym=SDLK_HOME;pm_event(&menu,&k,0);
    assert(menu.book_index==2 && menu.book_top==1);
    k.key.keysym.sym=SDLK_PAGEDOWN;
    for(int i=0;i<10;i++)pm_event(&menu,&k,0);
    assert(menu.book_index==2 && menu.book_focus==41);
    k.key.keysym.sym=SDLK_RETURN;pm_event(&menu,&k,0);assert(menu.book_index==41);
    k.key.keysym.sym=SDLK_END;pm_event(&menu,&k,0);
    assert(menu.book_index==41 && menu.book_top==117);
    pm_paint(&menu,&canvas);
    click.type=SDL_MOUSEBUTTONDOWN;click.button.x=pm_left(&menu)+33;
    click.button.y=pm_top(&menu)+41;
    pm_event(&menu,&click,1);assert(menu.book_index==117);
    pm_nav(&menu,0x400);assert(menu.book_index==118);
    puts("PASS reader, spoiler opt-in, pinned card with wheel, rail and keyboard, explicit selection and pad input");
    unsigned char memory[5];memcpy(memory,g_wram+0x1659,5);
    int live=guide_live;
    for(int opt=0;opt<2;opt++) {
        guide_live=opt?GUIDE_MAP_OPTION:GUIDE_OPTION;
        assert(pm_scene()==0);
        for(int r=0;r<3;r++) {
            g_wram[0x165b]=r;g_wram[0x165c]=2-r;
            unsigned char original[5];memcpy(original,g_wram+0x1659,5);
            pm_page(&menu,PM_SPEED);
            for(int j=0;j<2;j++){
                menu.row=j;
                for(int v=1;v<=4;v++){
                    SDL_Event keypress={.type=SDL_KEYDOWN};keypress.key.keysym.sym=SDLK_1+v-1;
                    pm_event(&menu,&keypress,0);
                    assert(menu.values[2+j]==v);
                    pm_flip(&menu,1);
                    pm_go(&menu,PM_VALUE+4*j+v-1);
                    pm_rate(&menu,0);
                    assert(!memcmp(original,g_wram+0x1659,5));
                }
            }
        }
    }
    guide_live=live;memcpy(g_wram+0x1659,memory,5);
    puts("PASS both original Options panels at 1x, five original values unchanged");
    for(int i=0;i<GUIDE_PAGE_COUNT;i++) {
        gd_keyboard_layout(&canvas,i);
        assert(!has_text(&canvas,"Galf") && !has_text(&canvas,"Liberation preview"));
        gd_pad_layout(&canvas,SDL_CONTROLLER_TYPE_XBOXONE,0,i);
        gd_pad_layout(&canvas,SDL_CONTROLLER_TYPE_PS5,0,i);
        gd_pad_layout(&canvas,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,0,i);
        assert(!has_text(&canvas,"Galf") && !has_text(&canvas,"Liberation preview"));
    }
}
static void check_menu(SDL_Renderer *r) {
    static int before;
    if(steps>3 && steps<22)assert(frames==before);
    switch(steps) {
    case 1: cards();break;
    case 3: capture(r,"map");before=frames;key(SDLK_ESCAPE);break;
    case 4: capture(r,"pause");key(SDLK_RETURN);break;
    case 5: capture(r,"vol");key(SDLK_LEFT);key(SDLK_DOWN);key(SDLK_LEFT);key(SDLK_LEFT);break;
    case 6: capture(r,"adjust");key(SDLK_z);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 7: capture(r,"keys");BUTTON(DPAD_RIGHT,1);break;
    case 8: capture(r,"pad");BUTTON(DPAD_RIGHT,0);break;
    case 9: key(SDLK_z);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 10: key(SDLK_RETURN);break;
    case 11: capture(r,"history");key(SDLK_z);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 12: capture(r,"rep");key(SDLK_RIGHT);break;
    case 13: capture(r,"town");for(int i=0;i<4;i++)key(SDLK_RIGHT);break;
    case 14: capture(r,"ali");key(SDLK_z);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 15: capture(r,"class");key(SDLK_RETURN);key(SDLK_RETURN);break;
    case 16: capture(r,"knight");key(SDLK_DOWN);break;
    case 17: capture(r,"paladin");key(SDLK_z);key(SDLK_UP);key(SDLK_UP);key(SDLK_RETURN);break;
    case 18: key(SDLK_3);key(SDLK_DOWN);key(SDLK_4);break;
    case 19: capture(r,"speed");key(SDLK_z);for(int k=0;k<4;k++)key(SDLK_UP);key(SDLK_RETURN);break;
    case 20: capture(r,"quit");key(SDLK_RETURN);break;
    case 21: capture(r,"no");key(SDLK_ESCAPE);break;
    case 22: assert(frames==before+3);key(SDLK_p);break;
    case 23: before=frames;key(SDLK_ESCAPE);break;
    case 24: key(SDLK_ESCAPE);break;
    case 25: assert(frames==before);key(SDLK_p);break;
    case 26: assert(frames==before+3); key(SDLK_1);break;
    case 27: assert(frames==before+4);RT(1);break;
    case 28: assert(frames==before+6);break;
    case 29: assert(frames==before+8);RT(0);break;
    case 30: assert(frames==before+10);RT(1);break;
    case 31: assert(frames==before+13);RT(0);break;
    case 32: RT(1);break;
    case 33: assert(frames==before+20);RT(0);break;
    case 34: RT(1);break;
    case 35: assert(frames==before+25);RT(0);BUTTON(BACK,1);break;
    case 36: assert(frames==before+25);capture(r,"menu_button");BUTTON(BACK,0);break;
    case 37: assert(frames==before+25);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 38: key(SDLK_DOWN);key(SDLK_RETURN);break;
    case 39: assert(frames>before+25);saved_games();key(SDLK_ESCAPE);key(SDLK_UP);key(SDLK_RETURN);break;
    case 40: key(SDLK_LEFT);key(SDLK_RETURN);puts("PASS modal pause and resume, RT cycle and dedicated menu button, load and Quit");break;
    default:if(steps>41)abort();
    }
}
static void pointer_event(int type,int x,int y,int button) {
    SDL_Event e={.type=type};
    if(type==SDL_MOUSEMOTION) {
        e.motion.x=x+ui_margin;e.motion.y=y;e.motion.xrel=5;
    } else {
        e.button.x=x+ui_margin;e.button.y=y;e.button.button=button;
    }
    assert(SDL_PushEvent(&e)>0);
}
static void pick(int x,int y) {
    pointer_event(SDL_MOUSEBUTTONDOWN,x,y,1);pointer_event(SDL_MOUSEBUTTONUP,x,y,1);
}
static void mouse_menu(SDL_Renderer *r) {
    static int before;
    if(steps>2 && steps<19)assert(frames==before);
    switch(steps) {
        case 2: before=frames;key(SDLK_ESCAPE);break;
        case 3: pick(75,101);break; // Sounds
        case 4: pointer_event(SDL_MOUSEBUTTONDOWN,31,94,1);break;
        case 5: pointer_event(SDL_MOUSEMOTION,116,94,0);break;
        case 6: pointer_event(SDL_MOUSEBUTTONUP,116,94,1);pick(28,145);break;
        case 7: capture(r,"mousevol");pick(227,48);break;
        case 8: pick(181,108);break; // Reputation
        case 9: key(SDLK_DOWN);break;
        case 10: capture(r,"liberate");pick(181,192);break;
        case 11: capture(r,"forecast");pick(222,85);break;
        case 12: capture(r,"nexttown");pick(225,24);key(SDLK_z);break;
        case 13: pick(181,125);break; // Classes
        case 14: pick(155,135);break; // Knight
        case 15: capture(r,"branch");key(SDLK_F8);break;
        case 16: capture(r,"original");key(SDLK_F8);break;
        case 17: capture(r,"wide");key(SDLK_r);break;
        case 18: capture(r,"stats");key(SDLK_ESCAPE);break;
        case 19: assert(frames==before);key(SDLK_ESCAPE);break;
        case 20: assert(frames==before);key(SDLK_ESCAPE);break;
        case 21: {
            PauseMenu m={0};pm_init(&m);
            printf("Drag levels %d %d\n",m.values[0],m.values[1]);
            assert(m.values[0]==50 && !m.values[1] && frames==before+1);
            key(SDLK_F5);break;
        }
        case 22: key(SDLK_F7);break;
        case 23: assert(frames==before+3);
            pointer_event(SDL_MOUSEBUTTONDOWN,128,90,SDL_BUTTON_X1);
            pointer_event(SDL_MOUSEBUTTONUP,128,90,SDL_BUTTON_X1);
            pointer_event(SDL_MOUSEBUTTONDOWN,128,90,SDL_BUTTON_X2);
            pointer_event(SDL_MOUSEBUTTONUP,128,90,SDL_BUTTON_X2);
            break;
        case 24: assert(frames==before+4);puts("PASS Esc one layer at a time, both side buttons ignored");puts("PASS mouse input, modal F8, settings reload");finish();break;
        default:break;
    }
}

void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    ++steps;
    if(getenv("SHOTS"))fprintf(stderr,"test %d game %d clock %u margin %d\n",steps,frames,g_frame_count,ui_margin);
    if(getenv("MOUSE"))mouse_menu(r);
    else if(getenv("FIGHT")) {
        if(steps==2)key(SDLK_4);
        if(steps==4){assert(frames==10);capture(r,"battle");finish();}
    } else check_menu(r);
}
// Block the wall-clock device to keep render captures from triggering
// HD29's intentional late-presentation recovery in the scripted tests.
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *name,int iscapture,const SDL_AudioSpec *want,SDL_AudioSpec *have,int flags) {
    return 0;
}
