// Build against the development executable's objects with --wrap=headless_run.
// ITEM_DIR points to a clean install's data/base. ITEM_SHOTS is optional.
// Run with a private --user profile, --no-sram, --no-mods and --headless 1.
#define __wrap_headless_run prior_manual
#include "hd42_manual.c"
#undef __wrap_headless_run
static int pages_checked,hit_checks,lines_checked,compressed,overlap;
static void snap(PauseMenu *m,int id) {
    if(!getenv("ITEM_SHOTS"))return;
    char path[1024];
    snprintf(path,sizeof path,"%s/card-%d.bmp",getenv("ITEM_SHOTS"),id);
    int w=m->pw+4,h=m->ph+4;
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,2*w,2*h,32,SDL_PIXELFORMAT_ARGB8888);
    assert(s);
    gd_raster(&page,w,h,s->pixels,s->pitch/4,s->w,s->h);
    assert(SDL_SaveBMP(s,path)==0);
    SDL_FreeSurface(s);
}
static FILE *table_open(const char *name) {
    char p[1024],line[256];
    assert(getenv("ITEM_DIR"));
    snprintf(p,sizeof p,"%s/%s.tsv",getenv("ITEM_DIR"),name);
    FILE *f=fopen(p,"r");assert(f && fgets(line,sizeof line,f));
    return f;
}
static void tables(void) {
    FILE *it=table_open("tables/items"),*names=table_open("dialogue/148"),*stores=table_open("tables/shops");
    int sold[201]={0},gear=0,count_use=0,count_shop=0,count_stories=0;
    char line[1024],name[128];
    while(fgets(line,sizeof line,stores)) {
        char *p=line;strtol(p,&p,10);
        for(int i=0;i<5;i++){int k=strtol(p,&p,10);assert(k>=0 && k<=200);sold[k]=1;}
    }
    sold[158]=sold[159]=sold[160]=sold[161]=sold[164]=1;
    item_labels();
    for(int i=1;i<=200;i++) {
        int id,v,x[8]={0};
        assert(fgets(line,sizeof line,it));
        assert(sscanf(line,"%d\t%127[^\t]\t%d%d%d%d%d%d%d%d%d",&id,name,&v,
            x,x+1,x+2,x+3,x+4,x+5,x+6,x+7)==(i<=100?11:3));
        name[strcspn(name,"{")]=0;
        assert(i==id && !strcmp(item_codes[id],name));
        for(int j=0;j<8;j++)assert(item_stat(id,j)==x[j]);
        assert(item_sell_price(id)==5*v);
        assert(item_buy_price(id)==(sold[id]?10*v:-1));
        count_shop+=sold[id];
        assert(fgets(line,sizeof line,names));
        char *s=strchr(line,'"');assert(s);s++;
        s[strcspn(s,"\"{\r\n")]=0;
        assert(!strcmp(item_titles[id],s));
        assert(!!item_use_text(id)==(id>=151 && id<=183));
        assert(!!item_equipment_text(id)==(id<=70));
        assert(!!item_icon_kind(id)==(id<=100));
        count_stories+=!!item_story_text(id);count_use+=!!item_use_text(id);gear+=!!item_icon_kind(id);
    }
    fclose(names);fclose(it);fclose(stores);
    assert(count_shop==22 && gear==100 && count_use==33);
    printf("PASS 200 inventory names, 200 full names, 800 signed stat entries, %d icons, %d use cards, %d story notes, 200 sell and %d shop prices.\n",gear,count_use,count_stories,count_shop);
}
static void geometry(PauseMenu *m) {
    pm_dimensions(m);pm_paint(m,&page);pages_checked++;
    assert(page.count>1 && page.count<96 && m->hits<42);
    SDL_Rect panel=pm_layout(m),lines[96];
    assert(panel.x>=0 && panel.y>=0 && panel.x+panel.w<=256+2*ui_margin && panel.y+panel.h<=224);
    if(m->days.active)assert(panel.x>=DAY_X+DAY_W+DAY_GAP || panel.y>=DAY_Y+DAY_H+DAY_GAP);
    for(int n=0;n<m->hits;n++) {
        SDL_Rect h=m->hit[n].rect;
        int x=panel.x+(h.x+h.w/2)*panel.w/(m->pw+4),y=panel.y+(h.y+h.h/2)*panel.h/(m->ph+4);
        SDL_Point pt=pm_local_point(m,x,y);
        assert(SDL_PointInRect(&pt,&h));
        for(int j=0;j<m->hits;j++)if(j!=n)assert(!SDL_PointInRect(&pt,&m->hit[j].rect));
        hit_checks++;
    }
    char shown[512]="";
    for(int n=0;n<page.count;n++) {
        GuideLine *l=page.lines+n;
        int w=gd_measure(l->s,l->size);
        if(w>l->limit && compressed++<10)fprintf(stderr,"Compressed %s %d/%d\n",l->s,w,l->limit);
        if(w>l->limit)w=l->limit;
        SDL_Rect r={l->x-(l->center?w/2:0),l->y-l->size/2,w,l->size};
        assert(r.x>=0 && r.x+w<=m->pw+4 && r.y>=0 && r.y+r.h<=m->ph+4);
        for(int j=0;j<n;j++)if(SDL_HasIntersection(lines+j,&r) && overlap++<10)
            fprintf(stderr,"Overlap %s with %s\n",page.lines[j].s,l->s);
        lines[n]=r;lines_checked++;
        if(m->page==PM_ITEMS && l->x==187 && l->y>=181 && l->y<330) {
            size_t len=strlen(shown);
            snprintf(shown+len,sizeof shown-len,"%s%s",len?" ":"",l->s);
        }
    }
    if(m->page==PM_ITEMS && !m->items.places) {
        int id=m->items.ids[m->items.selected];
        const char *note=item_usable(id)?item_use_text(id):item_card_text(id);
        if(note && !strstr(shown,note)) {
            fprintf(stderr,"Note %d missing text: %s [%s]\n",id,note,shown);abort();
        }
    }
}
static void click(PauseMenu *m,int action) {
    SDL_Rect r=pm_layout(m);
    for(int k=0;k<m->hits;k++)if(m->hit[k].action==action) {
        SDL_Rect h=m->hit[k].rect;
        SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};
        e.button.x=r.x+(h.x+h.w/2)*r.w/(m->pw+4);
        e.button.y=r.y+(h.y+h.h/2)*r.h/(m->ph+4);
        e.button.button=SDL_BUTTON_LEFT;
        pm_event(m,&e,1);return;
    }
    assert(!"missing hit zone");
}
static void key(PauseMenu *m,SDL_Keycode s) {
    SDL_Event k={.type=SDL_KEYDOWN};k.key.keysym.sym=s;pm_event(m,&k,0);
}
static void navigate(PauseMenu *m) {
    ItemList *l=&m->items;
    pm_page(m,PM_HOME);geometry(m);
    click(m,PM_ITEMS-1);assert(m->page==PM_ITEMS);geometry(m);
    click(m,3);assert(l->selected==3);
    SDL_Event w={.type=SDL_MOUSEWHEEL};w.wheel.y=-23;
#if SDL_VERSION_ATLEAST(2,0,18)
    w.wheel.preciseY=-23;
#endif
    pm_event(m,&w,1);assert(l->top==23 && l->selected==3);
    geometry(m);click(m,PM_RAIL);assert(l->top>23 && l->selected==3);
    SDL_Event e={.type=SDL_MOUSEBUTTONUP};pm_event(m,&e,1);assert(!m->drag);
    key(m,SDLK_END);assert(l->focus==199 && l->selected==3);
    key(m,SDLK_RETURN);assert(l->selected==199);
    key(m,SDLK_HOME);key(m,SDLK_x);assert(l->selected==0);
    key(m,SDLK_RIGHT);assert(l->filter==1 && l->count==100);
    key(m,SDLK_r);assert(l->sort==1);
    geometry(m);click(m,PM_ORDER);assert(l->sort==2);
    click(m,PM_CATEGORY);assert(l->filter==2 && l->count==50);
    pm_nav(m,0x40);assert(l->sort==3);
    pm_nav(m,0x400);assert(l->selected==1);
    pm_nav(m,0x10);assert(l->selected==10);
    pm_nav(m,0x200);assert(l->filter==1);
    pm_nav(m,0x8000);assert(m->page==PM_HOME && m->row==PM_ITEMS-1);
    geometry(m);click(m,PM_SPEED-1);assert(m->page==PM_SPEED);
    pm_go(m,PM_BACK);geometry(m);click(m,PM_QUIT-1);assert(m->page==PM_QUIT && m->row==1);
    pm_nav(m,0x80);assert(m->page==PM_HOME && !m->quit);
    geometry(m);click(m,PM_QUIT);assert(!m->open && !m->quit);
}
#include "hd50_locations.h"
int __wrap_headless_run(const Options *o) {
    if(o->load_state)assert(state_load(o->load_state));
    setbuf(stdout,NULL);
    memcpy(before,g_wram,sizeof before);tables();check_locations();
    const int types[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    const int widths[]={0,21,71,128},counts[]={200,100,50,20,30,33,67};
    for(int t=0;t<4;t++)for(int i=0;i<4;i++)for(int d=0;d<2;d++) {
        ui_change_margin(widths[i]);
        PauseMenu m={.open=1,.type=types[t],.days={.active=d}};
        navigate(&m);
        if(t==0 && !i && !d) {
            m.row=PM_ITEMS-1;geometry(&m);snap(&m,0);
        }
    }
    for(int t=0;t<4;t++) {
        PauseMenu m={.open=1,.type=types[t]};pm_page(&m,PM_ITEMS);
        ItemList *l=&m.items;
        for(int f=0;f<7;f++)for(int s=0;s<(f>=5?3:11);s++) {
            l->filter=f;l->sort=s;item_build(l);assert(l->count==counts[f]);
            int seen[201]={0};
            for(int n=0;n<l->count;n++){
                int id=l->ids[n];
                assert(id>0 && id<=200 && !seen[id]++);
                assert(!f || (f==1 && id<=100) || item_group(id)==f);
                if(n)assert(item_before(l->ids[n-1],id,s));
                if((!f && !s) || n%9==0 || n==l->count-1) {
                    l->selected=n;l->top=pm_bound(n-4,0,item_range(l));
                    ui_change_margin(widths[(t+n)%4]);m.days.active=(n+t)%2;
                    geometry(&m);
                    if(!t && !f && !s && (id==7 || id==64 || id==100 || id==155 || id==159 || id==121 || id==170 || id==199 || n==0))snap(&m,id);
                    if(t==2 && f==1 && s==3 && !n)snap(&m,201);
                }
            }
        }
    }
    assert(!memcmp(before,g_wram,sizeof before));
    printf("%s %d layouts, %d text lines, %d hit checks. %d compressed, %d overlapping. No WRAM changes.\n",overlap||compressed?"FAIL":"PASS",pages_checked,lines_checked,hit_checks,compressed,overlap);
    return overlap || compressed;
}
