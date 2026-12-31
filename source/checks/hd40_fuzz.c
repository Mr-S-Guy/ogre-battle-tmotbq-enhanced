// Deterministic frontend and roster stress. Headless, using a generated
// checkpoint and fresh temporary directories. The randomized labels and
// roster are test data. These are interactions with the production code
// below SDL device polling, not claims about physical gamepads or displays.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "core/cpu.h"
#include "core/hooks.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"

static uint32_t random_state, start_seed, op;
static int action, subject;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"FAIL %s line %d seed %08x step %u subject %d action %d: %s\n", \
            getenv("FUZZ_MODE"),__LINE__,start_seed,op,subject,action,#expr);abort(); \
} } while(0)
static unsigned rng(unsigned n) {
    uint32_t x=random_state;
    x^=x<<13;x^=x>>17;x^=x<<5;
    random_state=x;
    return (uint64_t)x*n>>32;
}
static int clamp(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static void set_word(int off,unsigned x) {g_wram[off]=x;g_wram[off+1]=x>>8;}
static const int pad_types[]={-1,SDL_CONTROLLER_TYPE_XBOX360,SDL_CONTROLLER_TYPE_XBOXONE,
    SDL_CONTROLLER_TYPE_PS3,SDL_CONTROLLER_TYPE_PS4,SDL_CONTROLLER_TYPE_PS5,
    SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,SDL_CONTROLLER_TYPE_VIRTUAL};
static unsigned painted,seen[8],tab_ctx[8][GUIDE_PAGE_COUNT],guide_seen[8],
    class_seen[126][3],visits[PM_QUIT+1],slots[STATE_SLOTS],saves,loads,reopens,
    city_draws,examples,attempts[8],quit_yes,quit_no;
static int saved_count;
static void render(PauseMenu *m,int device) {
    static GuideCanvas canvas;
    CHECK(m->open && m->page>=0 && m->page<=PM_QUIT);
    if(!m->dirty && m->type==pad_types[device] && m->hits)return;
    m->type=pad_types[device];
    pm_dimensions(m);
    pm_paint(m,&canvas);m->dirty=0;
    CHECK(m->hits>0 && m->hits<(int)SDL_arraysize(m->hit));
    CHECK(canvas.count>0 && canvas.count<(int)SDL_arraysize(canvas.lines));
    for(int i=0;i<canvas.count;i++) {
        const GuideLine *l=canvas.lines+i;
        CHECK(l->x>=0 && l->x<m->pw && l->y>=0 && l->y<m->ph);
        CHECK(l->size>0 && strlen(l->s)+1<sizeof l->s);
    }
    for(int i=0;i<m->hits;i++) {
        const SDL_Rect *r=&m->hit[i].rect;
        CHECK(r->x>=0 && r->x+r->w<=m->pw && r->w>=2);
        CHECK(r->y>=0 && r->y+r->h<=m->ph && r->h>=2);
        for(int j=0;j<i;j++)CHECK(m->hit[i].action!=m->hit[j].action);
    }
    if(m->page==PM_CONTROLS) {
        seen[device]++;
        if(m->pos==0 && !tab_ctx[device][m->context&GUIDE_PAGE_MASK]++)guide_seen[device]++;
    }
    if(m->page==PM_CLASSES)class_seen[m->book_index][m->detail]++;
    if(m->page==PM_REP) {
        if(m->pos && m->hits>=6)city_draws++;
        if(m->reveal)examples++;
    }
    painted++;
}
static void valid_menu(const PauseMenu *m) {
    CHECK(m->page>=0 && m->page<=PM_QUIT);
    CHECK(m->row>=0 && m->row<((m->page==PM_REP && m->pos)?2:pm_rows((PauseMenu *)m)));
    CHECK(m->home>=0 && m->home<PM_QUIT);
    CHECK(m->branch>=-1);
    CHECK(m->detail>=0 && m->detail<=2);
    CHECK(!m->book_leader || book_can_lead(m->book_leader));
    if(m->branch>=0) {
        int ids[8];CHECK(m->page==PM_CLASSES && !m->detail &&
                         m->branch<book_targets(m->book_index,ids));
    }
    CHECK(!m->reveal || (m->page==PM_REP && !m->pos && m->scroll==BOOK_END));
    CHECK(m->scroll>=0 && m->scroll<=BOOK_END && m->wheel>-1 && m->wheel<1);
    CHECK(m->book_top>=1 && m->book_top<=117 && m->book_index>=1 && m->book_index<=125);
    CHECK(!m->book_focus || (m->book_focus>=m->book_top && m->book_focus<=m->book_top+8));
    CHECK(m->pos>=0 && m->pos<(m->page==PM_CONTROLS?pm_tabs(m,NULL):m->page==PM_REP?2:1));
    CHECK((unsigned)m->unit<25 && (unsigned)m->town<20);
    for(int i=0;i<4;i++) CHECK(i<2?(unsigned)m->values[i]<=100:(unsigned)(m->values[i]-1)<4);
    CHECK(!m->load || (!m->open && m->page==PM_SAVE));
    CHECK(!m->quit || (m->page==PM_QUIT && m->row==0));
    CHECK(m->drag>=0 && m->drag<=4);
    if(m->drag==4)CHECK(m->page==PM_ITEMS && m->items.places);
    if(m->drag)CHECK(m->drag<3 ? m->page==PM_SOUNDS : m->page==PM_CLASSES || m->page==PM_ITEMS || (m->page==PM_REP && !m->pos));
}
static void check_back(const PauseMenu *b,const PauseMenu *m) {
    CHECK(!m->quit && !m->load);
    if(b->page==PM_HOME)CHECK(!m->open);
    else if(b->page==PM_ITEMS && b->items.places)CHECK(m->page==PM_ITEMS && !m->items.places);
    else if(b->page==PM_CLASSES && b->branch>=0)CHECK(m->page==PM_CLASSES && m->branch==-1);
    else if(b->page==PM_CLASSES && b->detail)CHECK(m->page==PM_CLASSES && !m->detail);
    else if(b->page==PM_REP && (b->pos||b->reveal))CHECK(m->page==PM_REP && !m->pos && !m->reveal);
    else CHECK(m->open && m->page==PM_HOME && m->row==b->home);
}
static void mouse(PauseMenu *m,Uint32 type,int x,int y,int button) {
    SDL_Event e={.type=type};
    if(type==SDL_MOUSEMOTION){e.motion.x=x;e.motion.y=y;}
    else {e.button.x=x;e.button.y=y;e.button.button=button;}
    pm_event(m,&e,1);
}
// Probe a random integer in the actual logical rectangle. Parent zones
// can legitimately be covered by child controls (for instance a slider).
static int hit(PauseMenu *m,int k,int hover,int *changed_value) {
    SDL_Rect r=m->hit[k].rect;
    SDL_Rect panel=pm_layout(m);
    int w=m->pw+4,h=m->ph+4;
    int left=(r.x*panel.w+w-1)/w,right=((r.x+r.w)*panel.w+w-1)/w;
    int top=(r.y*panel.h+h-1)/h,bottom=((r.y+r.h)*panel.h+h-1)/h;
    int x=panel.x+left+rng(right-left),y=panel.y+top+rng(bottom-top);
    int px=(x-panel.x)*w/panel.w,py=(y-panel.y)*h/panel.h,a=m->hit[k].action;
    for(int i=k+1;i<m->hits;i++) {
        const SDL_Rect b=m->hit[i].rect;
        if(px>=b.x && px<b.x+b.w && py>=b.y && py<b.y+b.h)a=m->hit[i].action;
    }
    PauseMenu before=*m;
    action=a;
    if(hover){mouse(m,SDL_MOUSEMOTION,x,y,0);CHECK(m->hover==a);return -1;}
    mouse(m,SDL_MOUSEBUTTONDOWN,x,y,SDL_BUTTON_LEFT);
    if(a==PM_SLIDER || a==PM_SLIDER+1) {
        CHECK(m->drag==a-PM_SLIDER+1 && m->values[a-PM_SLIDER]==clamp(px-44,0,352)*100/352);
        *changed_value=a-PM_SLIDER;
    }
    if(a==PM_RAIL) CHECK(m->drag==3);
    if(m->drag) {
        int drag=m->drag;
        for(int i=rng(5);i>0;i--) {
            int tx=rng(336)-40,ty=rng(330)-50;
            mouse(m,SDL_MOUSEMOTION,pm_left(m)+tx,pm_top(m)+ty,0);
            if(drag<=2)CHECK(m->values[drag-1]==clamp(2*tx-44,0,352)*100/352);
            else if(m->page==PM_CLASSES)CHECK(m->book_index==before.book_index);
        }
        if(!rng(5)) {
            SDL_Event drop={.type=SDL_WINDOWEVENT};drop.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
            pm_event(m,&drop,0);CHECK(!m->drag);
        }
    }
    mouse(m,SDL_MOUSEBUTTONUP,x,y,SDL_BUTTON_LEFT);
    CHECK(!m->drag);
    if(a==PM_BACK)check_back(&before,m);
    else if(before.page==PM_HOME)CHECK(a==PM_QUIT?!m->open:m->page==a+1);
    else if(before.page==PM_QUIT)CHECK(a==0?m->quit:m->page==PM_HOME);
    else if(a>=PM_VALUE && a<PM_VALUE+8) {
        *changed_value=2+(a-PM_VALUE)/4;
        CHECK(m->row==*changed_value-2 && m->values[*changed_value]==1+(a-PM_VALUE)%4);
    } else if(before.page==PM_CLASSES) {
        int v=before.book_index,ids[8],n=book_targets(v,ids);
        if(a<9)v=before.book_top+a;
        if(a>=PM_NODE && a<PM_NODE+8){CHECK(a-PM_NODE<n);v=ids[a-PM_NODE];}
        if(a==PM_UP)v=book_parent(v);
        if(a==PM_DETAIL || a==PM_BONUS)CHECK(m->detail!=before.detail);
        if(a==PM_LEADER)CHECK(before.detail==2 && book_can_lead(v) &&
            m->book_leader==(before.book_leader==v?0:v));
        CHECK(m->book_index==v);
    } else if(before.page==PM_CONTROLS)CHECK(m->pos==a-PM_TAB);
    else if(a==PM_PREVIEW) CHECK(m->pos!=before.pos);
    else if(a==PM_REVEAL) CHECK(m->reveal!=before.reveal);
    else if(a==PM_PLAY)CHECK(m->row==1 && m->preview_fx);
    return a;
}
static void key(PauseMenu *m,int code,int repeat) {
    SDL_Event k={.type=SDL_KEYDOWN};
    k.key.keysym.sym=code;k.key.repeat=repeat;
    pm_event(m,&k,0);
}
static void wheel(PauseMenu *m) {
    int dy=(int)rng(7)-3,flip=rng(2);
    if(!dy)dy=1;
    if(!rng(9))dy*=30;
    SDL_Event e={.type=SDL_MOUSEWHEEL};
    e.wheel.y=dy;
    e.wheel.direction=flip?SDL_MOUSEWHEEL_FLIPPED:SDL_MOUSEWHEEL_NORMAL;
    float ticks=dy;
#if SDL_VERSION_ATLEAST(2,0,18)
    if(rng(2))ticks=e.wheel.preciseY=dy/(float)(1+rng(10));
#endif
    int before=m->book_index,top=m->book_top,scroll=m->scroll;
    float residual=m->wheel;
    pm_event(m,&e,1);
    CHECK(m->book_index==before);
    int delta=(int)(residual+(flip?ticks:-ticks)*(m->page==PM_REP?2*BOOK_STEP:1));
    if(m->page==PM_CLASSES)CHECK(m->book_top==clamp(top+delta,1,117));
    if(m->page==PM_REP && !m->pos)CHECK(m->scroll==clamp(scroll+delta,0,BOOK_END));
}
static void menus(unsigned count) {
    PauseMenu m={0};
    static uint8_t initial[sizeof g_wram];
    memcpy(initial,g_wram,sizeof initial);
    pm_init(&m);
    int profile=0;
    unsigned protected_saves=0,protected_loads=0;
    static const SDL_Keycode keys[]={SDLK_UP,SDLK_DOWN,SDLK_LEFT,SDLK_RIGHT,SDLK_w,SDLK_a,SDLK_s,SDLK_d,
        SDLK_q,SDLK_e,SDLK_PAGEUP,SDLK_PAGEDOWN,SDLK_r,SDLK_f,SDLK_HOME,SDLK_END,
        SDLK_RETURN,SDLK_x,SDLK_KP_ENTER,SDLK_BACKSPACE,SDLK_z,SDLK_UP,SDLK_DOWN,SDLK_RETURN};
    static const uint16_t buttons[]={0x8000,0x80,0x4000,0x40,0x20,0x10,0x800,0x400,0x200,0x100,0x1000};
    for(op=1;op<=count;op++) {
        if(!m.open || m.quit) {
            m.open=m.quit=m.load=0;
            pm_store(&m);
            PauseMenu disk={0};pm_init(&disk);
            CHECK(!memcmp(m.values,disk.values,sizeof m.values));
            CHECK(m.days.show==disk.days.show);reopens++;
            ui_change_margin(rng(3)?71:0);
            profile=rng(8);
            int context=rng(GUIDE_PAGE_COUNT);
            // State restores retire the previous UI owner. Recreate the
            // field cursor before inspecting the live town preview.
            ui_begin_targets(context==GUIDE_WAIT?NULL:"map cursor");
            pm_toggle(&m,context|(rng(2)?GUIDE_PAUSED:0));
            CHECK(m.open && m.page==PM_HOME && !m.row);
        }
        g_frame_count=op+100;
        // Alternate simulated in-progress and completed native copies.
        // Manual states must restore this guard with the corresponding
        // snapshot, including after five-slot history rotation.
        g_slot_writing=g_frame_count%2;
        m.preview_fx=0;
        subject=m.page;visits[m.page]++;
        render(&m,profile);
        valid_menu(&m);
        PauseMenu b=m;
        int kind=rng(100),changed=-1,accept=-1,back=0;
        int cat;
        if(b.page==PM_HOME && kind<70)kind=0;
        if(b.page==PM_QUIT && kind<60)kind=0;
        if(kind<24) {
            cat=0;
            int i=rng(m.hits);
            if(b.page==PM_SAVE && !saved_count && !rng(2))
                for(int j=0;j<m.hits;j++)if(!m.hit[j].action)i=j;
            accept=hit(&m,i,0,&changed);profile=0;
        } else if(kind<33) {
            cat=1;hit(&m,rng(m.hits),1,&changed);profile=0;
        } else if(kind<49) {
            cat=2;action=-2;wheel(&m);profile=0;
            if(b.page==PM_SOUNDS)changed=b.row;
        } else if(kind<69) {
            cat=3;int k=keys[rng(SDL_arraysize(keys))],repeat=!rng(7);
            action=k;profile=0;
            int enter=k==SDLK_RETURN || k==SDLK_KP_ENTER || k==SDLK_x;
            key(&m,k,repeat);
            if((k==SDLK_z || k==SDLK_BACKSPACE) && !repeat)back=1;
            if(enter && !repeat)accept=b.row;
            if(b.page==PM_CLASSES && b.branch<0) {
                if(enter && !repeat && b.book_focus && b.book_focus!=b.book_index)
                    CHECK(m.book_index==b.book_focus);
                if(!enter && k!=SDLK_f)CHECK(m.book_index==b.book_index);
            }
            if(b.page==PM_SOUNDS)changed=b.row;
            else if(b.page==PM_SPEED)changed=b.row+2;
        } else if(kind<87) {
            cat=4;profile=1+rng(7);
            int k=buttons[rng(SDL_arraysize(buttons))];
            if(!rng(3)) k|=buttons[rng(SDL_arraysize(buttons))];
            action=k;
            pm_pad(&m,0,1);pm_pad(&m,k,1);
            back=!!(k&0x8000);
            // A west-face reveal consumes this press, even when confirm
            // arrives with it. It must never load a state or accept Quit.
            if(!back && b.days.active && b.page!=PM_CLASSES && (k&0x4000)) {
                CHECK(m.days.show!=b.days.show && m.open && !m.load && !m.quit);
                CHECK(m.page==b.page && m.row==b.row && !memcmp(b.values,m.values,sizeof b.values));
            } else if(!back && (b.page==PM_SAVE || b.page==PM_QUIT) &&
                      (k&0x4f70) && (k&0x1080)) {
                // A simultaneous navigation input must never confirm a
                // destructive command. The selection itself can move.
                CHECK(m.open && !m.load && !m.quit && m.page==b.page);
                CHECK(!strcmp(m.notice,b.notice));
            } else if(!back && !(k&0x30) && (k&0x1080))accept=b.row;
            if(!back && b.page==PM_SOUNDS)changed=b.row;
            if(!back && b.page==PM_SPEED)changed=b.row+2;
        } else if(kind<92) {
            cat=5;int v=1+rng(4);
            int i=b.page==PM_SPEED?2+b.row:pm_scene()==2?3:2;
            int k=rng(2)?SDLK_1+v-1:SDLK_KP_1+v-1;
            action=k;profile=0;key(&m,k,0);changed=i;CHECK(m.values[i]==v);
        } else if(kind<96) {
            cat=6;action=-3;profile=0;
            mouse(&m,SDL_MOUSEBUTTONDOWN,0,0,SDL_BUTTON_RIGHT);back=1;
        } else {
            cat=7;action=-4;profile=0;
            if(b.page==PM_REP && !b.pos && !rng(2)) {
                key(&m,SDLK_END,0);CHECK(m.scroll==BOOK_END);
                key(&m,SDLK_r,0);CHECK(m.reveal!=b.reveal);
            } else if(b.page==PM_CLASSES && b.branch<0 && !rng(2)){
                key(&m,SDLK_END,0);key(&m,SDLK_RETURN,0);CHECK(m.book_index==125);
            } else {pm_go(&m,PM_BACK);back=1;}
        }
        attempts[cat]++;
        if(back)check_back(&b,&m);
        if(m.quit){CHECK(b.page==PM_QUIT && accept==0);quit_yes++;}
        if(b.page==PM_QUIT && accept==1){CHECK(!m.quit && m.page==PM_HOME);quit_no++;}
        if(b.page==PM_SAVE && accept>=0 && accept<6) {
            if(!accept){
                CHECK(strstr(m.notice,"State saved."));
                for(int j=4;j;j--)slots[j]=slots[j-1];
                slots[0]=op+100;
                if(saved_count<5)saved_count++;
                saves++;protected_saves+=g_slot_writing;
            } else if(accept<=saved_count) {
                CHECK(m.load && !m.open && g_frame_count==slots[accept-1]);loads++;protected_loads+=g_slot_writing;
            } else CHECK(m.open && !m.load && strstr(m.notice,"empty"));
        }
        if(m.page==PM_SAVE)for(int j=0;j<5;j++)CHECK(m.valid[j]==(j<saved_count));
        if(!m.load)CHECK(g_frame_count==op+100);
        CHECK(g_slot_writing==(int)(g_frame_count%2));
        for(int j=0;j<4;j++) if(j!=changed)CHECK(b.values[j]==m.values[j]);
        CHECK(!memcmp(initial+0x1659,g_wram+0x1659,5));
        if(!m.open || m.load || !(op%521)) CHECK(!memcmp(initial,g_wram,sizeof initial));
        valid_menu(&m);
        if(getenv("FUZZ_TRACE") && !(op%50000))fprintf(stderr,"menu %u/%u\n",op,count);
    }
    CHECK(!memcmp(initial,g_wram,sizeof initial));
    unsigned cards=0,seen_guides=0;
    for(int i=1;i<=125;i++)for(int j=0;j<3;j++)cards+=!!class_seen[i][j];
    for(int i=0;i<8;i++)seen_guides+=guide_seen[i];
    printf("PASS menu seed %08x, %u randomized interactions, %u paints, %u reopen and settings checks, %u temporary state saves and %u loads.\n",start_seed,count,painted,reopens,saves,loads);
    printf("Simulated in-progress slot markers: %u saves, %u restores.\n",protected_saves,protected_loads);
    printf("Inputs: click/drag %u, hover %u, wheel %u, keyboard %u, pad %u, shortcuts %u, right-click %u, back/rapid keys %u.\n",attempts[0],attempts[1],attempts[2],attempts[3],attempts[4],attempts[5],attempts[6],attempts[7]);
    printf("Pages: home %u, sounds %u, controls %u, save %u, reputation %u, classes %u, items %u, speed %u, quit %u. Confirmed quit %u, canceled via No %u.\n",visits[0],visits[1],visits[2],visits[3],visits[4],visits[5],visits[6],visits[7],visits[8],quit_yes,quit_no);
    printf("Class panels %u/375, controls contexts %u/%d, town previews %u, story examples %u.\n",cards,seen_guides,8*GUIDE_PAGE_COUNT,city_draws,examples);
}
// Keyboard browsing pins the visible class, including when a path was
// previously armed with a pad. A second, rapid click must not hit buttons
// from the previous card after choosing another row.
static int zone(PauseMenu *m,int a) {
    for(int i=0;i<m->hits;i++)if(m->hit[i].action==a)return i;
    return -1;
}
static void click_at(PauseMenu *m,SDL_Rect r) {
    SDL_Rect panel=pm_layout(m);
    int x=panel.x+(r.x+r.w/2)*panel.w/(m->pw+4),y=panel.y+(r.y+r.h/2)*panel.h/(m->ph+4);
    mouse(m,SDL_MOUSEBUTTONDOWN,x,y,SDL_BUTTON_LEFT);
    mouse(m,SDL_MOUSEBUTTONUP,x,y,SDL_BUTTON_LEFT);
}
static void classes(void) {
    const int keys[]={SDLK_PAGEUP,SDLK_PAGEDOWN,SDLK_q,SDLK_e,SDLK_HOME,SDLK_END};
    unsigned browsed=0,pads=0,paired=0,changed=0,stale=0,bad_focus=0,ignored=0;
    PauseMenu m={0};
    pm_init(&m);pm_toggle(&m,GUIDE_PLAY);
    pm_page(&m,PM_CLASSES);
    for(int id=1;id<=125;id++){
        int ids[8],n=book_targets(id,ids);
        if(!n)continue;
        for(unsigned j=0;j<SDL_arraysize(keys);j++){
            pm_choose_class(&m,id);pm_pad(&m,0,1);pm_pad(&m,0x80,1);
            CHECK(m.branch==0);
            key(&m,keys[j],0);
            int expected=clamp(j==4?1:j==5?125:id+(j%2?4:-4),1,125);
            changed+=m.book_index!=id;
            bad_focus+=m.branch!=-1 || m.book_focus!=expected;
            browsed++;
        }
        for(int d=-1;d<=1;d+=2) {
            pm_choose_class(&m,id);pm_pad(&m,0,1);pm_pad(&m,0x80,1);
            pm_pad(&m,0,1);pm_pad(&m,d<0?0x20:0x10,1);
            CHECK(m.book_index==clamp(id+d*4,1,125) && m.branch==-1);
            pads++;
            pm_choose_class(&m,id);pm_pad(&m,0,1);pm_pad(&m,0x80,1);
            pm_pad(&m,0,1);pm_pad(&m,d<0?0x800:0x400,1);
            pm_pad(&m,0,1);pm_pad(&m,0x80,1);
            CHECK(m.book_index==ids[(d+n)%n]);pads++;
        }
        for(int j=0;j<9;j++){
            pm_choose_class(&m,id);int next=m.book_top+j;
            if(next==id)continue;
            render(&m,0);
            int k=zone(&m,j),h=zone(&m,PM_NODE);
            CHECK(k>=0 && h>=0);
            int j2=(j+1)%9,target=m.book_top+j2;
            SDL_Rect previous=m.hit[h].rect,latest=m.hit[zone(&m,j2)].rect;
            click_at(&m,m.hit[k].rect);CHECK(m.book_index==next);
            click_at(&m,previous);
            stale+=m.book_index!=next;paired++;
            click_at(&m,latest);
            ignored+=m.book_index!=target;
        }
    }
    printf("Classes: %u keyboard page keys with branch armed, %u card jumps, %u focus errors, %u rapid click pairs, %u stale actions, %u lost list clicks, %u pad checks.\n",browsed,changed,bad_focus,paired,stale,ignored,pads);
    CHECK(!changed && !bad_focus && !stale && !ignored && pads && paired);
    unsigned card_views=0,guide_views=0;
    for(int width=0;width<2;width++) {
        ui_change_margin(width?71:0);
        for(int id=1;id<=125;id++) {
            pm_page(&m,PM_CLASSES);pm_choose_class(&m,id);
            for(int panel=0;panel<3;panel++) {
                render(&m,id%8);
                int at=zone(&m,panel?PM_BONUS:PM_DETAIL);
                CHECK(at>=0 && m.book_index==id && m.detail==panel);
                if(panel)CHECK(zone(&m,PM_NODE)<0 && zone(&m,PM_UP)<0);
                click_at(&m,m.hit[at].rect);
                CHECK(m.book_index==id && m.detail==(panel+1)%3);
                card_views++;
            }
        }
        for(int profile=0;profile<8;profile++)for(int ctx=0;ctx<GUIDE_PAGE_COUNT;ctx++) {
            m.context=ctx;
            pm_page(&m,PM_CONTROLS);
            int n=pm_tabs(&m,NULL);
            for(int tab=0;tab<n;tab++) {
                render(&m,profile);
                int at=zone(&m,PM_TAB+tab);
                CHECK(at>=0);
                click_at(&m,m.hit[at].rect);
                render(&m,profile);CHECK(m.pos==tab);
                guide_views++;
            }
            pm_pad(&m,0,1);pm_pad(&m,0x10,1);
            CHECK(!m.pos);
        }
    }
    printf("PASS %u class path, stats and bonus views, %u controls tabs for %d game contexts and eight device profiles, with and without margins.\n",card_views,guide_views,GUIDE_PAGE_COUNT);
}

static void rosters(unsigned count);
static void natural_day(const Options *o);
int __wrap_headless_run(const Options *opts) {
    setbuf(stdout,NULL);
    CHECK(opts->no_sram && opts->no_mods && state_load(opts->load_state));
    random_state=start_seed=getenv("FUZZ_SEED")?strtoul(getenv("FUZZ_SEED"),NULL,0):0x4051a0e7;
    unsigned count=getenv("FUZZ_COUNT")?strtoul(getenv("FUZZ_COUNT"),NULL,0):1000000;
    CHECK(start_seed && count>0);
    if(!strcmp(getenv("FUZZ_MODE"),"menu"))menus(count);
    else if(!strcmp(getenv("FUZZ_MODE"),"roster"))rosters(count);
    else if(!strcmp(getenv("FUZZ_MODE"),"classes"))classes();
    else if(!strcmp(getenv("FUZZ_MODE"),"night"))natural_day(opts);
    else abort();
    return 0;
}
// Roster model. One identity per slot, including locked rows after a
// promotion, plus randomly reused IDs, mixed Stock positions and squads.
// The game owns the actual name overlay, hooks, save format and read path.
enum { RAW=0x7ba, EFFECTIVE=0x85a, PTR=0xc7e, MEMBERS=0xe81, POOL=1650, FIXED=44 };
typedef struct {int cls,form,row; char alias[NICK_MAX+1];} Member;
static Member army[ARMY_SIZE];
static const char glyphs[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/-=!?&+%,.: ";
static int pos[ARMY_SIZE],day;
static unsigned long long audited,alias_chars,labels;
static unsigned slot_counts[3],class_counts[126],rows_seen[POOL+FIXED],crossings,duplicate_names,ops[16],night_forms,paths_taken[126][126],lengths[9];
static unsigned row_ptr(int row) {
    if(row<0)return 0;
    CHECK(row<POOL+FIXED);return book_word(0x88000+2*row);
}
static int ordinary(int i) {
    Member *m=&army[i];
    return i>0 && i<100 && m->cls>=1 && m->cls<=77 && m->row>=0 && m->row<POOL;
}
static int original_name(int i,const char *s) {
    const unsigned char *p=g_rom+0x88000+(row_ptr(army[i].row)&0x7fff);
    while(*s && *s==*p)s++,p++;
    return !*s && (*p<32 || *p>126);
}
static void edit(int i,const char *s) {
    CHECK(ordinary(i));CHECK(names_set(i,s));
    if(*s && !original_name(i,s))strcpy(army[i].alias,s);
    else army[i].alias[0]=0;
}
static void allocate_id(int i) {
    cpu.x=2*i;
    HookFn hook=hook_find(HOOK_KEY(3,0xeea2,0,0));
    CHECK(hook && !hook());
    army[i].alias[0]=0;
}
static int identity_row(int i,int p,int n) {
    int row=p+rng(n);
    for(int attempt=0;attempt<n;attempt++) {
        int free=1;
        for(int id=1;id<ARMY_SIZE;id++) if(id!=i && army[id].cls && army[id].row==row){free=0;break;}
        if(free)return row;
        if(++row==p+n)row=p;
    }
    return -1;
}
static void install_member(int i,int cls,int row) {
    Member *m=army+i;
    m->cls=cls;m->row=row;
    m->form=cls?class_base(cls):0;
    if(day) {
        if(m->form==29 || m->form==30)m->form=31;
        if(m->form==32)m->form=33;
    }
    g_wram[RAW+i]=m->cls;
    g_wram[EFFECTIVE+i]=m->form;
    set_word(PTR+2*i,row_ptr(row));
    if(!ordinary(i))m->alias[0]=0;
    if(cls)class_counts[cls]++;
    if(row>=0)rows_seen[row]++;
}
static void recruit(int i,int cls,int row) {
    allocate_id(i);install_member(i,cls,row);
}
static void check_member(int i) {
    Member *m=&army[i];
    CHECK(g_wram[RAW+i]==m->cls && g_wram[EFFECTIVE+i]==m->form && ram16(PTR+2*i)==row_ptr(m->row));
    CHECK(names_allowed(i)==ordinary(i));
    CHECK(!m->alias[0] || ordinary(i));
    uint8_t first;
    CHECK(!!names_try(i*NICK_STRIDE,&first)==!!m->alias[0]);
    if(*m->alias)CHECK(first==(unsigned char)m->alias[0]);
    audited++;
}
static void check_label(int i) {
    static const unsigned pcs[]={
        0x028a9f,0x099f8e,0x02b944,0x02d1ca,0x09a22f,
        0x058907,0x058fb4,0x059194,0x0594d5,0x05c11d,0x098fcc,0x0990a0,0x0991af
    };
    unsigned addr=row_ptr(army[i].row),custom=NICK_BASE+i*NICK_STRIDE;
    const char *s=army[i].alias;
    for(int j=0;j<13;j++) {
        unsigned pc=pcs[j];
        CHECK(names_label(pc>>16,pc&65535,2*i,addr)==(*s?custom:addr));labels++;
    }
    CHECK(names_label(5,0x9b26,2*i,addr)==addr && names_label(6,0xa59d,2*i,addr)==addr);
    if(*s)for(int k=0;k<=(int)strlen(s);k++) {
        CHECK(rd8(0x110000+custom+k)==(unsigned char)s[k]);
        CHECK(rd8(0x910000+custom+k)==(unsigned char)s[k]);
        alias_chars++;
    }
}
static void make_alias(int i) {
    char s[9];int n=1+rng(8);
    for(int j=0;j<n;j++)s[j]=glyphs[rng(j && j<n-1?48:47)];
    s[n]=0;edit(i,s);lengths[n]++;
}
static void flush_continue(int slot) {
    // Generate an SRAM payload with the member class and pointer identity.
    // The nickname sidecar must follow that exact payload, even if a
    // different slot was written between save and restart.
    const char *file="temporary.srm";
    unsigned base=2+0xaaa*slot;
    uint8_t *p=g_sram+base;
    int length=4+3*ARMY_SIZE;
    p[0]=length;p[1]=length>>8;
    memcpy(p+4,g_wram+RAW,ARMY_SIZE);
    memcpy(p+4+ARMY_SIZE,g_wram+PTR,ARMY_SIZE*2);
    cpu.d=0;set_word(0,base+length);g_wram[2]=0x70;
    names_save_slot(slot);CHECK(names_flush(file));
    names_start(file);CHECK(!names_read_only());
    p[4]^=1;names_load_slot(slot);
    for(int i=0;i<ARMY_SIZE;i++) { uint8_t ch;CHECK(!names_try(i*NICK_STRIDE,&ch)); }
    p[4]^=1;names_load_slot(slot);
    for(int i=0;i<ARMY_SIZE;i++)check_label(i);
    slot_counts[slot]++;
}
static void state_roundtrip(int i) {
    uint8_t buf[8192];
    StateIO out={buf,0,sizeof buf,1,0};
    names_state(&out,1);
    CHECK(!out.err && out.pos==names_state_bytes(buf,out.pos));
    if(ordinary(i))CHECK(names_set(i,"XXXXXXXX"));
    names_new_game();
    StateIO in={buf,0,out.pos,0,0};
    names_state(&in,1);CHECK(!in.err && in.pos==out.pos);
    for(int j=0;j<ARMY_SIZE;j++)check_label(j);
}
static int find_member(int editable) {
    int start=1+rng(99);
    for(int j=0;j<99;j++) {
        int i=1+(start-1+j)%99;
        if(army[i].cls && (!editable || ordinary(i)))return i;
    }
    return 0;
}
static int find_path(int *ids) {
    int start=1+rng(99);
    for(int j=0;j<99;j++) {
        int i=1+(start-1+j)%99;
        if(army[i].cls && book_targets(army[i].cls,ids))return i;
    }
    return 0;
}
static void rosters(unsigned count) {
    int previous_full=1,full=0;
    names_start(NULL);
    g_wram[0x12b9]=0;
    for(int i=0;i<100;i++) {
        pos[i]=i<50?MEMBERS+i:RAM_STOCK+i-50;
        g_wram[pos[i]]=i;
        install_member(i,i?1+rng(77):78,i);
    }
    g_wram[RAM_STOCK+50]=0xff;
    for(op=1;op<=count;op++) {
        int i=1+rng(99);
        int u=rng(1000);
        int type=u<260?0:u<340?1:u<390?2:u<470?3:u<550?4:u<610?5:u<660?6:u<720?7:u<790?8:u<845?9:u<915?10:u<945?11:u<970?12:u<985?13:u<990?14:15;
        if(type<=3 || type==5 || type==7 || type==12) {
            i=find_member(1);if(!i){type=4;i=1+rng(99);}
        }
        subject=i;action=type;
        Member *m=army+i;
        if(type==0)make_alias(i);
        if(type==1) {
            static const char *const invalid[]={NULL,"!!!!!!!!!!","abcdef"," OK","OK "," ","!@","*","?\n","\x80","é"};
            CHECK(!names_set(i,invalid[rng(SDL_arraysize(invalid))]));
        }
        if(type==2) edit(i,"");
        if(type==3) {
            int other=find_member(1);
            edit(i,"ECHO");edit(other,"ECHO");
            if(other!=i)duplicate_names++;
        }
        if(type==4) {
            int cls=1+rng(77),pool=book_byte(0x8becc+cls);
            CHECK(pool<3);recruit(i,cls,identity_row(i,550*pool,550));g_wram[pos[i]]=i;
        }
        if(type==5) {
            install_member(i,0,-1);g_wram[pos[i]]=255;
        }
        if(type==6) {
            int row=identity_row(i,POOL,FIXED);
            if(row<0)row=identity_row(i,0,POOL);
            int cls=78+rng(48);
            recruit(i,cls,row);g_wram[pos[i]]=i;
            CHECK(!names_set(i,"NAME") && !rename_begin(i));
            if(row>=POOL && rng(2)) {
                install_member(i,1+rng(77),row);
                CHECK(!names_set(i,"NAME") && !rename_begin(i));
            }
        }
        if(type==7) {
            make_alias(i);recruit(i,m->cls,m->row);
        }
        if(type==8) {
            int ids[8],j=find_path(ids);
            if(j) {
                int src=army[j].cls,tgt=ids[rng(book_targets(src,ids))];
                paths_taken[src][tgt]++;
                install_member(j,tgt,army[j].row);
                if(!ordinary(j))CHECK(!names_set(j,"NAME"));
                check_label(j);
            } else {
                recruit(i,1,identity_row(i,0,POOL));g_wram[pos[i]]=i;
            }
        }
        if(type==9) {
            // Distinguish raw identity and the effective daytime form.
            static const int forms[]={29,30,32,114};
            int cls=forms[rng(4)];
            if(!m->cls || (m->cls!=29 && m->cls!=30 && m->cls!=32 && m->cls!=114)) {
                int row=identity_row(i,cls==114?POOL:0,cls==114?FIXED:POOL);
                if(row<0)row=identity_row(i,0,POOL);
                recruit(i,cls,row);g_wram[pos[i]]=i;
                if(ordinary(i))make_alias(i);
            }
            day=!day;
            for(int j=1;j<100;j++) {
                int raw=army[j].cls;
                if(raw!=29 && raw!=30 && raw!=32 && raw!=114)continue;
                int old=army[j].form;
                install_member(j,raw,army[j].row);
                CHECK(old!=army[j].form);
                if(raw==114)CHECK(!names_set(j,"X"));
                night_forms++;
            }
        }
        if(type==10) {
            int j=i%99+1;
            if(rng(2))j=1+(i+rng(98))%99;
            int x=pos[i],y=pos[j];
            g_wram[x]=army[j].cls?j:255;g_wram[y]=army[i].cls?i:255;
            pos[j]=x;pos[i]=y;
            crossings+=(x>=RAM_STOCK)!=(y>=RAM_STOCK);
        }
        if(type==11) {
            static const int bad_ids[]={-1,0,100,159,255,65535};
            int j=bad_ids[rng(SDL_arraysize(bad_ids))];
            CHECK(!names_allowed(j) && !names_set(j,"X") && !rename_begin(j));
        }
        if(type==12){
            int p=row_ptr(m->row);set_word(PTR+2*i,p+1);
            CHECK(!names_allowed(i) && !names_set(i,"X") && !rename_begin(i));
            uint8_t c;CHECK(!names_try(i*NICK_STRIDE,&c));
            set_word(PTR+2*i,p);
        }
        if(type==13)state_roundtrip(i);
        if(type==14)flush_continue(rng(3));
        if(type==15) {
            // At capacity. Fill gaps in both live and reserve positions.
            for(int j=1;j<100;j++)if(!army[j].cls) {
                recruit(j,1+rng(77),identity_row(j,0,POOL));g_wram[pos[j]]=j;
            }
            int target=find_member(1);if(target)make_alias(target);
        }
        ops[type]++;
        names_frame();
        int n=0;
        for(int j=0;j<100;j++) {
            check_member(j);
            CHECK(g_wram[pos[j]]==(army[j].cls?j:255));
            n+=!!army[j].cls;
        }
        if(n==100 && !previous_full)full++;
        previous_full=n==100;
        check_label(i);check_label(rng(100));
        if(getenv("FUZZ_TRACE") && !(op%100000))fprintf(stderr,"roster %u/%u\n",op,count);
    }
    int ids=0,classes=0,paths=0,lens=0;
    for(int j=0;j<POOL+FIXED;j++)ids+=!!rows_seen[j];
    for(int j=1;j<=125;j++) {
        classes+=!!class_counts[j];
        for(int k=1;k<=125;k++)paths+=!!paths_taken[j][k];
    }
    for(int j=1;j<=8;j++)lens+=!!lengths[j];
    printf("PASS roster seed %08x, %u randomized operations, %llu member checks, %llu label reads, %llu mirrored alias byte pairs.\n",start_seed,count,audited,labels,alias_chars);
    printf("IDs %d/1694, classes %d/125, name lengths %d/8, change paths %d, returns to 100 occupied IDs %d.\n",ids,classes,lens,paths,full);
    printf("Edits %u, invalid input %u, resets %u, duplicate edits %u (%u involving different slots), recruits %u, removals %u, special replacements %u, same-name slot reuse %u.\n",ops[0],ops[1],ops[2],ops[3],duplicate_names,ops[4],ops[5],ops[6],ops[7]);
    printf("Class changes %u, day/night flips %u (%u forms), position swaps %u (%u Stock crossings), protected IDs %u, broken pointers %u, snapshot cycles %u, sidecar cycles %u (%u/%u/%u), capacity runs %u.\n",ops[8],ops[9],night_forms,ops[10],crossings,ops[11],ops[12],ops[13],ops[14],slot_counts[0],slot_counts[1],slot_counts[2],ops[15]);
}
// Complement synthetic flips with native clock transitions. Set the
// template, name ID, creation flags and clock on a generated field. Let
// the game perform every form change via 04:BBCE..BC39, never write the
// daytime forms in this test. Slot four is a fixed story identity.
extern void run_frame(void);
static int native_shift(int daytime) {
    const int initial[4]={29,30,32,29},sun[4]={31,31,33,31};
    for(int f=0;f<2000;f++) {
        g_joy[0]=0;g_ppu_skip_render=!!(f%40);
        ui_begin_tick(0,1);run_frame();ui_end_frame();
        int16_t out[4096];while(apu_take_samples(out,2048)){}
        CHECK(!cpu.stp);
        names_frame();
        int changed=0;
        for(int i=0;i<4;i++) {
            int actual=ram8(EFFECTIVE+i+1);
            CHECK(actual==initial[i] || actual==sun[i]);
            changed+=actual==(daytime?sun[i]:initial[i]);
            army[i+1].form=actual;
            check_member(i+1);
            check_label(i+1);
        }
        CHECK(!names_set(4,"LOCK") && !rename_begin(4));
        if(changed==4)return f+1;
    }
    CHECK(0 && "native clock transition timed out");
    return 0;
}
static void natural_day(const Options *o) {
    unsigned frames=0;
    for(int pass=0;pass<4;pass++){
        CHECK(state_load(o->load_state));
        names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
        ui_change_margin((pass&1)?71:0);
        const int cls[]={29,30,32,114};
        const int flag[]={16,8,4,16}; // 03:ECB8..ECD1
        for(int j=0;j<4;j++) {
            int i=j+1;
            install_member(i,cls[j],i==4?1682:550*j+100+pass);
            g_wram[0x8fa+i]=(g_wram[0x8fa+i]&~0x1c)|flag[j];
            if(i!=4)edit(i,pass<2?"TWINS":"N 1/3!?+");
        }
        g_wram[0x1571]=5;
        frames+=native_shift(1);
        CHECK(history_save());
        g_wram[0x1571]=17;
        int ticks=native_shift(0);frames+=ticks;
        CHECK(history_load(0));
        ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
        for(int i=1;i<=4;i++){
            CHECK(ram8(EFFECTIVE+i)==(i==3?33:31));
            check_label(i);
        }
        g_wram[0x1571]=17;
        int repeat=native_shift(0);frames+=repeat;
        CHECK(ticks==repeat);
    }
    printf("PASS 4 generated armies, 4 native dawns, 8 native dusks including 4 replayed from daytime manual states, %u engine ticks. Three nicknames survive each change, the story character stays locked.\n",frames);
}
