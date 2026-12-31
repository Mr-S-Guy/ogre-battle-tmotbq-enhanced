// HD30 pause menu. Hit boxes and artwork use the guide's 2:1 coordinate
// grid. The modal layer owns input. Only the soundtrack continues to run.
#pragma once
#include "res/fsutil.h"
#include <errno.h>
#include "game/wram.h"
#include "field_manual.h"
#include "item_catalog.h"
#include "book_map_icon.h"
#include "map_days.h"
#include "scroll_input.h"
enum { PM_HOME, PM_SOUNDS, PM_CONTROLS, PM_SAVE, PM_REP, PM_CLASSES, PM_ITEMS, PM_SPEED, PM_QUIT };
enum { PM_BACK=100, PM_SLIDER=110, PM_VALUE=120, PM_NODE=150, PM_UP=160, PM_DETAIL=165, PM_REVEAL=166, PM_PREVIEW, PM_RAIL, PM_PLAY, PM_UNIT_MINUS=170, PM_UNIT_PLUS, PM_TOWN_MINUS, PM_TOWN_PLUS, PM_BONUS, PM_LEADER, PM_TAB=180 };
enum { PM_BLUE=0xff152051u, PM_GOLD=0xffffd46au, PM_FAINT=0xffbaccefu,
       PM_IVORY=0xfffff5c5u, PM_PAPER=0xfffffef9u };
typedef struct {SDL_Rect rect; int action;} PauseHit;
enum { HISTORY_DIRECT, HISTORY_READY, HISTORY_USED };
typedef struct {
    int open,page,row,home,hover,dirty,type,drag,changed;
    int home_pick[2],home_pointer;
    SDL_Point home_mouse;
    int temporary; // Safe mode may change every setting in memory only.
    int scroll,book_top,book_focus,book_leader,grab,preview_fx;
    float wheel;
    ScrollInput wheel_steps;
    int pos,branch,book_index,context,prev_rate,unit,town,detail,reveal;
    int values[4]; // music, effects, map, combat
    int fullscreen, widescreen, mouse_lock, maximized, window_w, window_h;
    int valid[STATE_SLOTS];
    char stamp[STATE_SLOTS][32],notice[64];
    int pw,ph,hits;
    PauseHit hit[42];
    Uint32 repeat;
    uint16_t last;
    int load,quit,history_gate;
    GuideImage menu,badge;
    MapDays days;
    ItemList items;
} PauseMenu;

static int pm_bound(int n,int low,int high) { return n<low?low:n>high?high:n; }
static int pm_wrap(int i,int n) {return ((i%n)+n)%n;}
#include "item_input.h"

// Home actions retain their original IDs. The table is also the wheel
// and Up/Down order, independent of the page numbers used by pm_go.
enum { PM_RESUME=PM_QUIT, PM_HOME_W=456, PM_HOME_H=310, PM_FOOT_Y=280 };
static const struct { int action,column,y; } pm_cells[]={
    {PM_SOUNDS-1,  0,127}, {PM_CONTROLS-1,0,158},
    {PM_SAVE-1,    0,189}, {PM_SPEED-1,   0,220},
    {PM_REP-1,     1,139}, {PM_CLASSES-1, 1,174}, {PM_ITEMS-1,1,209},
    {PM_RESUME,    0,PM_FOOT_Y}, {PM_QUIT-1,1,PM_FOOT_Y}
};
static int pm_cell(int action) {
    for(int i=0;i<(int)SDL_arraysize(pm_cells);i++)
        if(pm_cells[i].action==action)return i;
    return 0;
}
static void pm_home_select(PauseMenu *m,int action) {
    int i=pm_cell(action);
    if(pm_cells[i].y!=PM_FOOT_Y)m->home_pick[pm_cells[i].column]=action;
    m->row=action;
    m->dirty=1;
}
static void pm_home_step(PauseMenu *m,int steps) {
    int i=pm_wrap(pm_cell(m->row)+steps,(int)SDL_arraysize(pm_cells));
    m->hover=-1;
    pm_home_select(m,pm_cells[i].action);
}
static void pm_home_column(PauseMenu *m,int right) {
    int i=pm_cell(m->row);
    if(pm_cells[i].column==right)return;
    if(pm_cells[i].y==PM_FOOT_Y) {
        pm_home_select(m,right?PM_QUIT-1:PM_RESUME);
        return;
    }
    int action=m->home_pick[right];
    if(pm_cells[pm_cell(action)].column!=right)action=right?PM_REP-1:PM_SOUNDS-1;
    pm_home_select(m,action);
}

// Project a real roster group against a real town. Each operation mirrors
// bank 05. In particular, TAX at 05:87BE uses the high byte left by the
// preceding 16-bit sum, even though the next slot ID is read in 8-bit mode.
typedef struct {
    int lead,count,total,mean,fit,ordinary,carry,morale,local,gap,score,points,used[5];
} Forecast;
static Forecast pm_forecast(int unit,int town) {
    Forecast f={0};
    if ((unsigned)unit>=25 || (unsigned)town>=20)return f;
    for(int i=0;i<5;i++) {
        unsigned id=g_wram[0xe81+unit*5+i];
        if(id>=100)continue;
        if(!f.lead && (g_wram[0x8fa+id]&128))f.lead=g_wram[0x85a+id];
        unsigned high=f.total & 0xff00;
        if(high)f.carry=1;
        f.used[f.count]=g_wram[0xc1a+high+id];
        f.total+=f.used[f.count];
        f.ordinary+=g_wram[0xc1a+id];
        f.count++;
    }
    if(!f.count || !f.lead) return (Forecast){0};
    f.mean=f.total/f.count;
    f.fit=class_fit(f.lead);
    f.morale=g_wram[0x1bfd+town*2];
    f.local=g_wram[0x1bfe + town*2];
    f.gap=abs(f.fit-f.local);
    f.score=(int8_t)(f.mean-f.gap-f.morale);
    f.points=f.score/20;
    return f;
}
static void pm_forecast_move(PauseMenu *m,int action) {
    if(action<PM_UNIT_MINUS || action>PM_TOWN_PLUS)return;
    int step=action%2?1:-1;
    if(action>=PM_TOWN_MINUS)m->town=pm_wrap(m->town+step,pm_bound(g_wram[0x1603]+2,1,20));
    else for(int i=0;i<25;i++) {
        m->unit=pm_wrap(m->unit+step,25);
        if(pm_forecast(m->unit,m->town).lead)break;
    }
    m->dirty=1;
}

