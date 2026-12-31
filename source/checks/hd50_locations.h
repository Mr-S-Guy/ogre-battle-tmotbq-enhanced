// Independent table reads and input/layout checks for the spoiler panel.
// Run from hd50_items.sh with a private, unmodified US installation.
static int location_has(PlaceBook *b,const char *s) {
    for(int n=0;n<b->count;n++)if(!strcmp(b->lines[n].text,s))return 1;
    return 0;
}
static void check_sources(void) {
    static const char *const towns[30]={"","Valna","Latingurue","Lolaima","G'Jiandep",
        "Roseanhels","Fillia","Gontak","Ma'Aksaz","Raloshel","Olesun","Geral Abad",
        "Shik'Ahny","Felala","Nansen","Banbuhl","Shellmat","El Rosario","Hilzabard",
        "Gafelt","Ochiwalong","San Martin","Pillashcapia","Haljaya","Elsmiya","Insala",
        "Ohbia","Kalishinpi","Inohngo","Bright Rock"};
    int stock[30][5]={[29]={159,161,160,158,164}},shop[30]={0};
    int rows=0,normal=0,tickets=0,sold=0,events=0,missing=0,longest=0;
    char line[512],names[30][48];
    FILE *f=table_open("tables/shops");
    for(int i=0;i<29;i++) {
        int k,*p=stock[i];assert(fgets(line,sizeof line,f));
        assert(sscanf(line,"%d%d%d%d%d%d",&k,p,p+1,p+2,p+3,p+4)==6 && k==i+1);
    }
    fclose(f);
    f=table_open("tables/cities");
    while(fgets(line,sizeof line,f)) {
        int stage,s;rows++;
        assert(sscanf(line,"%*d%d%*d%*d%*d%*d%d",&stage,&s)==2 && stage>=1 && stage<=30);
        if(s!=255){assert(s>0 && s<=28 && !shop[stage-1]);shop[stage-1]=s;}
    }
    fclose(f);assert(rows==332 && !shop[0] && shop[29]==shop[26]);
    f=table_open("tables/stage_names");
    for(int stage=0;stage<30;stage++) {
        int k;char title[100];
        assert(fgets(line,sizeof line,f) && sscanf(line,"%d\t%99[^\r\n]",&k,title)==2 && k==stage+1);
        item_map_name(stage,names[stage]);
        assert(!strcmp(names[stage],title+(!strncmp(title,"The ",4)?4:0)));
        int seen[30]={0};
        for(int n=0;n<30;n++){
            int v=item_stage_order(n,stage);
            assert(v>=0 && v<30 && !seen[v]++ && (n || v==stage));
        }
    }
    fclose(f);
    for(int id=1;id<=200;id++) {
        int n=0,gift=0;PlaceBook b={0};
        int shops=item_shops(&b,id,-1);
        for(int s=0;s<30;s++) {
            int found=0;
            for(int j=0;j<5;j++)found|=stock[s][j]==id;
            assert(item_in_stock(id,s)==found);
            if(s==29 && found){assert(location_has(&b,"Trade Ticket shop"));tickets++;n++;}
        }
        for(int stage=1;stage<30;stage++)for(int j=0;j<5;j++)if(stock[shop[stage]][j]==id) {
            int match=0;
            for(int v=0;v<b.count;v++)
                if(!strcmp(b.lines[v].text,names[stage]) && !strcmp(b.lines[v].town,towns[stage]))match++;
            if(match!=1)fprintf(stderr,"Missing #%d shop on %s in %s\n",id,names[stage],towns[stage]);
            assert(match==1);normal++;n++;
        }
        assert(n==shops);sold+=!!n;
        // A currently active battlefield comes first within each section.
        for(int stage=0;stage<30;stage++) {
            item_sources(&b,id,stage);assert(!b.overflow);
            if(stage && item_in_stock(id,shop[stage]))
                assert(b.lines[1].kind==PLACE_LOCAL && !strcmp(b.lines[1].town,towns[stage]));
            if(id>=8 && id<=99) {
                int v=0;
                while(v<b.count && b.lines[v].kind!=PLACE_HERE)v++;
                assert(v<b.count && !strncmp(b.lines[v].text,names[stage],strlen(names[stage])));
            }
        }
        for(size_t k=0;k<SDL_arraysize(item_events);k++)gift|=item_events[k].id==id;
        events+=gift;
        item_sources(&b,id,-1);
        assert(!b.overflow && b.count>0);
        if(b.count>longest)longest=b.count;
        for(int k=0;k<b.count;k++) {
            PlaceLine *p=b.lines+k;
            assert(gd_measure(p->text,10)<=(*p->town?160:265) && gd_measure(p->town,10)<=100);
        }
        assert(location_has(&b,"Event rewards")==gift);
        assert(location_has(&b,"No shop sells this item.")==!shops);
        assert(location_has(&b,"Search areas")==(id>=8 && id<=99));
        assert(location_has(&b,"Random battle drop")==(id>=151 && id<=181));
        int none=location_has(&b,"No verified source");missing+=none;
        assert(none==(id==100 || id==123 || id==125 || id==200));
        if(id==175)for(int i=0;i<5;i++)assert(location_has(&b,item_titles[stock[29][i]]));
    }
    assert(sold==22 && normal==145 && tickets==5 && events==92 && missing==4);
    assert(SDL_arraysize(item_events)==116);
    printf("PASS 145 town listings, 5 ticket listings, 92 event items, 196 sourced, 4 unverified. Longest card %d lines.\n",longest);
}
static void check_locations(void) {
    check_sources();
    const int types[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    const int widths[]={0,21,71,128};
    for(int t=0;t<4;t++) {
        PauseMenu m={.open=1,.type=types[t]};pm_page(&m,PM_ITEMS);
        ItemList *l=&m.items;l->sort=1;item_build(l);
        for(int id=1;id<=200;id++) {
            m.days.active=(id+t)%2;ui_change_margin(widths[(t+id)%4]);
            l->selected=id-1;l->top=pm_bound(id-5,0,item_range(l));
            assert(!l->places && l->ids[l->selected]==id);
            geometry(&m);
            if(!t)click(&m,PM_PLACES);
            else {pm_pad(&m,0x80,1);pm_pad(&m,0x80,1);pm_pad(&m,0,1);}
            assert(l->places && !l->place_top && !m.days.show);
            geometry(&m);
            if((!t && (id==1 || id==8 || id==64 || id==100 || id==159 || id==165 || id==175 || id==188)) ||
               (t==2 && (id==4 || id==151 || id==165 || id==155)))snap(&m,1000+id+1000*t);
            if(l->place_max) {
                key(&m,SDLK_END);assert(l->place_top==l->place_max);
                geometry(&m);key(&m,SDLK_HOME);assert(!l->place_top);
            }
            if(!t)click(&m,PM_PLACES);else pm_pad(&m,0x8000,1);
            pm_pad(&m,0,1);assert(!l->places && l->selected==id-1 && m.page==PM_ITEMS);
        }
        m.days.active=1;l->selected=7;l->top=0;
        key(&m,SDLK_l);assert(l->places);
        assert(pm_item_key(&m,SDLK_l,1) && l->places);
        geometry(&m);assert(l->place_max>60);
        pm_pad(&m,0x4000,1);pm_pad(&m,0,1);assert(l->places && m.days.show);
        pm_pad(&m,0x10,1);assert(l->place_top==PLACES_STEP && l->selected==7);
        m.repeat=SDL_GetTicks();pm_pad(&m,0x10,1);assert(l->place_top==2*PLACES_STEP);
        pm_pad(&m,0,1);pm_nav(&m,0x20);assert(l->place_top==PLACES_STEP);
        pm_nav(&m,0x20);assert(!l->place_top);
        key(&m,SDLK_e);assert(l->place_top==PLACES_STEP);
        key(&m,SDLK_q);assert(!l->place_top);
        click(&m,PM_PLACES_NEXT);assert(l->place_top==PLACES_STEP && l->over_card);
        SDL_Event ev={.type=SDL_MOUSEWHEEL};ev.wheel.y=-3;
#if SDL_VERSION_ATLEAST(2,0,18)
        ev.wheel.preciseY=-3;
#endif
        pm_event(&m,&ev,1);assert(l->place_top==PLACES_STEP+3 && l->top==0);
        ev.wheel.direction=SDL_MOUSEWHEEL_FLIPPED;
        pm_event(&m,&ev,1);assert(l->place_top==PLACES_STEP);
        click(&m,PM_PLACES_PREV);assert(!l->place_top);
        click(&m,PM_PLACES_RAIL);assert(l->place_top>10 && m.drag==4);
        ev.type=SDL_MOUSEBUTTONUP;pm_event(&m,&ev,1);assert(!m.drag);
        geometry(&m);click(&m,6);assert(l->places && l->selected==6 && !l->place_top && !l->over_card);
        ev.type=SDL_MOUSEWHEEL;ev.wheel.direction=SDL_MOUSEWHEEL_NORMAL;
        pm_event(&m,&ev,1);assert(l->top==3 && l->selected==6 && !l->place_top);
        key(&m,SDLK_l);assert(!l->places && m.days.show);
        key(&m,SDLK_l);pm_go(&m,PM_BACK);assert(!l->places && m.page==PM_ITEMS);
        pm_go(&m,PM_BACK);assert(m.page==PM_HOME);
        pm_page(&m,PM_ITEMS);assert(!l->places && !l->place_top);
    }
    puts("PASS item spoiler input, scrolling, card selection, separate tracker, back and re-entry.");
}
