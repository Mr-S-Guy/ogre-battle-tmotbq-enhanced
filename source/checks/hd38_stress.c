// Test the real SDL input dispatcher with temporary files and virtual pads.
// The script owns its user directory. Never run directly on a player folder.
#define __wrap_SDL_RenderPresent old_present
#include "hd17.c"
#undef __wrap_SDL_RenderPresent
#include "platform/platform.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "game/orders.h"
#include "game/roster.h"
#include "res/crc32.h"
#include "platform/pause_menu.h"
#include <errno.h>
static int failures, save_calls, load_calls, last_music;
static void check_case(int ok,const char *what) {
    if (!ok) { ++failures; fprintf(stderr,"FAIL %s\n",what); }
}
int __real_history_save(void);
int __wrap_history_save(void) {save_calls++;return __real_history_save();}
int __real_history_load(int);
int __wrap_history_load(int i) {load_calls++;return __real_history_load(i);}
void __real_apu_playback(int,int,int);
void __wrap_apu_playback(int rate,int m,int fx) {
    last_music=m;
    __real_apu_playback(rate,m,fx);
}
SDL_AudioDeviceID __wrap_SDL_OpenAudioDevice(const char *n,int cap,const SDL_AudioSpec *w,SDL_AudioSpec *h,int flags) {
    return 0;
}
static void focus(int on) {
    SDL_Event e={.type=SDL_WINDOWEVENT};
    e.window.event=on ? SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
    focused=on;
    assert(SDL_PushEvent(&e)>0);
}
static void slider(Uint32 type,int x) {
    // The map-days card can push the Sounds panel to the right. Keep the
    // 50% down and 100% motion probes relative to the actual slider.
    PauseMenu m={.page=PM_SOUNDS};
    days_read(&m.days,guide_page(-1));
    pm_dimensions(&m);
    SDL_Rect panel=pm_layout(&m);
    SDL_Event e={.type=type};
    if(type==SDL_MOUSEMOTION){e.motion.x=panel.x+x;e.motion.y=panel.y+62;e.motion.xrel=1;}
    else {e.button.x=panel.x+x;e.button.y=panel.y+62;e.button.button=SDL_BUTTON_LEFT;}
    assert(SDL_PushEvent(&e)>0);
}
static void inactive(void) {
    switch(steps) {
    case 2: key(SDLK_F5);break;
    case 3: assert(save_calls==1);focus(0);BUTTON(A,1);break;
    case 4: check_case(!g_joy[0],"confirm leaked into background game");BUTTON(A,0);LT(1);break;
    case 5: BUTTON(LEFTSHOULDER,1);break;
    case 6: BUTTON(LEFTSHOULDER,0);BUTTON(RIGHTSHOULDER,1);break;
    case 7: BUTTON(RIGHTSHOULDER,0);BUTTON(START,1);break;
    case 8: BUTTON(START,0);LT(0);break;
    case 9: check_case(!load_calls,"background trigger shortcut loaded a state");
        check_case(save_calls==1,"background trigger shortcut rotated the player's states");
        check_case(!fs,"background controller switched display mode");BUTTON(A,1);break;
    case 10:focus(1);break;
    case 11:check_case(!g_joy[0],"Alt-Tab returned with confirm held");BUTTON(A,0);break;
    case 12: BUTTON(A,1);break;
    case 13: check_case(g_joy[0]==(profiles[device].south?0x80:0x8000),"fresh input after focus return");
        BUTTON(A,0);break;
    case 14:LT(1);break;
    case 15:BUTTON(RIGHTSHOULDER,1);break;
    case 16:BUTTON(RIGHTSHOULDER,0);LT(0);break;
    case 17:check_case(save_calls==2,"fresh quicksave after focus return");
        if(!failures) printf("PASS %s, focus loss, preserved save and load history, held confirm, fresh input and shortcut.\n",profiles[device].name);
        finish();break;
    }
}
static void dragging(void) {
    switch (steps) {
    case 2:key(SDLK_ESCAPE);key(SDLK_RETURN);break;
    case 3:slider(SDL_MOUSEBUTTONDOWN,110);break; // Music 50
    case 4:focus(0);break;
    case 5:focus(1);break;
    case 6:slider(SDL_MOUSEMOTION,198);break;
    case 7:key(SDLK_ESCAPE);key(SDLK_ESCAPE);break;
    case 8:check_case(last_music==50,"slider stayed attached after Alt-Tab");
        if(!failures) puts("PASS Music remains at 50 percent after Alt-Tab, lost mouse-up and returning motion.");
        finish();break;
    }
}
void __wrap_SDL_RenderPresent(SDL_Renderer *r) {
    __real_SDL_RenderPresent(r);
    if(quit_sent){assert(!failures);return;}
    if(mode==20)inactive();
    if(mode==21)dragging();
    assert(++steps<100);
}
static char path[1250];
enum { MAX_STATE=1<<20 };
static unsigned char copy[MAX_STATE],base[MAX_STATE],named[MAX_STATE];
static int fail_rename;
int __real_rename(const char *from,const char *to);
int __wrap_rename(const char *from,const char *to) {
    if (fail_rename>0 && --fail_rename==0) { errno=EACCES;return -1; }
    return __real_rename(from,to);
}
static void replace(size_t n) {
    FILE *f=fopen(path,"wb");assert(f && fwrite(copy,1,n,f)==n && !fclose(f));
}
static size_t getfile(void) {
    FILE *f=fopen(path,"rb");assert(f);size_t n=fread(copy,1,sizeof copy,f);
    assert(n && n<sizeof copy && !fclose(f));return n;
}
static void reject(size_t bytes) {
    replace(bytes);
    g_frame_count=1234;
    char stamp[40];
    assert(history_read(0,stamp,sizeof stamp)==-1 && !history_load(0));
    assert(g_frame_count==1234);
}
static size_t footer(size_t n,int complete) {
    if(complete) {memcpy(copy+n,"HD38SAVE",8);n+=8;}
    uint32_t crc=crc32_buf(copy,n);
    memcpy(copy+n,"HD30CRC1",8);
    memcpy(copy+n+8,&crc,4);
    return n+12;
}
static void integrity(void) {
    // Old tools wrote a fixed block and any subset of the hint, roster
    // pick and name extensions. HD30-37 manual saves then appended a CRC.
    g_frame_count=4321;
    move_hint_seen=0;
    paths_user_file(path,sizeof path,"ogre.state");
    assert(state_save(path));
    size_t floor=getfile();memcpy(base,copy,floor);
    assert(names_set(5,"ECHO"));
    assert(state_save(path));
    size_t extra=getfile()-floor;
    assert(extra>8 && names_state_bytes(copy+floor,extra)==extra);
    memcpy(named,copy+floor,extra);names_new_game();
    assert(history_save());size_t n=getfile();
    assert(n==floor+20);
    int broken=0,good=0;
    for(unsigned f=0;f<8;f++) {
        memcpy(copy,base,floor);n=floor;
        if(f&1){memcpy(copy+n,"HD9MOVE",8);n+=8;}
        if(f&2){memcpy(copy+n,"HD12PICK",8);n+=8;memset(copy+n,0,5);n+=5;}
        if(f&4){memcpy(copy+n,named,extra);n+=extra;}
        for(int v=0;v<3;v++) {
            size_t bytes=v?footer(n,v==2):n;
            replace(bytes);g_frame_count=0;
            uint8_t c;
            char stamp[40];
            assert(history_read(0,stamp,sizeof stamp)==1 && history_load(0));
            assert(g_frame_count==4321 && move_hint_seen==(f&1));
            assert(!!names_try(5*NICK_STRIDE,&c)==!!(f&4));
            good++;
            if (v) {
                // Flip a bit at every footer position and truncate at
                // every interior byte. Removing the whole suffix exactly
                // is indistinguishable from a real pre-CRC save.
                for(size_t j=n;j<bytes;j++) {
                    copy[j]^=1;reject(bytes);copy[j]^=1;broken++;
                    if(j!=n) {reject(j);broken++;}
                }
                copy[floor-200]^=1;reject(bytes);copy[floor-200]^=1;broken++;
            }
            if(n>floor) {reject(n-1);broken++;}
            copy[bytes]=17;reject(bytes+1);broken++;
        }
    }
    assert(good==24);
    printf("PASS %d valid save layouts from legacy through HD38 and %d rejected damage cases, including footer cuts, missing bytes and bad checksums.\n",good,broken);
}
static void slotfile(int k) {
    char buf[30];
    if(k)snprintf(buf,sizeof buf,"ogre.state.%d",k);
    else strcpy(buf,"ogre.state");
    paths_user_file(path,sizeof path,buf);
}
static void gaps(void) {
    int rollback=0;
    for(int mask=0;mask<32;mask++) {
        int count=0,moves=1,old[5];
        for(int k=0;k<5;k++) {
            slotfile(k);
            if(mask&(1<<k)) {
                if(k!=count+1)moves++;
                old[count++]=k;
                g_frame_count=300-k;assert(state_save(path));
            } else remove(path);
        }
        for(int at=1;at<=moves;at++) {
            fail_rename=at;assert(!history_save() && !fail_rename);
            for(int k=0;k<5;k++) {
                int ok=history_load(k);
                assert(!!ok==!!(mask&(1<<k)));
                if(ok)assert(g_frame_count==300-k);
            }
            rollback++;
        }
        g_frame_count=301;
        assert(history_save() && history_load(0) && g_frame_count==301);
        for(int k=1;k<5;k++) {
            assert(!!history_load(k)==(k<=count));
            if(k<=count)assert(g_frame_count==300-old[k-1]);
        }
    }
    printf("PASS all 32 occupied and empty slot patterns and %d injected file move failures. Each failed move restored the original history.\n",rollback);
}
static void names(void) {
    assert(names_allowed(5));
    // Keep the same SRAM content before and after a nickname-only edit.
    cpu.d=0;g_wram[0]=66;g_wram[1]=0;g_sram[2]=64;g_sram[3]=0;
    paths_user_file(path,sizeof path,"before.state");
    assert(state_save(path) && history_save());
    assert(names_set(5,"TEST"));names_save_slot(0);names_new_game();names_load_slot(0);
    uint8_t c;
    assert(names_try(5*NICK_STRIDE,&c) && c=='T');
    assert(state_load(path));
    names_load_slot(0);
    assert(names_try(5*NICK_STRIDE,&c) && c=='T');
    assert(history_load(0));names_load_slot(0);
    assert(!names_try(5*NICK_STRIDE,&c));
    puts("PASS legacy untagged states preserve names. A newer explicit empty snapshot correctly restores a pre-edit Continue slot.");
}
static void class_input(void) {
    // A controller can report a direction and confirm in one poll.
    // The resulting branch must belong to the class shown on the card.
    static const unsigned motion[]={0x800,0x400,0x100,0x200,0xa00,0x900,0x600,0x500};
    PauseMenu m={.open=1,.type=SDL_CONTROLLER_TYPE_XBOXONE};
    int bad=0,absent=0,total=0;
    for(int id=1;id<=125;id++) for(int d=0;d<8;d++) {
        pm_page(&m,PM_CLASSES);pm_choose_class(&m,id);
        pm_nav(&m,motion[d]|0x80);
        int choices[8],n=book_targets(m.book_index,choices);
        if(m.branch>=n)bad++;
        if(m.branch<0 && n)absent++;
        if(m.branch>=0 && m.branch<n) {
            int target=choices[m.branch];
            pm_nav(&m,0x80);assert(m.book_index==target);
        }
        total++;
    }
    if(bad || absent)fprintf(stderr,"FAIL %d unreachable branches and %d missed confirms out of %d\n",bad,absent,total);
    else printf("PASS %d simultaneous controller direction and confirm combinations across 125 class cards.\n",total);
    failures+=bad+absent;
}
// Exercise input using the rectangles constructed by each real menu paint.
// Geometry is in logical game coordinates, as after SDL viewport conversion.
static void repaint(PauseMenu *m) {
    static GuideCanvas canvas;
    assert(m->open && m->page>=0 && m->page<=PM_QUIT);
    pm_dimensions(m);
    pm_paint(m,&canvas);
    assert(m->hits && m->hits<(int)SDL_arraysize(m->hit));
}
static void press_zone(PauseMenu *m,int action) {
    for(int i=0;i<m->hits;i++)if(m->hit[i].action==action) {
        SDL_Rect r=m->hit[i].rect;
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
        e.button.button=SDL_BUTTON_LEFT;
        SDL_Rect panel=pm_layout(m);
        e.button.x=panel.x+(r.x+r.w/2)*panel.w/(m->pw+4);
        e.button.y=panel.y+(r.y+r.h/2)*panel.h/(m->ph+4);
        pm_event(m,&e,1);
        e.type=SDL_MOUSEBUTTONUP;
        pm_event(m,&e,1);
        return;
    }
    fprintf(stderr,"no hot zone for page %d, control %d\n",m->page,action);
    abort();
}
static void matrix(void) {
    PauseMenu m={0};
    pm_init(&m);
    m.open=1;
    uint8_t original[5];memcpy(original,g_wram+0x1659,sizeof original);
    int classes=0,paths=0,sliders=0,profiles_seen=0,speed=0,guides=0;
    for(int wide=0;wide<=1;wide++) {
        ui_change_margin(wide?71:0);
        for(int profile=-1;profile<7;profile++) {
            m.type=profile<0?-1:profiles[profile].type;
            m.context=GUIDE_PLAY;
            for(int page=1;page<=PM_QUIT;page++) {
                pm_page(&m,PM_HOME);repaint(&m);
                press_zone(&m,page-1);assert(m.page==page);
                repaint(&m);
                if(page==PM_QUIT) {
                    assert(m.row==1 && !m.quit);
                    press_zone(&m,1);assert(m.page==PM_HOME && !m.quit);
                    repaint(&m);press_zone(&m,PM_QUIT-1);repaint(&m);
                    pm_nav(&m,0x200);assert(m.row==0);
                    pm_go(&m,PM_BACK);
                } else press_zone(&m,PM_BACK);
                assert(m.open && m.page==PM_HOME && m.row==page-1 && !m.quit);
                profiles_seen++;
            }
            pm_page(&m,PM_CONTROLS);
            for(int ctx=0;ctx<GUIDE_PAGE_COUNT;ctx++) {
                m.context=ctx;m.pos=0;repaint(&m);
                pm_nav(&m,0x100);assert(m.pos==1);
                pm_nav(&m,0x200);assert(m.pos==0);
                int last=pm_tabs(&m,NULL)-1;
                press_zone(&m,PM_TAB+last);assert(m.pos==last);
                pm_nav(&m,0x10);assert(m.pos==0);
                guides++;
            }
            pm_page(&m,PM_REP);
            pm_scroll(&m,BOOK_END);
            pm_nav(&m,0x40);assert(m.reveal);
            pm_go(&m,PM_BACK);assert(!m.reveal && m.page==PM_REP);
            pm_nav(&m,0x80);assert(m.pos);
            pm_nav(&m,0x400);pm_nav(&m,0x100);
            pm_go(&m,PM_BACK);assert(m.page==PM_REP && !m.pos);
            pm_go(&m,PM_BACK);assert(m.page==PM_HOME);
        }
        m.type=-1;
        pm_page(&m,PM_SOUNDS);repaint(&m);
        for(int i=0;i<2;i++)for(int p=0;p<=176;p++) {
            int other=m.values[1-i];
            SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
            e.button.button=SDL_BUTTON_LEFT;
            e.button.x=pm_left(&m)+22+p;
            e.button.y=pm_top(&m)+62+i*51;
            pm_event(&m,&e,1);assert(m.drag==i+1);
            e.type=SDL_MOUSEBUTTONUP;pm_event(&m,&e,1);
            assert(m.values[i]==p*100/176 && m.values[1-i]==other && !m.drag);
            sliders++;
        }
        pm_page(&m,PM_SPEED);repaint(&m);
        for(int i=0;i<2;i++)for(int j=1;j<=4;j++)for(int k=1;k<=4;k++)for(int keytype=0;keytype<3;keytype++) {
            m.values[2]=j;m.values[3]=k;
            m.row=i;int other=m.values[3-i];
            for(int val=0;val<4;val++) {
                if(!keytype)press_zone(&m,PM_VALUE+4*i+val);
                else {
                    SDL_Event e={.type=SDL_KEYDOWN};
                    e.key.keysym.sym=(keytype==1?SDLK_1:SDLK_KP_1)+val;
                    pm_event(&m,&e,0);
                }
                assert(m.values[2+i]==val+1 && m.values[3-i]==other);
                assert(!memcmp(original,g_wram+0x1659,5));speed++;
            }
        }
        pm_page(&m,PM_CLASSES);
        for(int id=1;id<=125;id++) {
            pm_choose_class(&m,id);
            SDL_Event e={.type=SDL_MOUSEWHEEL};
            int d=id>62?100:-100;
            e.wheel.y=d;pm_event(&m,&e,1);pm_event(&m,&e,1);
            assert(m.book_index==id && m.book_top==(d<0?117:1));
            repaint(&m);
            int target=m.book_top+(id%9);
            press_zone(&m,id%9);
            assert(m.book_index==target);
            int choices[8],size=book_targets(id,choices);
            for(int i=0;i<size;i++) {
                pm_choose_class(&m,id);repaint(&m);press_zone(&m,PM_NODE+i);
                assert(m.book_index==choices[i]);paths++;
            }
            classes++;
        }
    }
    printf("PASS %d menu page visits and %d control-guide renders across eight input profiles and two widths, including one-layer back and Quit cancellation.\n",profiles_seen,guides);
    printf("PASS %d sound slider positions and %d speed selections, original Options unchanged.\n",sliders,speed);
    printf("PASS %d pinned class cards and %d class paths clicked with the original and expanded viewports.\n",classes,paths);
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && state_load(o->load_state));
    class_input();matrix();
    integrity();gaps();names_new_game();names();
    return failures?1:0;
}