// A stable path across builds. Leave the old file alone for rollback.
#define HD_SETTINGS "hd-settings.ini"
static void pm_defaults(PauseMenu *m) {
    m->values[0]=m->values[1]=100;
    m->values[2]=m->values[3]=1;
    m->widescreen=m->mouse_lock=1;
    m->book_index=1;
    m->type=-2;
    m->days.show=0;
}
static void pm_init(PauseMenu *m) {
    pm_defaults(m);
    char path[1250],s[120];
    snprintf(path,sizeof path,"%s/" HD_SETTINGS,paths_user());
    FILE *f=fopen(path,"r");
    if (!f && errno==ENOENT) {
        snprintf(path,sizeof path,"%s/hd30.ini",paths_user());
        f=fopen(path,"r");
        if (f) m->changed=1;
    }
    if(f) {
        int n,first=1;
        while(fgets(s,sizeof s,f)) {
            // Match ogre.ini when a player edits this file on Windows.
            const char *line=s;
            if(first && !strncmp(line,"\xef\xbb\xbf",3))line+=3;
            first=0;
            if(sscanf(line," music = %d",&n)==1) m->values[0]=pm_bound(n,0,100);
            if(sscanf(line," effects = %d",&n)==1) m->values[1]=pm_bound(n,0,100);
            if(sscanf(line," map = %d",&n)==1) m->values[2]=pm_bound(n,1,4);
            if(sscanf(line," combat = %d",&n)==1) m->values[3]=pm_bound(n,1,4);
            if(sscanf(line," show_map_days = %d",&n)==1 && (unsigned)n<=1) m->days.show=n;
            if(sscanf(line," fullscreen = %d",&n)==1 && (unsigned)n<=1) m->fullscreen=n;
            if(sscanf(line," widescreen = %d",&n)==1 && (unsigned)n<=1) m->widescreen=n;
            if(sscanf(line," mouse_lock = %d",&n)==1 && (unsigned)n<=1) m->mouse_lock=n;
            if(sscanf(line," maximized = %d",&n)==1 && (unsigned)n<=1) m->maximized=n;
            if(sscanf(line," window_width = %d",&n)==1 && n>=256 && n<=16384) m->window_w=n;
            if(sscanf(line," window_height = %d",&n)==1 && n>=224 && n<=16384) m->window_h=n;
        }
        fclose(f);
    }
}
static void pm_store(PauseMenu *m) {
    if(!m->changed || m->temporary) return;
    char path[1250],temp[1270];
    paths_user_file(path,sizeof path,HD_SETTINGS);
    // Never truncate an unrelated, redirected or interrupted temporary
    // file. Switch names if an older session left one in place.
    FILE *f=NULL;
    for (int i=0;i<16 && !f;i++) {
        snprintf(temp,sizeof temp,"%s.tmp.%d",path,i);
        f=fopen(temp,"wx");
        if (!f && errno!=EEXIST) break;
    }
    if(f) {
        int *v=m->values;
        int ok=fprintf(f,"music=%d\neffects=%d\nmap=%d\ncombat=%d\n"
            "fullscreen=%d\nwidescreen=%d\nmouse_lock=%d\n"
            "maximized=%d\nwindow_width=%d\nwindow_height=%d\nshow_map_days=%d\n",
            v[0],v[1],v[2],v[3],m->fullscreen,m->widescreen,m->mouse_lock,
            m->maximized,m->window_w,m->window_h,m->days.show)>0;
        if (ferror(f)) ok=0;
        if(!fclose(f) && ok && !fs_replace_file(temp,path)) {m->changed=0;return;}
        remove(temp);
    }
    osd_show("SETTINGS NOT SAVED");
}
static void pm_drop(PauseMenu *m) {
    gd_drop(&m->menu); gd_drop(&m->badge); gd_drop(&m->days.image); m->dirty=1;
}
// The combat routine temporarily yields to bank 0C during effects. The
// return to 07/01 can retain an encounter-dependent substate in $CC.
static int pm_scene(void) {
    int a=g_wram[0xca],b=g_wram[0xcb],d=g_wram[0xcc];
    int original=guide_live&GUIDE_PAGE_MASK;
    if(original==GUIDE_OPTION || original==GUIDE_MAP_OPTION) return 0;
    if(ui_editor_active || rename_active() || name_screen()) return 0;
    if (game_in_ending()) return 0;
    if (a==7 || a==12) {
        int screen=ppu_speed_surface();
        return screen ? screen : (a==7 && b==1 ? 1 : 2);
    }
    if ((a==4 && b==1 && d==16) || ui_world_active || ui_map_active() || ui_destination_active()) return 1;
    return 0;
}
// These are frontend multipliers. Never write the five original Options
// bytes ($1659..$165D) or synthesize a joypad press to change a speed.
static void pm_rate(PauseMenu *m,int choice) {
    int scene=pm_scene(), i=scene==2 ? 3:2;
    m->values[i]=choice ? choice : m->values[i]%4+1;
    m->changed=m->dirty=1;
    if(!scene) {
        char message[32];
        snprintf(message,sizeof message,"MAP SPEED %dX",m->values[i]);
        osd_show(message);
    }
    if (!m->open) pm_store(m);
}
// Reserve at most one save or load per SDL input batch, across devices.
// Direct calls outside the frontend loop are separate commands.
static int pm_history_claim(PauseMenu *m) {
    if(m->history_gate==HISTORY_USED)return 0;
    if(m->history_gate==HISTORY_READY)m->history_gate=HISTORY_USED;
    return 1;
}
static void pm_history(PauseMenu *m) {
    for(int i=0;i<STATE_SLOTS;i++) m->valid[i]=history_read(i,m->stamp[i],sizeof m->stamp[i]);
}
static void pm_day_toggle(PauseMenu *m) {
    if(!m->open || !m->days.active)return;
    m->days.show=!m->days.show;
    m->days.dirty=m->changed=1;
}
static void pm_page(PauseMenu *m,int page) {
    m->days.hot=0;m->days.dirty=1;
    m->home_pointer=0;
    m->page=page;m->pos=0;m->row=page==PM_HOME?m->home:page==PM_QUIT?1:(page==PM_SPEED && pm_scene()==2);
    m->hits=0;m->hover=-1;m->drag=0;m->detail=0;m->reveal=0;m->dirty=1;m->notice[0]=0;m->branch=-1;
    m->scroll=0;m->book_top=1;m->book_focus=0;m->wheel=0;
    m->wheel_steps=(ScrollInput){0};
    if(page==PM_SAVE) pm_history(m);
    if(page==PM_ITEMS){item_labels();m->items=(ItemList){0};item_build(&m->items);}
    if(page==PM_CLASSES) {m->book_index=1;m->book_leader=0;book_labels();}
}
static void pm_toggle(PauseMenu *m,int context) {
    m->open=!m->open;
    m->context=context;
    if((context&GUIDE_PAGE_MASK)==GUIDE_WAIT && pm_scene()==1)
        m->context=ui_world_active?GUIDE_WORLD:GUIDE_PLAY;
    m->drag=0;
    if (m->open) {
        days_read(&m->days,m->context);
        m->home=m->home_pick[0]=PM_SOUNDS-1;
        m->home_pick[1]=PM_REP-1;
        pm_page(m,PM_HOME);
    } else {
        m->days.active=0;
        pm_store(m);
    }
    ui_pointer_cancel();
}
static int pm_rows(PauseMenu *m) {
    switch (m->page) {
    case PM_HOME:return (int)SDL_arraysize(pm_cells);
    case PM_SAVE:return STATE_SLOTS+1;
    case PM_REP:case PM_CONTROLS:case PM_CLASSES:case PM_ITEMS:return 1;
    default:return 2;
    }
}
static void pm_set(PauseMenu *m,int idx,int value) {
    int v=idx<2?pm_bound(value,0,100):pm_bound(value,1,4);
    if(idx==1)m->preview_fx=1;
    if(v!=m->values[idx]) {m->values[idx]=v;m->changed=m->dirty=1;}
}
static void pm_scroll(PauseMenu *m,int offset) {
    if(m->pos)return;
    offset=pm_bound(offset,0,BOOK_END);
    if(offset==m->scroll)return;
    m->scroll=offset;
    if(m->scroll<BOOK_END)m->reveal=0;
    m->hits=0;m->hover=-1;m->dirty=1;
}
// The list has a scroll position, a keyboard focus and an open card.
// Scrolling the list never replaces the card, even at the endpoints.
static void pm_class_list(PauseMenu *m,int first,int focus) {
    first=pm_bound(first,1,117);
    if(first==m->book_top && focus==m->book_focus && m->hover<0)return;
    m->book_top=first;
    m->book_focus=focus;
    m->hover=-1;m->dirty=1;
}
static void pm_choose_class(PauseMenu *m,int id) {
    m->book_focus=0;
    m->book_index=pm_bound(id,1,125);
    m->book_top=pm_bound(m->book_index-4,1,117);
    m->hits=0;m->hover=-1;m->branch=-1;m->dirty=1;
}
// Keep the real screen with all its flags, plus a few direct references.
// A screen already represented by Now does not need a second tab.
typedef struct { int context; const char *label; } GuideTab;
static const GuideTab guide_tabs[]={
    {GUIDE_PLAY,"Field"},{GUIDE_BAR,"Combat"},{GUIDE_EDITOR,"Units"},
    {GUIDE_WORLD,"World"},{GUIDE_NEW_NAME,"Naming"}
};
static int pm_tabs(const PauseMenu *m,GuideTab *tabs) {
    int n=1;
    if(tabs)tabs[0]=(GuideTab){m->context,"Now"};
    for(unsigned i=0;i<SDL_arraysize(guide_tabs);i++) {
        if((m->context&GUIDE_PAGE_MASK)==guide_tabs[i].context)continue;
        if(tabs)tabs[n]=guide_tabs[i];
        n++;
    }
    return n;
}
static void pm_flip(PauseMenu *m,int delta) {
    m->dirty=1;m->hover=-1;
    switch (m->page) {
    case PM_HOME:pm_home_column(m,delta>0);break;
    case PM_REP:pm_scroll(m,m->scroll+delta*BOOK_STEP*4);break;
    case PM_CONTROLS:m->pos=pm_wrap(m->pos+delta,pm_tabs(m,NULL));break;
    case PM_ITEMS:
        if(m->items.places)pm_location_scroll(m,delta*PLACES_STEP);
        else pm_item_move(m,delta*ITEM_ROWS,1);
        break;
    case PM_CLASSES:
        pm_choose_class(m,m->book_index+delta*4);break;
    case PM_QUIT:m->row^=1;break;
    case PM_SOUNDS:pm_set(m,m->row,m->values[m->row]+delta);break;
    case PM_SPEED:pm_set(m,2+m->row,1+pm_wrap(m->values[2+m->row]-1+delta,4));break;
    default:m->row=pm_wrap(m->row+delta,pm_rows(m));break;
    }
}
static void pm_go(PauseMenu *m,int action) {
    m->dirty=1;m->hover=-1;
    if(m->page==PM_ITEMS && action==PM_BACK && m->items.places) {
        pm_location_toggle(m);return;
    }
    if(m->page==PM_ITEMS && action!=PM_BACK) {pm_item_click(m,action);return;}
    if(action==PM_PLAY && m->page==PM_SOUNDS) {
        m->preview_fx=1;m->row=1;return;
    }
    if(m->page==PM_REP && (action==PM_PREVIEW || (action==PM_BACK && m->pos))) {
        m->pos^=1;m->row=m->hits=m->drag=m->reveal=0;
        m->wheel_steps=(ScrollInput){0};
        return;
    }
    if(action==PM_REVEAL && m->page==PM_REP && !m->pos && m->scroll==BOOK_END) {
        m->reveal=!m->reveal;
        m->hits=0;
        return;
    }
    if(m->page==PM_CLASSES && (action==PM_DETAIL || action==PM_BONUS)) {
        int view=action==PM_DETAIL?1:2;
        m->detail=m->detail==view?0:view;
        m->branch=-1;m->hits=0;
        return;
    }
    if(action==PM_LEADER && m->page==PM_CLASSES && m->detail==2) {
        if(book_can_lead(m->book_index))
            m->book_leader=m->book_leader==m->book_index?0:m->book_index;
        m->hits=0;
        return;
    }
    if(action>=PM_TAB && m->page==PM_CONTROLS) {
        if(action-PM_TAB<pm_tabs(m,NULL))m->pos=action-PM_TAB;
        return;
    }
    if(action>=PM_UNIT_MINUS) {pm_forecast_move(m,action);return;}
    if(action==PM_BACK) {
        m->drag=m->hits=m->book_focus=0;
        if(m->page==PM_REP && m->reveal) {m->reveal=0;m->hits=0;return;}
        if(m->page==PM_HOME) pm_toggle(m,0);
        else if(m->page==PM_CLASSES && m->branch>=0) m->branch=-1;
        else if(m->page==PM_CLASSES && m->detail)m->detail=0;
        else pm_page(m,PM_HOME);
        return;
    }
    if(action>=PM_VALUE && action<PM_VALUE+8) {
        int n=action-PM_VALUE;m->row=n/4;pm_set(m,2+m->row,1+n%4);return;
    }
    if(m->page==PM_CLASSES) {
        int a[8],n=book_targets(m->book_index,a);
        if(action==PM_UP) {
            int parent=book_parent(m->book_index);
            if(parent)m->book_index=parent;
        } else if(action>=PM_NODE && action<PM_NODE+n) m->book_index=a[action-PM_NODE];
        else if(action>=0 && action<9) {
            // A second click can arrive before repaint. Keep the list
            // responsive but retire the old card's parent and branches.
            int keep=0;
            for(int i=0;i<m->hits;i++) {
                int h=m->hit[i].action;
                if(h==PM_UP || h==PM_LEADER || (h>=PM_NODE && h<PM_NODE+8))continue;
                m->hit[keep++]=m->hit[i];
            }
            m->hits=keep;
            m->book_index=m->book_top+action;
            m->book_focus=0;m->branch=-1;
            return;
        }
        pm_choose_class(m,m->book_index);
        return;
    }
    if(action<0 || action>=pm_rows(m)) return;
    m->row=action;
    if(m->page==PM_HOME) {
        if(action==PM_RESUME) {pm_toggle(m,0);return;}
        pm_home_select(m,action);
        m->home=m->row;pm_page(m,action+1);
    } else if(m->page==PM_QUIT) {
        if(action==0)m->quit=1;
        else pm_page(m,PM_HOME);
    } else if(m->page==PM_SAVE) {
        if(!pm_history_claim(m))return;
        const char *msg=NULL;
        if(rename_active()) msg="Finish renaming before saving or loading.";
        else if(!action) {
            int ok=history_save();pm_history(m);
            msg=ok?"State saved. Newest is first.":"Could not write the state. Check the user folder.";
        } else if (!m->valid[action-1]) msg="This slot is empty.";
        else if (history_load(action-1)) {
            m->load=1;pm_toggle(m,0);osd_show("STATE LOADED");
        } else msg="Cannot read this state. Try another slot.";
        if(msg) snprintf(m->notice,sizeof m->notice,"%s",msg);
    } else if(m->page==PM_SPEED) pm_flip(m,1);
    else if(m->page==PM_CONTROLS) pm_flip(m,1);
}
static void pm_nav(PauseMenu *m,unsigned j) {
    int y=(!!(j&0x0400))-(!!(j&0x0800)),x=(!!(j&0x0100))-(!!(j&0x0200));
    if(!j)return;
    m->dirty=1;m->hover=-1;m->drag=0;
    if(j&0x8000) {pm_go(m,PM_BACK);return;}
    if(m->page==PM_HOME) {
        m->wheel_steps=(ScrollInput){0};
        if(y)pm_home_step(m,y);
        else if(x)pm_home_column(m,x>0);
        else if(j&0x30)pm_flip(m,j&0x20?-1:1);
        else if((j&0x1080) && !(j&0x0f00))pm_go(m,m->row);
        return;
    }
    if(m->page==PM_SOUNDS && (j&0x40 || (m->row==1 && (j&0x1080)))) {
        pm_go(m,PM_PLAY);return;
    }
    if(j&0x30) {pm_flip(m,j&0x20?-1:1);return;}
    if(m->page==PM_ITEMS) {
        if(j&0x40)pm_item_change(m,0,1);
        else if(x)pm_item_change(m,1,x);
        else if(y)pm_item_move(m,y,1);
        else if(j&0x80)pm_location_toggle(m);
        return;
    }
    if(m->page==PM_REP) {
        if(j&0x1080)pm_go(m,PM_PREVIEW);
        else if(m->pos) {
            if(y)m->row^=1;
            if(x)pm_forecast_move(m,PM_UNIT_MINUS+2*m->row+(x>0));
        } else if(j&0x40)pm_go(m,PM_REVEAL);
        else if(y || x)pm_scroll(m,m->scroll+(y?y:x*4)*BOOK_STEP);
        return;
    }
    if(m->page==PM_CLASSES) {
        int a[8];
        if(j&0x40) {pm_go(m,m->detail?PM_BONUS:PM_DETAIL);return;}
        if(m->detail && (j&0x1080)) {pm_go(m,m->detail==2?PM_LEADER:PM_DETAIL);return;}
        if(j&0x4000) {pm_go(m,PM_UP);return;}
        if(m->branch<0) {
            if(y)pm_choose_class(m,m->book_index+y);
            if(x) pm_flip(m,x);
            // A pad can report a direction and confirm in one poll.
            // Resolve the choices on the card we just moved to.
            if((j&0x1080) && book_targets(m->book_index,a))m->branch=0;
        } else if(j&0x1080) pm_go(m,PM_NODE+m->branch);
        else {
            int n=book_targets(m->book_index,a);
            m->branch=n?pm_wrap(m->branch+(x?x:y),n):-1;
        }
    } else if(j&0x1080) pm_go(m,m->row);
    else if(x || m->page==PM_CONTROLS) pm_flip(m,x?x:y);
    else if(y) m->row=pm_wrap(m->row+y,pm_rows(m));
}
static void pm_pad_edges(PauseMenu *m,uint16_t j,uint16_t taps,int enabled) {
    Uint32 now=SDL_GetTicks();
    unsigned fresh=j&~m->last;
    if (j!=m->last)m->repeat=now+330;
    else if (j && SDL_TICKS_PASSED(now,m->repeat)) {
        fresh=j&0xf00;
        // Only the scroll buttons repeat in addition to directions.
        // Never repeat the spoiler toggle or back while a button is held.
        if(m->page==PM_ITEMS && m->items.places)fresh|=j&0x30;
        m->repeat=now+(m->page==PM_SOUNDS?40:(fresh&0x30)?170:110);
    }
    // Record only held controls. Consecutive taps on successive frames
    // must both work without retriggering a held button. Never combine a
    // recovered tap with a simultaneous move into a save/load/quit action.
    m->last=j;
    fresh|=taps;
    if(m->page==PM_HOME || m->page==PM_SAVE || m->page==PM_QUIT) {
        // Entering a page or acting on a save/quit choice needs a distinct
        // confirm, separate from directions, shoulders, sort and tracker.
        if((fresh|j)&0x4f70)fresh&=~0x1080u;
    } else if(taps && (fresh&0x0f70))fresh&=~0x1080u;
    if(enabled && fresh) {
        if(m->days.hot){m->days.hot=0;m->days.dirty=1;}
        if(m->days.active && m->page!=PM_CLASSES && (fresh&0x4000) && !(fresh&0x8000)) {
            pm_day_toggle(m);
            return;
        }
        m->book_focus=0;pm_nav(m,fresh);
    }
}
static inline void pm_pad(PauseMenu *m,uint16_t j,int enabled) {
    pm_pad_edges(m,j,0,enabled);
}
static int pm_keynum(SDL_Keycode s) {
    return s>=SDLK_1 && s<=SDLK_4 ? s-SDLK_1+1 :
           s>=SDLK_KP_1 && s<=SDLK_KP_4 ? s-SDLK_KP_1+1 : 0;
}
// Keep the two-column home panel centered under the map-days card.
// Other pages can fit beside or below the card. Rasterize
// at the final output resolution, with the same transform for hit tests.
static SDL_Rect pm_layout(const PauseMenu *m) {
    int screen=256+2*ui_margin,w=(m->pw+4)/2,h=(m->ph+4)/2;
    SDL_Rect panel={ui_margin+(256-m->pw/2)/2,(224-m->ph/2)/2,w,h};
    if(!m->days.active)return panel;
    int right=DAY_X+DAY_W+DAY_GAP, below=DAY_Y+DAY_H+DAY_GAP;
    if(m->page==PM_HOME && below+h<=221) {
        if(panel.y<below)panel.y=below;
        return panel;
    }
    if(panel.x>=right || panel.y>=below)return panel;
    if(right+w<=screen-2)panel.x=right;
    else {
        panel.y=below;
        int available=224-below-3;
        if(h>available) {
            panel.w=(w*available+h/2)/h;
            panel.h=available;
            panel.x=(screen-panel.w)/2;
        }
    }
    return panel;
}
static int pm_left(PauseMenu *m) {return pm_layout(m).x;}
static int pm_top(PauseMenu *m) {return pm_layout(m).y;}

