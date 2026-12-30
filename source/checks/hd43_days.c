// Reuse the HD38 glyph and bounding-box checks for the new panels.
// Run against the generated checkpoints from hd38_campaign.sh.
#define __wrap_headless_run hd38_legacy_run
#include "hd38_font.c"
#undef __wrap_headless_run
static unsigned gates,rects;
static int fixture(const char *name,int i,int expected) {
    char path[2048];
    snprintf(path,sizeof path,"%s/%s_%02d.state",getenv("STAGES"),name,i);
    if(i<0)snprintf(path,sizeof path,"%s/%s.state",getenv("STAGES"),name);
    assert(state_load(path));
    int ctx=guide_page(-1);
    MapDays d={0};
    days_read(&d,ctx);
    if(d.active!=expected)fprintf(stderr,"%s %d active=%d ctx=%d mode=%d stack=%04x cleared=%d day=%d limit=%d\n",
        name,i,d.active,ctx,ram8(0x14),ram16(0x1ffe),d.cleared,d.elapsed,d.limit);
    gates++;
    return d.active==expected;
}
static void fixtures(void) {
    int ok=1;
    for(int i=0;i<29;i++){
        ok &= fixture("field",i,1);
        ok &= fixture("combat",i,1);
        if(i!=24) {
            ok &= fixture("world",i,0);
            ok &= fixture("save",i,0);
        }
    }
    ok &= fixture("entry1",-1,1);
    const char *other[]={"credits_24","final_24","opening_00","question_00","roll_24","story_24","tarot_00","title_00"};
    for(int i=0;i<(int)SDL_arraysize(other);i++)ok &= fixture(other[i],-1,0);
    assert(ok);
    assert(fixture("field",0,1));
    unsigned ignored[]={GUIDE_TITLE_NEW,GUIDE_TITLE_BOTH,GUIDE_INTRO,GUIDE_WORLD,GUIDE_WORLD_MENU,GUIDE_RESULTS,
                       GUIDE_NEW_NAME,GUIDE_NAME_OK,GUIDE_SPLASH,GUIDE_WAIT|GUIDE_ENDING};
    for(unsigned k=0;k<SDL_arraysize(ignored);k++) {
        MapDays d={.show=1,.active=1};days_read(&d,ignored[k]);
        assert(!d.active && d.show);
    }
    printf("PASS %u fixture loads including 29 battlefields, 29 combats and 10 stale stage exclusions.\n",gates);
}
static void card_cases(int type,int page) {
    PauseMenu m={.open=1,.page=page,.type=type,.days={.active=1,.limit=7}};
    MapDays *d=&m.days;
    for(int cleared=0;cleared<2;cleared++)for(int shown=0;shown<2;shown++) {
        d->show=shown;d->cleared=cleared;d->limit=cleared?0:7;
        int counts[]={0,1,2,3,4,5,6,7,8,9,17,107,1007,10007,65535};
        for(unsigned i=0;i<SDL_arraysize(counts);i++) {
            d->elapsed=counts[i];d->lost=d->elapsed>d->limit?d->elapsed-d->limit:0;
            d->minutes_to_noon=1439;pm_day_paint(&m,&c);check(DAY_W*2,DAY_H*2);
            GuidePad pad=guide_layout(type);
            int face=type>=0 && page!=PM_CLASSES, trigger=type>=0 && !face;
            int label=trigger || (face && pad.face);
            assert(c.count==2+shown+label);
            if(!shown)assert(!strcmp(c.lines[0].s,"Map Days Until Rep Loss"));
            GuideLine *prompt=&c.lines[c.count-1];
            assert(strstr(prompt->s,shown?"to Hide":"for Spoiler"));
            if(type<0)assert(strstr(prompt->s,"Click"));
            if(trigger)assert(!strcmp(c.lines[c.count-2].s,pad.rt));
            if(face && pad.face)assert(!strcmp(c.lines[c.count-2].s,pad.pro?"Y":"X"));
            // Verify that the graphic itself is present and separated from
            // the prompt, including unlettered PS and generic gamepad faces.
            int w=gd_days_icon_width(type,page==PM_CLASSES),x=prompt->x-6-w;
            int y=prompt->y,highlight=0;
            assert(x>5 && y+10<DAY_H*2-4);
            for(int yy=y-8;yy<=y+8;yy++)for(int xx=x;xx<x+w;xx++){
                uint32_t pixel=c.px[yy][xx];
                highlight+=pixel==(type<0?0xffffd46a:face&&pad.ps?0xffff9bd1:
                                   face?0xff8195b7:0xffaabde2);
            }
            assert(highlight>5);
        }
    }
}
static void guides_with_days(int type) {
    PauseMenu m={.type=type,.page=PM_CONTROLS,.hover=-1,.days={.active=1}};
    char help[120];c.count=0;gd_days_help(&c,286,type,0xffffffff);
    int found=0;
    for(int i=0;i<c.count;i++)if(strstr(c.lines[i].s,"Map Days")) {
        strcpy(help,c.lines[i].s);found++;
    }
    assert(found==1 && strstr(help,"pause menu"));
    for(int ctx=0;ctx<GUIDE_PAGE_COUNT;ctx++) {
        MapDays d={0};days_read(&d,ctx);
        if(!d.active)continue;
        if(type<0)gd_keyboard_layout(&c,ctx);else gd_pad_layout(&c,type,0,ctx);
        gd_days_footer(&c,type);check(GD_TW,GD_TH+32);
        int seen=0;
        for(int i=0;i<c.count;i++)seen+=!strcmp(c.lines[i].s,help);
        assert(seen==1);
        m.context=ctx;m.hits=0;
        pause_paint(&m);
        int matches=0;
        for(int i=0;i<c.count;i++)matches+=!strcmp(c.lines[i].s,help);
        assert(matches==1);
    }
}
// Use time since the last safe noon as an independent oracle. The
// production calculation uses wall-clock hours and minutes instead.
static void last_day(void) {
    static Uint8 saved[sizeof g_wram];
    memcpy(saved,g_wram,sizeof saved);
    int stage=ram8(0x15fc),n=0;
    for(int revisit=0;revisit<=1;revisit++)for(int run=0;run<3;run++){
        int late=run?3:0;
        g_wram[0x157c]=run==2?0:50;
        PauseMenu m={.open=1,.page=PM_HOME,.type=-1,.days={.show=1}};
        g_wram[0x1723+stage]=revisit;
        g_wram[0x1657]=late+(revisit?0:ram16(0x1655));
        for(int elapsed=0;elapsed<24*60;elapsed++){
            int hour=(12+elapsed/60)%24,minute=elapsed%60;
            g_wram[0x1571]=hour;g_wram[0x1572]=minute;g_wram[0x1573]=0;
            days_read(&m.days,GUIDE_PLAY);
            assert(m.days.active && m.days.show && m.days.minutes_to_noon==1440-elapsed);
            pm_day_paint(&m,&c);check(DAY_W*2,DAY_H*2);
            assert(m.days.lost==late && m.days.at_floor==(run==2));
            assert(!strcmp(c.lines[0].s,late?"3 Rep Lost to Time":revisit?"Cleared Map":"Last Safe Day"));
            char expect[64];int h=(1440-elapsed)/60,mm=(1440-elapsed)%60;
            const char *prefix=run==2?"Next check":"Lose 1 Rep";
            if(!mm)snprintf(expect,sizeof expect,"%s in %dh",prefix,h);
            else if(!h)snprintf(expect,sizeof expect,"%s in %dm",prefix,mm);
            else snprintf(expect,sizeof expect,"%s in %dh %02dm",prefix,h,mm);
            assert(!strcmp(c.lines[1].s,expect));n++;
            m.days.show=0;pm_day_paint(&m,&c);
            assert(c.count==2 && !strcmp(c.lines[0].s,"Map Days Until Rep Loss") &&
                   !strcmp(c.lines[1].s,"*Click for Spoiler*"));
            m.days.show=1;
        }
        g_wram[0x1572]=60;days_read(&m.days,GUIDE_PLAY);
        assert(m.days.minutes_to_noon<0);
        pm_day_paint(&m,&c);assert(!strcmp(c.lines[1].s,run==2?"Next check at noon":"Next noon costs 1 Rep"));
    }
    memcpy(g_wram,saved,sizeof saved);
    printf("PASS %d minute labels before and after the first loss, including zero Rep, plus hidden prompts on fresh and cleared maps.\n",n);
}
static void geometry(void) {
    SDL_Rect card={DAY_X,DAY_Y,DAY_W,DAY_H};
    const int margins[]={0,10,28,48,71,100,133};
    for(unsigned j=0;j<SDL_arraysize(margins);j++) {
        ui_change_margin(margins[j]);
        PauseMenu m={.open=1,.type=-1,.context=GUIDE_PLAY,.values={100,100,2,1},.days={.active=1}};
        for(int page=PM_HOME;page<=PM_QUIT;page++) {
            pm_page(&m,page);pause_paint(&m);
            SDL_Rect panel=pm_layout(&m);
            assert(!SDL_HasIntersection(&card,&panel));
            assert(panel.x>=0 && panel.x+panel.w<=256+2*ui_margin && panel.y>=0 && panel.y+panel.h<=224);
            for(int i=0;i<m.hits;i++) {
                SDL_Rect r=m.hit[i].rect;
                int x=panel.x+(r.x+r.w/2)*panel.w/(m.pw+4);
                int y=panel.y+(r.y+r.h/2)*panel.h/(m.ph+4);
                SDL_Point p=pm_local_point(&m,x,y);
                assert(SDL_PointInRect(&p,&r));rects++;
            }
            for(int k=0;k<6;k++) {
                SDL_Event e={.type=SDL_MOUSEBUTTONDOWN};e.button.button=SDL_BUTTON_LEFT;
                e.button.x=card.x+(k%2?card.w-1:0);e.button.y=card.y+(k/2%2?card.h-1:0);
                if(k>=4)e.button.x+=(k%2?1:-1);
                int before=m.days.show;pm_event(&m,&e,1);
                assert(m.page==page && m.open && m.days.show==(before^(k<4)));
            }
        }
    }
    ui_change_margin(0);
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_sram && o->no_mods && getenv("STAGES"));
    fixtures();last_day();
    for(unsigned t=0;t<SDL_arraysize(types);t++) {
        for(int page=0;page<=PM_QUIT;page++)card_cases(types[t],page);
        guides_with_days(types[t]);
    }
    geometry();
    printf("PASS %d panels, %d text lines, %d glyph draws at %zu heights across %zu input profiles. %u hit targets across 7 widths.\n",
           panels,lines,letters,SDL_arraysize(heights),SDL_arraysize(types),rects);
    return 0;
}
