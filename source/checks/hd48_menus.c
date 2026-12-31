// Verify home and class-card geometry, click projection with the countdown present,
// all sound values and speed pairs. Only run with a private --user folder.
#define __wrap_headless_run prior_manual
#include "hd42_manual.c"
#undef __wrap_headless_run
static int pages,lines,hits,squeezed,clipped,raster;
static void inspect(PauseMenu *m) {
    pm_paint(m,&page);
    assert(page.count>1 && page.count<96 && m->hits<42);
    SDL_Rect r=pm_layout(m);
    assert(r.x>=0 && r.x+r.w<=256+2*ui_margin && r.y>=0 && r.y+r.h<=224);
    if(m->days.active)assert(r.x>=DAY_X+DAY_W+DAY_GAP || r.y>=DAY_Y+DAY_H+DAY_GAP);
    for(int i=0;i<page.count;i++) {
        GuideLine *l=page.lines+i;
        int natural=gd_measure(l->s,l->size),w=natural>l->limit?l->limit:natural;
        int x=l->x-(l->center?w/2:0);
        if (x<0 || x+w>m->pw+4 || l->y-l->size/2<0 || l->y+l->size/2>m->ph+4) {
            if (clipped<5)fprintf(stderr,"Out of bounds %u %d %d, %s\n",m->page,x,l->y,l->s);
            clipped++;
        }
        if (natural>l->limit) {
            if(squeezed<15)fprintf(stderr,"Compressed %d %d %d id %d %s\n",m->page,natural,l->limit,m->book_index,l->s);
            squeezed++;
        }
        lines++;
    }
    for(int i=0;i<m->hits;i++){
        SDL_Rect h=m->hit[i].rect;
        int x=r.x+(h.x+h.w/2)*r.w/(m->pw+4), y=r.y+(h.y+h.h/2)*r.h/(m->ph+4);
        SDL_Point pt=pm_local_point(m,x,y);
        assert(SDL_PointInRect(&pt,&h));
        hits++;
    }
    if(!(pages%31)) {
        gd_raster(&page,m->pw+4,m->ph+4,image[0],GD_TW,2*r.w,2*r.h);
        raster++;
    }
    pages++;
}
// Project each visible label, not only the center of its button. Headings
// must remain outside the nine hit areas even with the map tracker active.
static void home_layout(PauseMenu *m) {
    static const char *const names[]={
        "Sounds","Controls","Save State","Reputation","Classes","Items","Speed","Quit","Resume"
    };
    pm_dimensions(m);
    inspect(m);
    SDL_Rect panel=pm_layout(m);
    assert(m->hits==(int)SDL_arraysize(names));
    int found[SDL_arraysize(names)]={0},headings=0;
    for(int i=0;i<m->hits;i++)for(int j=0;j<i;j++)
        assert(!SDL_HasIntersection(&m->hit[i].rect,&m->hit[j].rect));
    for(int i=0;i<page.count;i++) {
        GuideLine *l=page.lines+i;
        int w=gd_measure(l->s,l->size);
        assert(w<=l->limit);
        int choice=-1;
        for(int j=0;j<m->hits;j++)if(!strcmp(l->s,names[j])) {
            choice=j;found[j]++;
        }
        if(!strcmp(l->s,"Game Options")) {assert(l->x<m->pw/2);headings|=1;}
        if(!strcmp(l->s,"Field Guide")) {assert(l->x>m->pw/2);headings|=2;}
        for(int dx=-1;dx<=1;dx++) {
            int x=panel.x+(l->x+dx*(w/2))*panel.w/(m->pw+4);
            int y=panel.y+l->y*panel.h/(m->ph+4);
            SDL_Point pt=pm_local_point(m,x,y);
            int action=-1;
            for(int j=0;j<m->hits;j++)
                if(SDL_PointInRect(&pt,&m->hit[j].rect))action=m->hit[j].action;
            assert(action==choice);
        }
    }
    assert(headings==3);
    for(int i=0;i<m->hits;i++)assert(found[i]==1);
}
int __wrap_headless_run(const Options *o) {
    assert(o->load_state && state_load(o->load_state));
    memcpy(before,g_wram,sizeof before);
    book_labels();
    int profiles[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    int widths[]={0,1,16,21,44,71,100,128};
    for(int t=0;t<4;t++){
        PauseMenu home={.open=1,.page=PM_HOME,.type=profiles[t],.hover=-1};
        for(int i=0;i<(int)SDL_arraysize(widths);i++) {
            ui_change_margin(widths[i]);
            for(int active=0;active<2;active++){
                home.days.active=active;
                for(int k=0;k<pm_rows(&home);k++) {
                    home.row=k;
                    home_layout(&home);
                }
            }
        }
        PauseMenu m={.open=1,.page=PM_CLASSES,.pw=488,.ph=420,.type=profiles[t],.hover=-1,.branch=-1};
        for(int id=1;id<=125;id++)for(int view=0;view<3;view++) {
            pm_choose_class(&m,id);
            m.detail=view;
            m.days.active=(id+t+view)%2;
            ui_change_margin(widths[(id+t+view)%8]);
            inspect(&m);
            pm_class_list(&m,id<62?117:1,0);
            assert(m.book_index==id);
            m.days.active^=1;
            ui_change_margin(widths[(id+t+view+3)%8]);
            inspect(&m);
            assert(m.book_index==id && m.detail==view);
        }
        m.ph=320;
        for(int i=0;i<117;i++) {
            int k=i-101;
            m.days.active=i%2;
            ui_change_margin(widths[i%8]);
            m.page=i<101?PM_SOUNDS:PM_SPEED;
            m.row=i%2;
            m.values[0]=i%101;m.values[1]=(100-i%101);
            m.values[2]=k<0?1:k%4+1;m.values[3]=k<0?1:k/4+1;
            inspect(&m);
        }
    }
    assert(!memcmp(before,g_wram,sizeof before));
    printf("%s %d menu layouts, %d sampled rasters, %d lines, %d center-point hit projections. %d constrained labels, %d clipped labels. 125 classes and three tabs, selected on/off screen. All slider values and speed pairs.\n",
        clipped?"FAIL":"PASS",pages,raster,lines,hits,squeezed,clipped);
    return clipped!=0;
}