static SDL_Point pm_local_point(const PauseMenu *m,int x,int y) {
    SDL_Rect r=pm_layout(m);
    int a=x-r.x,b=y-r.y;
    // Positions left or above the panel must remain outside its bounds.
    return (SDL_Point){a<0?2*a:a*(m->pw+4)/r.w,b<0?2*b:b*(m->ph+4)/r.h};
}
static void pm_item_pointer(PauseMenu *m,int x,int y) {
    if(m->page!=PM_ITEMS || !m->pw || !m->ph)return;
    SDL_Point local=pm_local_point(m,x,y);
    m->items.over_card=local.x>=175 && local.x<m->pw && local.y>=56 && local.y<m->ph;
}
static int pm_class_key(PauseMenu *m,SDL_Keycode s,int repeat) {
    if(m->branch>=0) {
        // Arrows and confirm still navigate an armed path. Keyboard
        // paging returns focus to the list without opening a new card.
        switch(s) {
        case SDLK_q:case SDLK_e:case SDLK_PAGEUP:case SDLK_PAGEDOWN:
        case SDLK_HOME:case SDLK_END:m->branch=-1;m->dirty=1;break;
        default:return 0;
        }
    }
    int here=m->book_focus?m->book_focus:m->book_index;
    int step;
    switch(s) {
    case SDLK_UP:case SDLK_w:step=-1;break;
    case SDLK_DOWN:case SDLK_s:step=1;break;
    case SDLK_LEFT:case SDLK_a:case SDLK_q:case SDLK_PAGEUP:step=-4;break;
    case SDLK_RIGHT:case SDLK_d:case SDLK_e:case SDLK_PAGEDOWN:step=4;break;
    case SDLK_HOME:step=-125;break;
    case SDLK_END:step=125;break;
    case SDLK_KP_ENTER:case SDLK_RETURN:case SDLK_x:
        if(!m->book_focus || here==m->book_index)return 0;
        if(!repeat)pm_go(m,here-m->book_top);
        return 1;
    default:return 0;
    }
    if(here<m->book_top || here>m->book_top+8)
        here=step>0?m->book_top-1:m->book_top+9;
    int next=pm_bound(here+step,1,125);
    pm_class_list(m,pm_bound(m->book_top,next-8,next),next);
    return 1;
}
static void pm_event(PauseMenu *m,const SDL_Event *e,int mouse) {
    if(e->type==SDL_KEYDOWN) {
        SDL_Keycode s=e->key.keysym.sym;
        if(m->page==PM_ITEMS && pm_item_key(m,s,e->key.repeat))return;
        if(m->page==PM_CLASSES && pm_class_key(m,s,e->key.repeat))return;
        int v=pm_keynum(s);
        if(v && !e->key.repeat) {
            if(m->page==PM_SPEED) pm_set(m,2+m->row,v);else pm_rate(m,v);
        }
        switch (s) {
        case SDLK_UP:case SDLK_w:pm_nav(m,0x800);break;
        case SDLK_DOWN:case SDLK_s:pm_nav(m,0x400);break;
        case SDLK_LEFT:case SDLK_a:pm_nav(m,0x200);break;
        case SDLK_RIGHT:case SDLK_d:pm_nav(m,0x100);break;
        case SDLK_q:case SDLK_PAGEUP:pm_nav(m,0x20);break;
        case SDLK_e:case SDLK_PAGEDOWN:pm_nav(m,0x10);break;
        case SDLK_HOME:case SDLK_END:
            if(m->page==PM_REP)pm_scroll(m,s==SDLK_HOME?0:BOOK_END);
            else if(m->page==PM_HOME) {
                m->hover=-1;m->wheel_steps=(ScrollInput){0};
                pm_home_select(m,s==SDLK_HOME?PM_SOUNDS-1:PM_QUIT-1);
            }
            break;
        case SDLK_r:
            if(!e->key.repeat && (m->page==PM_CLASSES || m->page==PM_REP || m->page==PM_SOUNDS))
                pm_nav(m,0x40);
            break;
        case SDLK_f:if(!e->key.repeat)pm_nav(m,0x4000);break;
        case SDLK_KP_ENTER:case SDLK_RETURN:case SDLK_x:if(!e->key.repeat)pm_nav(m,0x80);break;
        case SDLK_z:case SDLK_BACKSPACE:if(!e->key.repeat)pm_nav(m,0x8000);break;
        default:break;
        }
        return;
    }
    if(e->type==SDL_MOUSEBUTTONUP || e->type==SDL_WINDOWEVENT) m->drag=0;
    if(!mouse)return;
    if(e->type==SDL_MOUSEWHEEL) {
        if((m->page==PM_REP && !m->pos) || m->page==PM_CLASSES || m->page==PM_ITEMS) {
            float units=scroll_vertical(&e->wheel);
            if(!units)return;
            if(m->page==PM_ITEMS && m->items.places && m->items.over_card) {
                m->items.place_wheel-=units;
                int lines=(int)m->items.place_wheel;
                m->items.place_wheel-=lines;
                if(lines)pm_location_scroll(m,lines);
                return;
            }
            m->wheel-=units*(m->page==PM_REP?BOOK_STEP*2:1);
            int motion=(int)m->wheel;
            m->wheel-=motion;
            if(!motion)return;
            if(m->page==PM_REP)pm_scroll(m,m->scroll+motion);
            else if(m->page==PM_ITEMS)pm_item_scroll(m,m->items.top+motion);
            else pm_class_list(m,m->book_top+motion,0);
            return;
        }
        int dy=scroll_ticks(&m->wheel_steps,&e->wheel,m->page==PM_SOUNDS?m->row:0);
        if(dy) {
            if(m->page==PM_HOME)pm_home_step(m,-dy);
            else if(m->page==PM_SOUNDS) pm_flip(m,dy>0?5:-5);
            else pm_nav(m,dy>0?0x800:0x400);
        }
        return;
    }
    int click=e->type==SDL_MOUSEBUTTONDOWN;
    if(click && e->button.button==SDL_BUTTON_RIGHT) {pm_go(m,PM_BACK);return;}
    if(click && e->button.button!=SDL_BUTTON_LEFT)return;
    if(!click && e->type!=SDL_MOUSEMOTION)return;
    int x=click?e->button.x:e->motion.x,y=click?e->button.y:e->motion.y;
    if(m->page==PM_HOME) {
        // A stationary pointer must not undo a wheel or D-pad movement.
        // An explicit click always uses the choice under the sword.
        if(!click && m->home_pointer && m->home_mouse.x==x && m->home_mouse.y==y)return;
        m->home_mouse=(SDL_Point){x,y};m->home_pointer=1;
    }
    pm_item_pointer(m,x,y);
    if(m->days.active && !m->drag) {
        int hot=x>=DAY_X && x<DAY_X+DAY_W && y>=DAY_Y && y<DAY_Y+DAY_H;
        if(hot!=m->days.hot) {m->days.hot=hot;m->days.dirty=1;}
        if(hot) {
            if(m->hover!=-1){m->hover=-1;m->dirty=1;}
            if(click)pm_day_toggle(m);
            return;
        }
    }
    SDL_Point p=pm_local_point(m,x,y);
    int h=-1;
    for(int i=0;i<m->hits;i++) if(SDL_PointInRect(&p,&m->hit[i].rect)) h=m->hit[i].action;
    if(m->page==PM_ITEMS && m->items.places && ((click && h==PM_PLACES_RAIL) || m->drag==4)) {
        int max=m->items.place_max;
        if(max<=0)return;
        if(click) {
            int d=p.y-PLACES_RAIL_Y-m->items.place_top*PLACES_TRAVEL/max;
            m->grab=d>=0 && d<34?d:17;m->drag=4;
        }
        int v=pm_bound(p.y-PLACES_RAIL_Y-m->grab,0,PLACES_TRAVEL);
        pm_location_scroll(m,(v*max+PLACES_TRAVEL/2)/PLACES_TRAVEL-m->items.place_top);
        return;
    }
    if((click && h==PM_RAIL) || m->drag==3) {
        int article=m->page==PM_REP;
        int items=m->page==PM_ITEMS;
        int range=article?BOOK_END:items?item_range(&m->items):116;
        if(!range)return;
        int pos=article?m->scroll:items?m->items.top:m->book_top-1;
        int top=article?68:69,travel=article?230:236;
        if(click) {
            int d=p.y-top-pos*travel/range;
            m->grab=d>=0 && d<34?d:17;
            m->drag=3;
        }
        int value=(pm_bound(p.y-top-m->grab,0,travel)*range+travel/2)/travel;
        if(article)pm_scroll(m,value);
        else if(items)pm_item_scroll(m,value);
        else pm_class_list(m,value+1,0);
        return;
    }
    if(m->book_focus && h>=0 && h<9){m->book_focus=0;m->dirty=1;}
    if(m->page==PM_ITEMS && m->items.focus>=0 && h>=0 && h<ITEM_ROWS){m->items.focus=-1;m->dirty=1;}
    if(h!=m->hover){m->dirty=1;m->hover=h;}
    if(h>=0 && h<pm_rows(m) && m->page!=PM_CLASSES && m->page!=PM_ITEMS) {
        if(m->page==PM_HOME && m->row!=h) {
            m->wheel_steps=(ScrollInput){0};
            pm_home_select(m,h);
        } else m->row=h;
    }
    // The bars cover their parent rows. A wheel event that follows a
    // direct move onto a bar needs to adjust that bar, even before a click.
    if(h>=PM_SLIDER && h<PM_SLIDER+2) {
        m->row=h-PM_SLIDER;
        if(click) m->drag=m->row+1;
    }
    if(h==PM_PLAY && m->page==PM_SOUNDS)m->row=1;
    if(m->drag && m->page==PM_SOUNDS) {
        m->row=m->drag-1;
        pm_set(m,m->row,(pm_bound(p.x,44,396)-44)*100/352);
    } else if(click && h>=0)pm_go(m,h);
}

