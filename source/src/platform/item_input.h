// The list can move independently of the pinned card, as in Classes.
// List actions are row offsets, never item IDs or indices from an older sort.
#pragma once
enum { PM_CATEGORY=190, PM_ORDER, PM_PLACES, PM_PLACES_PREV, PM_PLACES_NEXT, PM_PLACES_RAIL };
enum { PLACES_ROWS=13, PLACES_STEP=6, PLACES_RAIL_Y=107, PLACES_TRAVEL=174 };

static int pm_location_limit(PauseMenu *m);
static void pm_location_reset(PauseMenu *m) {
    ItemList *l=&m->items;
    l->place_top=l->place_max=0;
    l->place_wheel=0;
    m->dirty=1;
}
static void pm_location_toggle(PauseMenu *m) {
    m->items.places=!m->items.places;
    pm_location_reset(m);
    m->hits=0;m->drag=0;m->hover=-1;
}
static void pm_location_scroll(PauseMenu *m,int delta) {
    ItemList *l=&m->items;
    if(!l->places)return;
    // A second event may arrive before the next paint populates the range.
    if(!l->place_max)l->place_max=pm_location_limit(m);
    l->place_top=pm_bound(l->place_top+delta,0,l->place_max);
    m->dirty=1;
}
static int item_range(const ItemList *l) {return l->count>ITEM_ROWS?l->count-ITEM_ROWS:0;}
static void pm_item_scroll(PauseMenu *m,int first) {
    m->items.top=pm_bound(first,0,item_range(&m->items));
    m->items.focus=-1;m->hover=-1;m->dirty=1;
}
static void pm_item_change(PauseMenu *m,int filter,int delta) {
    ItemList *l=&m->items;
    if(filter)l->filter=pm_wrap(l->filter+delta,SDL_arraysize(item_groups));
    else l->sort=pm_wrap(l->sort+delta,l->filter>=5?ITEM_SORT_STAT:(int)SDL_arraysize(item_orders));
    item_build(l);
    pm_location_reset(m);
    m->dirty=1;m->hover=-1;m->drag=0;m->wheel=0;
}
static void pm_item_move(PauseMenu *m,int step,int select) {
    ItemList *l=&m->items;
    int here=l->focus<0?l->selected:l->focus;
    if(here<l->top || here>=l->top+ITEM_ROWS)
        here=step>0?l->top-1:l->top+ITEM_ROWS;
    int n=pm_bound(here+step,0,l->count-1);
    pm_item_scroll(m,pm_bound(l->top,n-ITEM_ROWS+1,n));
    if(select && n!=l->selected)pm_location_reset(m);
    if(select)l->selected=n;
    else l->focus=n;
    m->drag=0;
}
static void pm_item_click(PauseMenu *m,int action) {
    ItemList *l=&m->items;
    if(action==PM_PLACES)pm_location_toggle(m);
    else if(action==PM_PLACES_PREV || action==PM_PLACES_NEXT)
        pm_location_scroll(m,action==PM_PLACES_PREV?-PLACES_STEP:PLACES_STEP);
    else if(action==PM_CATEGORY || action==PM_ORDER)pm_item_change(m,action==PM_CATEGORY,1);
    else if(action>=0 && action<ITEM_ROWS && l->top+action<l->count) {
        if(l->selected!=l->top+action)pm_location_reset(m);
        l->selected=l->top+action;
        l->focus=-1;
    }
}
static int pm_item_key(PauseMenu *m,SDL_Keycode s,int repeat) {
    int step;
    if(m->items.places) {
        switch(s) {
        case SDLK_q:case SDLK_PAGEUP:pm_location_scroll(m,-PLACES_STEP);return 1;
        case SDLK_e:case SDLK_PAGEDOWN:pm_location_scroll(m,PLACES_STEP);return 1;
        case SDLK_HOME:pm_location_scroll(m,-m->items.place_max);return 1;
        case SDLK_END:pm_location_scroll(m,pm_location_limit(m));return 1;
        default:break;
        }
    }
    switch(s) {
    case SDLK_l:if(!repeat)pm_location_toggle(m);return 1;
    case SDLK_UP:case SDLK_w:step=-1;break;
    case SDLK_DOWN:case SDLK_s:step=1;break;
    case SDLK_q:case SDLK_PAGEUP:step=-ITEM_ROWS;break;
    case SDLK_e:case SDLK_PAGEDOWN:step=ITEM_ROWS;break;
    case SDLK_HOME:step=-ITEM_COUNT;break;
    case SDLK_END:step=ITEM_COUNT;break;
    case SDLK_LEFT:case SDLK_a:case SDLK_RIGHT:case SDLK_d:
        if(!repeat)pm_item_change(m,1,(s==SDLK_LEFT || s==SDLK_a)?-1:1);
        return 1;
    case SDLK_r:
        if(!repeat)pm_item_change(m,0,(SDL_GetModState()&KMOD_SHIFT)?-1:1);
        return 1;
    case SDLK_KP_ENTER:case SDLK_RETURN:case SDLK_x:
        if(!repeat && m->items.focus>=0) {
            pm_item_click(m,m->items.focus-m->items.top);
            m->dirty=1;
        }
        return 1;
    default:return 0;
    }
    pm_item_move(m,step,0);
    return 1;
}