static void pm_zone(PauseMenu *m,int a,int x,int y,int w,int h) {
    if(m->hits<(int)SDL_arraysize(m->hit))m->hit[m->hits++]=(PauseHit){{x,y,w,h},a};
}
static void pm_label(GuideCanvas *c,int x,int y,const char *s,int size,int w,int center,Uint32 color) {
    gd_text(c,x,y,s,size,w,center,color,1);
}
static void pm_panel(GuideCanvas *c,int x,int y,int w,int h,int on) {
    gd_box(c,x,y,w,h,4,on?PM_GOLD:0xff505d9d);
    gd_box(c,x+1,y+1,w-2,h-2,3,0xff0a1035);
    gd_box(c,x+2,y+2,w-4,h-4,2,on?0xff4247ac:PM_BLUE);
    gd_rect(c,x+4,y+2,w-8,1,on?0xff9298f0:0xff303877);
}
static void pm_button(PauseMenu *m,GuideCanvas *c,int a,int x,int y,int w,int h,const char *s,int active,int font) {
    int hot=m->hover==a || active;
    pm_panel(c,x,y-h/2,w,h,hot);
    pm_label(c,x+w/2,y,s,font,w-12,1,hot?PM_IVORY:PM_PAPER);
    pm_zone(m,a,x,y-h/2,w,h);
}
static void pm_home_paint(PauseMenu *m,GuideCanvas *c,const char *const *labels) {
    const int cx=PM_HOME_W/2;
    const int span=gd_measure(labels[PM_HOME],23)/2+18;
    gd_border(c,PM_HOME_W,PM_HOME_H);
    gd_gem(c,cx-span,33,5);
    gd_gem(c,cx+span,33,5);
    pm_label(c,cx,33,labels[PM_HOME],23,2*span-20,1,PM_IVORY);
    gd_rule(c,cx,55,200);
    const int center[2]={121,335};
    for(int col=0;col<2;col++) {
        int x=center[col];
        pm_panel(c,x-102,67,204,173,0);
        pm_label(c,x,90,col?"Field Guide":"Game Options",18,182,1,PM_GOLD);
        gd_rule(c,x,109,89);
    }
    gd_rule(c,cx,255,202);
    for(int i=0;i<(int)SDL_arraysize(pm_cells);i++) {
        int x=center[pm_cells[i].column],y=pm_cells[i].y;
        int a=pm_cells[i].action,on=m->row==a;
        if(on) {
            pm_panel(c,x-90,y-14,180,28,1);
            gd_gem(c,x-73,y,4);gd_gem(c,x+73,y,4);
        } else if(y==PM_FOOT_Y)pm_panel(c,x-66,y-14,132,28,0);
        pm_label(c,x,y-1,a==PM_RESUME?"Resume":labels[a+1],17,134,1,on?PM_IVORY:PM_PAPER);
        pm_zone(m,a,x-96,y-15,192,31);
    }
}
static void pm_header(PauseMenu *m,GuideCanvas *c,const char *s) {
    int cx=m->pw/2;
    gd_border(c,m->pw,m->ph);
    if(m->page==PM_ITEMS)cx-=28;
    pm_label(c,cx,34,s,18,m->pw-208>160?m->pw-208:160,1,PM_IVORY);
    int span=pm_bound(gd_measure(s,18)/2+16,0,(m->pw-180)/2);
    gd_gem(c,cx-span,34,5);gd_gem(c,cx+span,34,5);
    gd_rule(c,m->pw/2,55,m->pw/2-20);
    if(m->page!=PM_QUIT)
        pm_button(m,c,PM_BACK,m->pw-81,33,62,25,"Back",0,11);
}
static void pm_rail(PauseMenu *m,GuideCanvas *c,int article) {
    int x=article?461:164,top=article?68:69,travel=article?230:236;
    int pos=article?m->scroll*travel/BOOK_END:(m->book_top-1)*travel/116;
    if(m->page==PM_ITEMS) {
        int range=item_range(&m->items);
        if(!range)return;
        pos=m->items.top*travel/range;
    }
    gd_rect(c,x-2,top,4,travel+34,0xff0a1035);
    gd_rect(c,x,top,1,travel+34,0xff53649d);
    gd_box(c,x-4,top+pos,9,34,3,PM_GOLD);
    gd_rect(c,x-2,top+pos+3,5,28,0xffbc7837);
    gd_gem(c,x,top+pos+17,4);
    pm_zone(m,PM_RAIL,x-8,top-2,17,travel+38);
}
// Face button names for the active input, in the same logical order as pm_nav.
typedef struct { const char *confirm,*cancel,*parent,*detail; } MenuKeys;
static MenuKeys pm_keys(int type) {
    if(type<0)return (MenuKeys){DK_ENTER,"Z","F","R"};
    GuidePad pad=guide_layout(type);
    if(pad.ps)return (MenuKeys){"Cross","Circle","Square","Triangle"};
    if(pad.pro)return (MenuKeys){"A","B","Y","X"};
    if(pad.xbox)return (MenuKeys){"A","B","X","Y"};
    return (MenuKeys){"Right","Bottom","Left","Top"};
}
#include "item_browser.h"
static void pm_controls(PauseMenu *m,GuideCanvas *c) {
    GuideTab tabs[1+SDL_arraysize(guide_tabs)];
    int n=pm_tabs(m,tabs);
    m->pos=pm_wrap(m->pos,n);
    int ctx=tabs[m->pos].context;
    if(m->type<0)gd_keyboard_layout(c,ctx);
    else {
        gd_pad_layout(c,(SDL_GameControllerType)m->type,0,ctx);
        // The held-guide instructions do not apply to the persistent menu.
        for(int i=0;i<c->count;i++) {
            GuideLine *l=&c->lines[i];
            if(l->y>=165 && l->x>170 && l->x<315)l->s[0]=0;
        }
        gd_box(c,194,160,100,39,5,PM_BLUE);
        pm_label(c,244,170,"CONTROL",10,88,1,PM_IVORY);
        pm_label(c,244,186,"GUIDE",10,80,1,PM_IVORY);
    }
    gd_box(c,2,228,484,110,7,0xffad641e);
    gd_box(c,3,229,482,108,7,PM_GOLD);
    gd_box(c,5,231,478,104,5,0xff151c5b);
    int header=m->days.active?248:252;
    pm_button(m,c,PM_BACK,404,header,62,25,"Back",0,11);
    pm_label(c,23,header,m->pos?"Controls / Quick reference":"Controls / Current screen",13,340,0,PM_IVORY);
    char s[120];
    if(m->type<0)
        snprintf(s,sizeof s,"%s",DESKTOP_MAC?"Q / E tabs. Esc goes back. Control-click for a right click.":
               DESKTOP_LINUX?"Q / E tabs. Esc goes back. Alt + Enter also toggles fullscreen.":
               "Q / E change tabs. Esc or Z goes back. Hold Space in play for help.");
    else {
        GuidePad p=guide_layout(m->type);
        snprintf(s,sizeof s,"%s / %s change tabs. %s goes back. Hold %s in play for help.",
            p.lb,p.rb,pm_keys(m->type).cancel,p.lt);
    }
    pm_label(c,244,m->days.active?269:278,s,10,442,1,PM_PAPER);
    if(m->days.active)gd_days_help(c,286,m->type,PM_GOLD);
    int width=450/n;
    for(int i=0;i<n;i++)
        pm_button(m,c,PM_TAB+i,21+i*width,m->days.active?313:308,width-4,m->days.active?28:30,tabs[i].label,i==m->pos,11);
}
static void pm_stats(PauseMenu *m, GuideCanvas *c,int b) {
    static const char *moves[]={"High sky","Low sky","Plains","Forest","Mountain","Snow","Marsh","Shallows","Water","Slow"};
    char buf[112];
    int v=book_byte(0x17d34+b);
    snprintf(buf,sizeof buf,"%s / %s / Weight %d",book_byte(0x17f92+b)?"Leader":"Member",
             v<10?moves[v]:"Other",book_byte(0x17d99+b));
    int boss=b>=83 && b<=85;
    if(boss)snprintf(buf,sizeof buf,"%s / %s / Wt %d",book_byte(0x17f92+b)?"Leader":"Member",
                     v<10?moves[v]:"Other",book_byte(0x17d99+b));
    pm_label(c,boss?394:325,181,buf,boss?10:11,boss?154:282,1,PM_IVORY);
    int attacks=book_byte(0x1f50c+b);
    for(int i=0;i<2;i++) {
        int code=book_byte((i?0x1f5d6:0x1f571)+b),count=i?(attacks&15):(attacks>>4);
        const char *move=code<32?"Weapon":code>=192 && code<224?"Spell group":
            *book_attacks[code]?book_attacks[code]:"Special";
        pm_panel(c,184+i*145,199,136,51,0);
        snprintf(buf,sizeof buf,"%s x%d",i?"Back":"Front",count);
        pm_label(c,252+i*145,213,buf,11,126,1,PM_GOLD);
        pm_label(c,252+i*145,235,count?move:"None",10,126,1,PM_PAPER);
    }
    pm_label(c,325,269,"Base resistance",11,270,1,PM_GOLD);
    static const char *const kind[]={"Physical","Fire","Cold","Lightning","Black","White"};
    for(int i=0;i<6;i++){
        snprintf(buf,sizeof buf,"%s %d",kind[i],book_byte(0x1f6a0+101*i+b));
        pm_label(c,236+i%3*94,290+21*(i/3),buf,10,92,1,PM_PAPER);
    }
    pm_label(c,325,335,"Cost",11,270,1,PM_GOLD);
    snprintf(buf,sizeof buf,"Base %d / Per level +%d",book_word(0x17dff+2*(b-1)),book_word(0x17ec9+2*(b-1)));
    pm_label(c,325,356,buf,10,270,1,PM_PAPER);
    gd_rule(c,244,378,220);
    char hint[96];
    snprintf(hint,sizeof hint,"%s opens Bonuses. %s / %s skip four classes.",pm_keys(m->type).detail,
             m->type<0?"Q":guide_layout(m->type).lb,m->type<0?"E":guide_layout(m->type).rb);
    if(m->book_focus && m->book_focus!=m->book_index)
        snprintf(hint,sizeof hint,"%s opens %s. %s opens Bonuses.",pm_keys(m->type).confirm,book_names[m->book_focus],pm_keys(m->type).detail);
    pm_label(c,244,396,hint,10,432,1,PM_FAINT);
}

// Classes, Bonuses. This is a read-only example using the base numbers
// printed above the card. See 03:83AD (Princess), 03:83DB (leadership),
// 03:BE1A, 03:C02D and 03:C237 (Kiss). Avoid changing live squad data.
static void pm_bonuses(PauseMenu *m,GuideCanvas *c,int id,int b) {
    MenuKeys keys=pm_keys(m->type);
    char buf[112];
    int can=book_can_lead(id),chosen=m->book_leader==id;
    if(id>81) {
        // Enemy and story templates are not free party-building choices.
        pm_label(c,325,212,"Battle rules",12,280,1,PM_GOLD);
        pm_label(c,325,235,"A leader can change each ally's",10,280,1,PM_PAPER);
        pm_label(c,325,253,"STR, AGI and INT by -3 to +4.",10,280,1,PM_PAPER);
        pm_label(c,325,279,"The game compares each stat",10,280,1,PM_PAPER);
        pm_label(c,325,297,"separately. A smaller gap in",10,280,1,PM_PAPER);
        pm_label(c,325,315,"Compatibility helps the ally.",10,280,1,PM_PAPER);
        pm_label(c,325,351,"Special entry. No team preview.",10,280,1,PM_FAINT);
    } else {
        const char *title="Leader effect / -3 to +4";
        const char *a="Each stat is compared separately.";
        const char *d="Closer Compatibility helps.";
        if(b==34) {
            title="Princess as leader";
            a="+1 action for each active ally,";
            d="including her. Does not stack.";
        } else if(b==71 || b==72) {
            title=b==71?"Back row / Kiss x1":"Back row / Kiss x2";
            a="One random ally gets +8 attack";
            d="and defense for this fight.";
        } else if(b==73) {
            title="Back row / Missile";
            a="Unlike Faerie and Pixie, Sylph";
            d="no longer uses Kiss.";
        } else if((b>=13 && b<=18) || (b>=37 && b<=39) || (b>=44 && b<=57) || (b>=74 && b<=77)) {
            title=(b==15 || b==16 || (b>=48 && b<=57))?"Dragons":
                (b==17 || b==18 || (b>=37 && b<=39))?"Golems":"Beasts";
            a="No extra bonus for this family.";
            d="Normal leader rules apply.";
        } else if(!can) {
            title="As a member / -3 to +4";
            a="A leader with higher stats and";
            d="similar Compatibility helps.";
        }
        pm_label(c,325,180,title,11,282,1,PM_GOLD);
        pm_label(c,325,197,a,10,282,1,PM_PAPER);
        pm_label(c,325,214,d,10,282,1,PM_PAPER);
        if(can) {
            snprintf(buf,sizeof buf,"%s / %s",chosen?"Clear leader":"Set as leader",keys.confirm);
            pm_button(m,c,PM_LEADER,212,237,226,25,buf,chosen,10);
        } else pm_label(c,325,237,(b==71 || b==72)?"Can target self. Does not stack.":"Set a leader on its class card.",10,282,1,PM_FAINT);
        BookPair p=book_pair(id,m->book_leader);
        pm_panel(c,182,255,286,93,0);
        gd_rect(c,325,261,1,36,0xff53649d);
        for(int j=0;j<2;j++) {
            int who=j?p.member:p.lead,cx=j?395:254;
            book_icon(c,who,cx-42,258,23);
            pm_label(c,cx+12,270,j?"Member":"Leader",10,92,1,PM_GOLD);
            pm_label(c,cx,289,book_names[who],10,131,1,PM_IVORY);
        }
        snprintf(buf,sizeof buf,"Base stats / Compatibility gap %d",p.gap);
        pm_label(c,325,309,buf,10,267,1,PM_FAINT);
        const char *names[]={"STR","AGI","INT"};
        const int changes[]={p.str,p.agi,p.intel};
        for(int j=0;j<3;j++){
            snprintf(buf,sizeof buf,"%s %+d",names[j],changes[j]);
            pm_label(c,236+j*89,330,buf,12,84,1,PM_PAPER);
        }
        pm_label(c,325,362,p.lead==34?"Member stats only. +1 action each.":
                 p.lead==p.member?"Two characters of the same class.":"Member only. Range -3 to +4.",10,285,1,PM_FAINT);
    }
    gd_rule(c,244,378,220);
    if(m->book_focus && m->book_focus!=id)
        snprintf(buf,sizeof buf,"%s opens %s. %s returns to Paths.",keys.confirm,book_names[m->book_focus],keys.detail);
    else if(b==71 || b==72)
        snprintf(buf,sizeof buf,"%s to Paths. With a choice, Kiss skips the last living slot.",keys.detail);
    else snprintf(buf,sizeof buf,"%s returns to Paths. %s",keys.detail,
        id>81?"":m->book_leader?"Choose a member to compare.":"Set a leader to compare members.");
    pm_label(c,244,396,buf,10,438,1,PM_FAINT);
}

static void pm_class_card(PauseMenu *m,GuideCanvas *c) {
    int id=m->book_index,base=class_base(id),start=m->book_top;
    char buf[112],detail[112];
    pm_header(m,c,"Classes");
    pm_button(m,c,PM_DETAIL,17,33,64,25,m->detail==1?"Paths":"Stats",0,10);
    pm_button(m,c,PM_BONUS,85,33,79,25,m->detail==2?"Paths":"Bonuses",0,10);
    for(int k=0;k<9 && k+start<=125;k++) {
        int v=k+start,y=82+30*k;
        int on=id==v;
        if(on || m->hover==k || v==m->book_focus)pm_panel(c,14,y-14,143,28,on);
        if(!on && v==m->book_focus) {
            for(int col=0;col<6;col++)gd_rect(c,19+col,y-5+col,1,11-2*col,PM_IVORY);
        }
        if(on)gd_gem(c,21,y,3);
        pm_label(c,27,y,book_names[v],10,128,0,on?PM_IVORY:PM_PAPER);
        pm_zone(m,k,14,y-14,143,29);
    }
    pm_rail(m,c,0);
    snprintf(buf,sizeof buf,"%d - %d of 125",start,start+8);
    pm_label(c,87,358,buf,11,143,1,PM_FAINT);
    int boss=id>=83 && id<=85;
    if(boss) {
        pm_panel(c,175,62,134,134,0);
        if(!book_icon(c,id,178,65,128))gd_gem(c,242,128,10);
    } else {
        pm_panel(c,178,62,106,102,0);
        if(!book_icon(c,id,183,65,96))gd_gem(c,231,113,10);
    }
    int x=boss?318:295,width=466-x;
    pm_label(c,x,73,book_names[id],13,width,0,PM_IVORY);
    const char *tag=*book_titles[id]?book_titles[id]:id>=78?"Lord":id>=35?"Creature":"Character";
    if(boss)snprintf(buf,sizeof buf,"Part %d of 3",id-82);
    else snprintf(buf,sizeof buf,"%s",tag);
    pm_label(c,x,91,buf,10,width,0,PM_FAINT);
    snprintf(buf,sizeof buf,"Base ALI %d",class_ali(id));
    pm_label(c,x,107,buf,10,width,0,PM_PAPER);
    snprintf(buf,sizeof buf,"Compatibility %d",class_fit(id));
    pm_label(c,x,123,buf,10,width,0,PM_PAPER);
    const char *stat[]={"HP","STR","AGI","INT"};
    const int values[]={book_word(0x1ef91+2*(id-1)),book_byte(0x1f0ef+id),
                        book_byte(0x1f1d1+id),book_byte(0x1f2b3+id)};
    for(int j=0;j<4;j++){
        snprintf(buf,sizeof buf,"%s %d",stat[j],values[j]);
        pm_label(c,x+(j%2)*(width/2),139+(j/2)*16,buf,10,width/2-2,0,PM_FAINT);
    }
    if(m->detail==2) {pm_bonuses(m,c,id,base);return;}
    if(m->detail) {pm_stats(m,c,base);return;}
    int parent=book_parent(id);
    if (book_item(id))snprintf(buf,sizeof buf,"Item required");
    else if (id<=77 && parent)
        snprintf(buf,sizeof buf,"Level %d+ / CHA %d+ / ALI %d-%d",book_byte(0x4aed3+id),book_byte(0x4afba+id),
                 book_byte(0x4af20+id),book_byte(0x4af6d+id));
    else snprintf(buf,sizeof buf,"%s",id>=78?"Special class":id==31 || id==33?"Alternate form":id==30 || id==35 || id==39?"Base class":"Recruitment");
    pm_label(c,boss?394:325,181,buf,12,boss?154:280,1,PM_IVORY);
    pm_label(c,325,boss?209:203,book_origin(id,detail),10,282,1,m->hover==PM_UP?PM_GOLD:PM_PAPER);
    if(parent)pm_zone(m,PM_UP,181,190,287,25);
    int targets[8],n=book_targets(id,targets),needs_item=0;

    pm_label(c,325,228,n?"Change to":"No further class changes",11,270,1,PM_GOLD);
    if(n) {
        int rows=(n+1)/2;
        gd_rect(c,325,239,1,10+(rows-1)*28,0xffac8a5b);
        for(int k=0;k<n;k++) {
            int y=254+28*(k/2),x=(k%2)?333:184;
            int wide=n==1;
            if(!wide)gd_rect(c,317,y,k==n-1 && !(k%2)?9:17,1,0xffb69a63);
            int v=targets[k];
            char node[54];
            if(book_item(v) && id!=33)needs_item=1;
            snprintf(node,sizeof node,"%s%s",book_names[v],book_item(v) && id!=33?" +":"");
            pm_button(m,c,PM_NODE+k,wide?236:x,y,wide?178:134,25,node,m->branch==k,10);
            if(!wide)gd_gem(c,325,y,3);
        }
    } else {
        snprintf(buf,sizeof buf,"%s / Front %d / Back %d",book_byte(0x17f92+base)?"Leader":"Member",
                 book_byte(0x1f50c+base)>>4,book_byte(0x1f50c+base)&15);
        pm_panel(c,187,253,275,42,0);
        pm_label(c,325,274,buf,11,256,1,PM_FAINT);
    }
    pm_label(c,325,365,"CHA = Charisma / ALI = Alignment",10,276,1,PM_FAINT);
    gd_rule(c,244,378,220);
    MenuKeys keys=pm_keys(m->type);
    if(m->book_focus && m->book_focus!=id)
        snprintf(buf,sizeof buf,"%s opens %s. Viewing %s.",keys.confirm,book_names[m->book_focus],book_names[id]);
    else if(m->branch>=0) snprintf(buf,sizeof buf,"Choose a branch. %s follows it. %s returns to the list.",keys.confirm,keys.cancel);
    else {
        char options[80]="";
        if(n)snprintf(options,sizeof options,". %s paths",keys.confirm);
        if(parent)snprintf(options+strlen(options),sizeof options-strlen(options),". %s parent",keys.parent);
        snprintf(buf,sizeof buf,"%s stats / bonuses%s%s",keys.detail,options,needs_item?". + = item":"");
    }
    pm_label(c,244,396,buf,10,446,1,PM_FAINT);
}
static void pm_forecast_draw(PauseMenu *m,GuideCanvas *c) {
    pm_label(c,244,77,"Town preview",15,400,1,PM_IVORY);
    if(!pm_scene() || !g_wram[0x1655] || g_wram[0x1603]>18 || ui_world_active) {
        pm_label(c,244,190,"Visit a battlefield to compare your units and towns.",12,410,1,PM_PAPER);
        pm_label(c,244,227,"This preview excludes cards and story events.",11,410,1,PM_FAINT);
        return;
    }
    if(m->town>=g_wram[0x1603]+2)m->town=0;
    Forecast f=pm_forecast(m->unit,m->town);
    if(!f.lead) {pm_forecast_move(m,PM_UNIT_PLUS);f=pm_forecast(m->unit,m->town);}
    if(!f.lead)return;
    book_labels();
    char buf[96],city[32]={0};
    unsigned addr=0x40000+ram16(0x1b85+2*m->town);
    for(int i=0;i<30;i++) {
        int k=book_byte(addr+i);if(k<32 || k>126)break;city[i]=k;
    }
    for(int i=0;i<2;i++) {
        int y=110+36*i;
        pm_button(m,c,PM_UNIT_MINUS+i*2,31,y,51,30,"-",0,15);
        pm_button(m,c,PM_UNIT_PLUS+i*2,406,y,51,30,"+",0,15);
        if(!i)snprintf(buf,sizeof buf,"Unit %02d - %s",m->unit+1,f.lead<=125?book_names[f.lead]:"Leader");
        else snprintf(buf,sizeof buf,"%s / %s",city,g_wram[0x1c4d+2*m->town]?"Enemy":"Friendly");
        if(!i)book_icon(c,f.lead,94,y-16,32);
        else book_map_icon(c,g_wram[0x1c4d+2*m->town]?BOOK_MAP_TOWN:BOOK_MAP_FRIENDLY,94,y-16,32);
        pm_label(c,263,y,buf,13,266,1,m->row==i?PM_GOLD:PM_PAPER);
    }
    gd_rule(c,244,169,216);
    char terms[40]="";
    for(int i=0;i<f.count;i++) {
        size_t at=strlen(terms);
        snprintf(terms+at,sizeof terms-at,"%s%d",i?" + ":"",f.used[i]);
    }
    snprintf(buf,sizeof buf,"%s = %d",terms,f.total);
    pm_label(c,42,185,f.carry?"Counted ALI":"Member ALI",11,105,0,PM_IVORY);
    pm_label(c,157,185,buf,11,306,0,PM_PAPER);
    snprintf(buf,sizeof buf,"%d / %d %s = %d",f.total,f.count,f.count==1?"member":"members",f.mean);
    pm_label(c,42,206,"Average ALI",11,105,0,PM_IVORY);
    pm_label(c,157,206,buf,11,306,0,PM_PAPER);
    snprintf(buf,sizeof buf,"Leader %d / Town %d",f.fit,f.local);
    pm_label(c,42,230,"Compatibility",11,109,0,PM_IVORY);
    pm_label(c,157,230,buf,11,306,0,PM_PAPER);
    snprintf(buf,sizeof buf,"%d - %d = %d",f.fit>f.local?f.fit:f.local,f.fit>f.local?f.local:f.fit,f.gap);
    pm_label(c,42,251,"Gap",11,105,0,PM_IVORY);
    pm_label(c,157,251,buf,11,306,0,PM_PAPER);
    int raw=f.mean-f.gap-f.morale;
    snprintf(buf,sizeof buf,"%d average - %d gap - %d morale = %d%s",f.mean,f.gap,f.morale,raw,
             raw==f.score?"":raw<0?" (+256)":" (-256)");
    pm_label(c,244,273,buf,11,432,1,PM_PAPER);
    snprintf(buf,sizeof buf,"%d / 20 = %s%d reputation",f.score,f.points>0?"+":"",f.points);
    pm_panel(c,45,289,398,32,1);
    pm_label(c,244,305,buf,13,375,1,PM_IVORY);
    pm_label(c,244,334,f.carry?"After 255, the game can count a different value.":
        g_wram[0x1c4d+2*m->town]?"Before cards and story events.":"Friendly town. This applies only if you retake it.",10,432,1,PM_FAINT);
    pm_label(c,244,351,"Up / down select a row. Left / right change its value.",10,432,1,PM_FAINT);
}

// This legend uses the installed map tiles and class poses. All values
// remain readable without the artwork and independent of current VRAM.
static void pm_figure(GuideCanvas *c,int style,int y) {
    pm_panel(c,22,y-29,426,58,0);
    int places=style==BOOK_PLACES,party=style==BOOK_PARTY;
    int match=style==BOOK_MATCH,gain=style==BOOK_KILL_GAIN;
    int n=places || party?3:2;
    for(int j=0;j<n;j++) {
        int x=25+420*j/n;
        if(j)gd_rect(c,x-1,y-21,1,42,0xff495d94);
        int map=-1,id=0;
        const char *label,*value;
        char buf[40];
        if(places) {
            static const char *const tags[]={"Enemy","Friendly","Temple"};
            static const char *const desc[]={"town","town",""};
            map=j;label=tags[j];value=desc[j];
        } else if(party) {
            static const int ids[]={2,10,1};
            static const char *const tags[]={"Knight","Amazon","Fighter"};
            static const char *const ali[]={"81 ALI","90 ALI","74 ALI"};
            id=ids[j];label=tags[j];value=ali[j];
        } else if(match) {
            if(j)map=BOOK_MAP_TOWN;else id=2;
            label=j?"Zeltenia":"Knight (leader)";
            snprintf(buf,sizeof buf,"Compatibility %d",j?70:class_fit(2));
            value=buf;
        } else {
            id=j?(gain?20:38):1;
            label=j?(gain?"Mage, Lv. 10":"Rock Golem, Lv. 8"):(gain?"Fighter, Lv. 8":"Fighter, Lv. 12");
            if(j)snprintf(buf,sizeof buf,"Base ALI %d",class_ali(id));
            else snprintf(buf,sizeof buf,"Current ALI %d",gain?70:40);
            value=buf;
        }
        int shown=map>=0?book_map_icon(c,map,x+6,y-22,44):book_icon(c,id,x+5,y-23,46);
        int tx=x+(shown?56:7);
        pm_label(c,tx,*value?y-10:y,label,11,x+420/n-tx-5,0,PM_IVORY);
        if(*value)pm_label(c,tx,y+10,value,11,x+420/n-tx-5,0,PM_PAPER);
    }
}
static void pm_book(PauseMenu *m,GuideCanvas *c) {
    pm_header(m,c,"Reputation");
    char s[100];
    MenuKeys keys=pm_keys(m->type);
    if(g_wram[0x85a] && g_wram[0x157c]<=100 && g_wram[0xc1a]<=100) {
        snprintf(s,sizeof s,"Rep %d",g_wram[0x157c]);
        pm_label(c,58,26,s,10,78,1,PM_IVORY);
        snprintf(s,sizeof s,"Lord ALI %d",g_wram[0xc1a]);
        pm_label(c,58,42,s,9,78,1,PM_FAINT);
    }
    if(m->pos) {
        pm_forecast_draw(m,c);
        gd_rule(c,244,365,220);
        snprintf(s,sizeof s,"Return to guide / %s",keys.confirm);
        pm_button(m,c,PM_PREVIEW,107,389,274,29,s,0,11);
        return;
    }
    if(m->reveal) {
        pm_panel(c,30,93,428,211,0);
        pm_label(c,244,122,"Story example",15,404,1,PM_GOLD);
        pm_label(c,244,161,"Recruiting Galf",13,402,1,PM_IVORY);
        pm_label(c,244,186,"Lose 15 reputation and 25 Lord ALI.",12,402,1,0xffffb099);
        pm_label(c,244,230,"Declining the same offer",13,402,1,PM_IVORY);
        pm_label(c,244,255,"Gain 5 reputation and 5 Lord ALI.",12,402,1,0xfface9bd);
    } else {
        c->clip_top=67;c->clip_end=331;
        int start=m->scroll/BOOK_STEP;
        for(int i=start>3?start-3:0;i<(int)SDL_arraysize(handbook);i++) {
            int y=78+i*BOOK_STEP-m->scroll;
            if(y>=c->clip_end+12)break;
            const BookLine *line=handbook+i;
            int style=line->style;
            if(style==BOOK_MORE)continue;
            if(style>BOOK_MORE) {
                if(y+BOOK_STEP+29>c->clip_top)pm_figure(c,style,y+BOOK_STEP);
                continue;
            }
            if(y+12<c->clip_top)continue;
            if(style==BOOK_TABLE) {
                if(!(i%2))gd_box(c,22,y-10,426,21,2,PM_BLUE);
                const char *a=line->text;
                for(int k=0;k<4 && a;k++) {
                    const char *end=strchr(a,'|');
                    snprintf(s,sizeof s,"%.*s",end?(int)(end-a):(int)strlen(a),a);
                    pm_label(c,75+106*k,y,s,11,101,1,handbook[i-1].style==BOOK_TABLE?PM_PAPER:PM_GOLD);
                    a=end?end+1:NULL;
                }
            } else if(style==BOOK_HEAD) {
                gd_box(c,22,y-10,426,21,3,0xff293375);
                gd_gem(c,33,y,4);
                pm_label(c,45,y,line->text,13,395,0,PM_GOLD);
            } else {
                Uint32 col=style==BOOK_GAIN?0xfface9bd:style==BOOK_LOSS?0xffffb099:
                    style==BOOK_WARN?PM_GOLD:style==BOOK_NOTE?PM_FAINT:PM_PAPER;
                pm_label(c,28,y,line->text,12,418,0,col);
            }
        }
        c->clip_top=c->clip_end=0;
    }
    pm_rail(m,c,1);
    gd_rule(c,244,342,220);
    if(m->scroll==BOOK_END){
        snprintf(s,sizeof s,"%s examples / %s",m->reveal?"Hide":"Show",keys.detail);
        pm_button(m,c,PM_REVEAL,24,370,207,31,s,0,11);
    } else {
        pm_label(c,126,370,m->type<0?(DESKTOP_MAC?"Swipe or use arrows":"Scroll with wheel or arrows"):"Up / down to scroll",11,207,1,PM_FAINT);
    }
    snprintf(s,sizeof s,"Town preview / %s",keys.confirm);
    pm_button(m,c,PM_PREVIEW,244,370,220,31,s,0,11);
    if(m->type<0)snprintf(s,sizeof s,"Home / End to jump. Q / E to scroll faster.");
    else snprintf(s,sizeof s,"%s / %s to scroll faster",guide_layout(m->type).lb,guide_layout(m->type).rb);
    pm_label(c,244,398,s,10,432,1,PM_FAINT);
}
static void pm_paint(PauseMenu *m,GuideCanvas *c) {
    static const char *const labels[]={"Game Paused","Sounds","Controls","Save State","Reputation","Classes","Items","Speed","Quit"};
    m->hits=0;
    gd_prepare();
    if(m->page==PM_HOME){pm_home_paint(m,c,labels);return;}
    if(m->page==PM_CONTROLS){pm_controls(m,c);return;}
    if(m->page==PM_ITEMS){pm_items(m,c);return;}
    if(m->page==PM_CLASSES){pm_class_card(m,c);return;}
    if(m->page==PM_REP){pm_book(m,c);return;}
    pm_header(m,c,labels[m->page]);
    if(m->page==PM_QUIT) {
        pm_label(c,212,97,"Return to your Mundane Life?",17,378,1,PM_PAPER);
        pm_button(m,c,0,56,154,138,40,"Yes",m->row==0,15);
        pm_button(m,c,1,230,154,138,40,"No",m->row==1,15);
    } else if(m->page==PM_SOUNDS || m->page==PM_SPEED) {
        int audio=m->page==PM_SOUNDS;
        for(int i=0;i<2;i++) {
            int v=m->values[(audio?0:2)+i],y=93+102*i;
            pm_label(c,44,y,audio?(i?"Sound effects":"Music"):(i?"Combat":"Map"),15,252,0,i==m->row?PM_IVORY:PM_PAPER);
            if(i==m->row)gd_gem(c,29,y,5);
            if(audio) {
                char pct[16];snprintf(pct,sizeof pct,"%d%%",v);
                pm_label(c,437,y+32,pct,14,51,1,PM_IVORY);
                pm_zone(m,i,21,y-21,445,83);
                if(i) {
                    char preview[42];
                    snprintf(preview,sizeof preview,"Play effect / %s",pm_keys(m->type).detail);
                    pm_button(m,c,PM_PLAY,286,y,173,27,preview,0,11);
                }
                pm_panel(c,38,y+21,364,22,0);
                int filled=(v*352+50)/100;
                gd_rect(c,44,y+26,filled,13,0xffae6020);
                gd_rect(c,44,y+26,filled,9,PM_GOLD);
                gd_rect(c,44,y+26,filled,2,PM_IVORY);
                for(int k=1;k<10;k++)gd_rect(c,44+352*k/10,y+26,1,13,0xff644876);
                gd_disk(c,44+filled,y+32,10,0xff161439);
                gd_gem(c,44+filled,y+32,10);
                pm_zone(m,PM_SLIDER+i,29,y+11,382,43);
            } else {
                for(int k=0;k<4;k++) {
                    char speed[]="1x";speed[0]+=k;
                    pm_button(m,c,PM_VALUE+4*i+k,41+104*k,y+39,92,39,speed,v==k+1,16);
                }
            }
        }
        gd_rule(c,244,268,208);
        char info[100];
        if(audio && m->type>=0) snprintf(info,sizeof info,"Up / down choose a bar. Left / right adjust by 1%%.");
        else if(audio) snprintf(info,sizeof info,"Left / right adjust by 1%%. Drag the gem or scroll.");
        else if(m->type<0)snprintf(info,sizeof info,"1-4 set this speed. In play they change the active speed.");
        else snprintf(info,sizeof info,"Left / right set the speed. Tap %s to cycle it.",guide_layout(m->type).rt);
        pm_label(c,244,291,info,11,430,1,PM_FAINT);
    } else if (m->page==PM_SAVE) {
        pm_button(m,c,0,74,87,340,36,"Create save state",m->row==0,14);
        for(int i=0;i<STATE_SLOTS;i++) {
            int y=137+i*39;
            pm_panel(c,28,y-17,432,34,m->row==i+1);
            char num[]="1";num[0]+=i;
            pm_label(c,51,y,num,13,25,1,PM_GOLD);
            const char *t=m->valid[i]>0?m->stamp[i]:m->valid[i]?"Unreadable":"Empty";
            pm_label(c,83,y,t,12,233,0,m->valid[i]>0?PM_PAPER:PM_FAINT);
            if(m->valid[i]>0)pm_label(c,395,y,i?"Load":"Load latest",11,109,1,PM_IVORY);
            pm_zone(m,i+1,28,y-17,432,34);
        }
        pm_label(c,244,340,*m->notice?m->notice:rename_active()?"Finish renaming before saving or loading.":
                 "The five newest states are kept. Select one to load.",11,432,1,PM_FAINT);
    }
}
static void pm_day_prompt(const PauseMenu *m,GuideCanvas *c) {
    int shown=m->days.show,classes=m->page==PM_CLASSES;
    const char *text=m->type<0?(shown?"Click to Hide":"*Click for Spoiler*"):
                               (shown?"to Hide":"for Spoiler");
    int size=shown?10:11,y=shown?53:47;
    int icon=gd_days_icon_width(m->type,classes);
    int x=DAY_W-(icon+6+gd_measure(text,size))/2;
    gd_days_icon(c,x+icon/2,y,m->type,classes);
    pm_label(c,x+icon+6,y,text,size,DAY_W*2-icon-24,0,m->days.hot?PM_PAPER:PM_GOLD);
}

static void pm_day_paint(const PauseMenu *m,GuideCanvas *c) {
    const MapDays *d=&m->days;
    const int w=DAY_W*2,h=DAY_H*2,mid=w/2;
    const int remaining=d->limit-d->elapsed;
    const int warning=d->show && remaining<=0;
    Uint32 accent=warning?0xffffab8b:PM_GOLD;
    c->count=c->clip_top=c->clip_end=0;
    memset(c->px,0,h*sizeof c->px[0]);
    gd_box(c,0,0,w,h,7,0xff08091d);
    gd_box(c,2,2,w-4,h-4,6,warning?0xff953a35:0xffac6920);
    gd_box(c,3,3,w-6,h-6,5,d->hot?PM_IVORY:accent);
    gd_box(c,4,4,w-8,h-8,4,d->hot?0xff283779:PM_BLUE);
    gd_rect(c,10,4,w-20,1,0xff5a649a);
    char title[48],detail[56];
    if(!d->show) {
        pm_label(c,mid,20,"Map Days Until Rep Loss",10,172,1,PM_IVORY);
        gd_rule(c,mid,33,78);
        pm_day_prompt(m,c);
        return;
    }
    if(remaining>0) {
        snprintf(title,sizeof title,"Map Days Until Rep Loss");
        snprintf(detail,sizeof detail,"%d Day%s Remaining",remaining,remaining==1?"":"s");
    } else {
        if(!remaining)snprintf(title,sizeof title,"%s",d->cleared?"Cleared Map":"Last Safe Day");
        else snprintf(title,sizeof title,"%d Rep Lost to Time",d->lost);

        // The last safe day and all subsequent days share the same
        // next-noon clock. At zero a check can occur without a debit.
        int left=d->minutes_to_noon;
        const char *prefix=d->at_floor?"Next check":"Lose 1 Rep";
        if(left<0)snprintf(detail,sizeof detail,"%s",d->at_floor?"Next check at noon":"Next noon costs 1 Rep");
        else if(!left)snprintf(detail,sizeof detail,"%s",d->at_floor?"Rep check now":"1 Rep due now");
        else if(left<60)snprintf(detail,sizeof detail,"%s in %dm",prefix,left);
        else if(left%60)snprintf(detail,sizeof detail,"%s in %dh %02dm",prefix,left/60,left%60);
        else snprintf(detail,sizeof detail,"%s in %dh",prefix,left/60);
    }
    pm_label(c,mid,14,title,10,172,1,warning?accent:PM_IVORY);
    pm_label(c,mid,30,detail,11,176,1,warning?0xffffc59d:0xfface9bd);
    gd_rule(c,mid,40,76);
    pm_day_prompt(m,c);
}

static void pm_day_draw(PauseMenu *m,SDL_Renderer *ren) {
    MapDays *d=&m->days;
    if(!d->active)return;
    int status=gd_size(&d->image,ren,DAY_W*2,DAY_H*2);
    if(!status)return;
    if(status==2 || d->dirty) {
        static GuideCanvas canvas;
        pm_day_paint(m,&canvas);
        if(!gd_upload(&d->image,&canvas,DAY_W*2,DAY_H*2))return;
        d->dirty=0;
    }
    gd_blit(&d->image,ren,DAY_X,DAY_Y,DAY_W*2,DAY_H*2);
}

static void pm_dimensions(PauseMenu *m) {
    static const int widths[]={PM_HOME_W,488,488,488,488,488,488,488,424};
    static const int heights[]={PM_HOME_H,320,340,372,420,420,420,320,210};
    m->pw=widths[m->page];m->ph=heights[m->page];
}
static void pm_draw(PauseMenu *m,SDL_Renderer *ren,int type) {
    pm_dimensions(m);
    int w=m->pw+4,h=m->ph+4;
    SDL_Rect dest=pm_layout(m);
    int status=gd_size(&m->menu,ren,2*dest.w,2*dest.h);
    if(!status)return;
    if(m->dirty || status==2 || m->type!=type) {
        static GuideCanvas c;
        if(m->type!=type) {
            m->days.dirty=1;
            if(type>=0)m->days.hot=0;
        }
        m->type=type;
        pm_paint(m,&c);
        if(!gd_upload(&m->menu,&c,w,h))return;
        m->dirty=0;
    }
    SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren,4,4,21,118);
    SDL_RenderFillRect(ren,NULL);
    SDL_SetRenderDrawColor(ren,0,0,0,255);
    SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_NONE);
    gd_blit(&m->menu,ren,pm_left(m),pm_top(m),2*dest.w,2*dest.h);
    pm_day_draw(m,ren);
}
static void pm_speed_badge(PauseMenu *m,SDL_Renderer *r,int scene) {
    if(!scene) return;
    int rate=m->values[scene+1],w=44,h=22;
    int status=gd_size(&m->badge,r,w,h);
    if(!status)return;
    if(status==2 || m->prev_rate!=rate) {
        static GuideCanvas c;
        gd_prepare();c.count=0;
        memset(c.px,0,h*sizeof c.px[0]);
        gd_box(&c,0,0,w,h,4,0xff090a24);
        gd_box(&c,1,1,w-2,h-2,3,PM_GOLD);
        gd_box(&c,2,2,w-4,h-4,2,0xff15205b);
        char s[]="1x";s[0]+=rate-1;
        pm_label(&c,22,11,s,12,29,1,PM_IVORY);
        if(!gd_upload(&m->badge,&c,w,h))return;
        m->prev_rate=rate;
    }
    gd_blit(&m->badge,r,4,4,w,h);
}
