// Test the actual layout and raster code using temporary SDL surfaces.
// No game data, saves or screenshots are embedded in the test.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "core/hdtext.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include "platform/menu_pointer.h"
#include "platform/rename_ui.h"

static GuideCanvas c;
static const int types[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_XBOX360,
    SDL_CONTROLLER_TYPE_PS3,SDL_CONTROLLER_TYPE_PS4,SDL_CONTROLLER_TYPE_PS5,
    SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO,SDL_CONTROLLER_TYPE_UNKNOWN};
static int panels,letters,lines,peak,ratios,shapes;
static const int heights[]={224,336,448,600,720,768,900,1080,1200,1440,2160,4320};

// Each glyph at each used size must put visible ink inside its own
// columns. A duplicate render also exercises cold vs cached masks.
static void ink(unsigned ch,int w,int h) {
    // The two-column title is 23 design pixels tall at up to 8x raster scale.
    enum { max_height=23*8 };
    static uint8_t seen[128][257][max_height+1];
    static uint32_t a[256*2*max_height],b[256*2*max_height];
    assert(ch<128 && gd_ranges[ch][1]!=0 && w>0 && w<=256 && h>0 && h<=max_height);
    if(seen[ch][w][h])return;
    seen[ch][w][h]=1;
    int height=h*2,offset=h/4;
    assert((size_t)w*height<=SDL_arraysize(a));
    memset(a,0,sizeof(uint32_t)*w*height);
    memset(b,0,sizeof(uint32_t)*w*height);
    gd_ink(a,w,w,height,0,offset,w,h,ch,0xffffffff);
    gd_ink(b,w,w,height,0,offset,w,h,ch,0xffffffff);
    assert(!memcmp(a,b,sizeof(uint32_t)*w*height));
    unsigned bright=0;
    for(int i=0;i<w*height;i++)if((a[i]&255)>bright) bright=a[i]&255;
    if(!bright)fprintf(stderr,"Missing ink in %c at %dx%d\n",ch,w,h);
    assert(bright);
    shapes++;
}
static void atlas(void) {
    int chars=(int)strlen(hdfont_chars);
    for(int i=0;i<chars;i++) {
        int count=0;
        for(int j=0;j<32*32;j++)if(hdfont_atlas[i][j]>=128)count++;
        assert(count>=4 && gd_ranges[(unsigned)hdfont_chars[i]][1]);
        for(int j=0;j<i;j++)assert(memcmp(hdfont_atlas[i],hdfont_atlas[j],32*32));
    }
    int q=strchr(hdfont_chars,'Q')-hdfont_chars, o=strchr(hdfont_chars,'O')-hdfont_chars;
    int diff=0;
    for(int i=0;i<32*32;i++)diff+=abs((int)hdfont_atlas[q][i]-hdfont_atlas[o][i])>127;
    assert(diff>=32);
    for(int i=0;i<128;i++)if(gd_ranges[i][1]) {
        for(int s=1;s<=8;s++)ink(i,s*5,s*6);
    }
    printf("PASS %d unique HD atlas glyphs including an in-cell Q tail. O and Q differ by at least 50%% coverage in %d pixels.\n",chars,diff);
}

static void check(int w,int h) {
    panels++;
    if(c.count>peak)peak=c.count;
    assert(c.count>0 && c.count<(int)SDL_arraysize(c.lines));
    SDL_Rect bounds[96]={0};
    for(int j=0;j<c.count;j++) {
        GuideLine *l=&c.lines[j];
        int nat=gd_measure(l->s,l->size);
        if(!nat)continue;
        assert(strlen(l->s)<sizeof l->s-1);
        lines++;
        if(nat>l->limit)fprintf(stderr,"Squeezed label %s needs %d of %d\n",l->s,nat,l->limit);
        assert(nat<=l->limit);
        int e=nat>l->limit?l->limit:nat;
        bounds[j]=(SDL_Rect){l->x-(l->center?e/2:0),l->y-l->size/2,e,l->size};
        assert(bounds[j].x>=0 && bounds[j].y>=0);
        assert(bounds[j].x+e<=w && bounds[j].y+l->size<=h);
        for(int k=0;k<j;k++) {
            if(SDL_HasIntersection(bounds+j,bounds+k))
                fprintf(stderr,"Text overlap between '%s' and '%s'\n",l->s,c.lines[k].s);
            assert(!SDL_HasIntersection(bounds+j,bounds+k));
        }
        for(int s=0;s<(int)SDL_arraysize(heights);s++) {
            int ws=pm_bound((w*heights[s]+224)/448,1,w*8);
            int hs=pm_bound((h*heights[s]+224)/448,1,h*8);
            int extent=gd_scale(e,ws,w);
            int size=gd_scale(l->size,hs,h);
            int pos=0,units=gd_units(l->s);
            for(const char *p=l->s;*p;p++) {
                int left;
                int width=gd_glyph_bounds(pos,*p,extent,units,&left);
                pos+=gd_metric(*p)[0];
                if(*p==' ')continue;
                assert(left>=0 && width>=1 && left+width<=extent);
                ink((unsigned char)*p,width,size);
                if(!s)letters++;
                ratios++;
            }
        }
    }
}
static void pause_paint(PauseMenu *m) {
    pm_dimensions(m);
    pm_paint(m,&c);
    check(m->pw+4,m->ph+4);
}
static void guides(int type) {
    hint_layout(&c,type);
    check(type<0?HINT_KEYS:HINT_PAD,HINT_H);
    for(int p=0;p<GUIDE_PAGE_COUNT;p++)for(int v=0;v<(p==GUIDE_PLAY||p==GUIDE_TARGET||p==GUIDE_WAIT?8:4);v++) {
        int context=p|(v&1?GUIDE_PAUSED:0)|(v&4?(p==GUIDE_WAIT?GUIDE_ENDING:GUIDE_OVERVIEW):0);
        if(v&2) {
           if(p==GUIDE_NEW_NAME || p==GUIDE_RENAME)context|=GUIDE_EMPTY;
           if(p==GUIDE_EDIT || p==GUIDE_HEADER || p==GUIDE_DETAIL)context|=GUIDE_FIXED;
           if(p==GUIDE_PLAY)context|=GUIDE_CLOCK;
           if(p==GUIDE_SHOP || p==GUIDE_LIST || p==GUIDE_ITEMS)context|=GUIDE_HELP|GUIDE_PAGED;
           if(p==GUIDE_WORLD)context|=GUIDE_UNFOLDED;
        }
        if(p==GUIDE_AMOUNT)context=guide_with(context,v&2?35:14);
        if(type<0)gd_keyboard_layout(&c,context);
        else gd_pad_layout(&c,type,v&2?0:1u<<SDL_CONTROLLER_BUTTON_A,context);
        check(GD_TW,GD_TH);
        if(v&4) {
            int matched=0;
            for(int i=0;i<c.count;i++) {
                matched+=!strcmp(c.lines[i].s,p==GUIDE_WAIT?"ENDING":"MAP OVERVIEW");
                assert(strcmp(c.lines[i].s,"MOVE SWORD") && strcmp(c.lines[i].s,"SET TARGET"));
            }
            assert(matched);
        }
        if(p==GUIDE_RESULTS) {
            int title=0;
            for(int i=0;i<c.count;i++)title+=!strcmp(c.lines[i].s,"TITLE SCREEN");
            assert(title==1);
        }
        PauseMenu m={.type=type,.context=context,.page=PM_CONTROLS,.hover=-1};
        pause_paint(&m);
    }
}
static void pages(int type) {
    for(int page=0;page<=PM_QUIT;page++) {
        if(page==PM_CONTROLS)continue;
        PauseMenu m={.type=type,.page=page,.values={100,37,4,1},.hover=-1};
        m.valid[0]=1;strcpy(m.stamp[0],"2026-12-28  23:59");
        int count=page==PM_CLASSES?375:page==PM_REP?BOOK_END/BOOK_STEP+3:1;
        for(int k=0;k<count;k++){
            if(page==PM_CLASSES) {
                m.detail=k%3;
                m.book_index=k/3+1;
                m.book_top=pm_bound(m.book_index-4,1,117);
            }
            if(page==PM_REP) {
                m.scroll=pm_bound(k*BOOK_STEP,0,BOOK_END);
                m.reveal=k==count-2;
                m.pos=k==count-1;
            }
            pause_paint(&m);
        }
    }
}
// Read back software-rendered pixels with the same viewport used by the
// frontend. A speed badge and a transient message must both remain visible.
static uint32_t read_patch(SDL_Surface *s,int x,int y,int w,int h) {
    uint32_t hash=1;
    int lit=0;
    assert(x>=0 && y>=0 && x+w<=s->w && y+h<=s->h);
    for(int j=0;j<h;j++) {
        uint32_t *row=(uint32_t *)((uint8_t *)s->pixels+(y+j)*s->pitch);
        for(int i=0;i<w;i++) {
            uint32_t p=row[x+i]&0xffffffu;
            hash=hash*33u+p;
            lit+=(p>>16)>96;
        }
    }
    assert(lit>0);
    return hash;
}
static void verify_image(GuideImage *a,int w,int h,float scale) {
    int ww,hh;
    assert(a->texture && SDL_QueryTexture(a->texture,NULL,NULL,&ww,&hh)==0);
    assert(ww==a->w && ww==(int)(w*scale/2+.5f));
    assert(hh==a->h && hh==(int)(h*scale/2+.5f));
}
static void heads_up(void) {
    osd_show("STATE SAVED");
    for(int i=0;i<120;i++) {
        const char *s=osd_next();
        assert(s && !strcmp(s,"STATE SAVED"));
    }
    assert(!osd_next());
    osd_show("STATE LOADED"); osd_clear(); assert(!osd_next());
    static const int sizes[][2]={{256,224},{512,448},{1280,720},{1920,1080},{2560,1440},{3840,2160}};
    int tests=0;
    for(int v=0;v<(int)SDL_arraysize(sizes);v++) {
        int w=sizes[v][0],h=sizes[v][1];
        SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
        assert(s);
        SDL_Renderer *r=SDL_CreateSoftwareRenderer(s);
        assert(r);
        RenameUI u={.painted=-1};
        StatusNotice n={0};
        PauseMenu m={.values={100,100,1,4}};
        NameCard card={.id=5,.x=152,.y=31};
        for(int mode=0;mode<(v<2?1:3);mode++) {
            int view=mode==1?398:256;
            ui_change_margin((view-256)/2);
            assert(SDL_RenderSetLogicalSize(r,view,224)==0);
            float scale,sy;
            SDL_RenderGetScale(r,&scale,&sy);
            assert(scale==sy);
            int left=(int)((w-view*scale)*.5f),top=(int)((h-224*scale)*.5f);
            int x=left+(int)(4*scale+.5f),y=top+(int)(4*scale+.5f);
            for(int t=0;t<(int)SDL_arraysize(types);t++) {
                int type=types[t];
                assert(SDL_RenderClear(r)==0);
                pm_speed_badge(&m,r,1+(t&1));
                verify_image(&m.badge,44,22,scale);
                SDL_RenderPresent(r);
                uint32_t speed=read_patch(s,x,y,m.badge.w,m.badge.h);
                const char *msg=t%2?"CLICK TO RETURN":"STATE SAVED";
                notice_present(&n,r,msg,ui_margin,1);
                verify_image(&n.image,gd_measure(msg,11)+18,22,scale);
                assert(!strcmp(n.painted,msg));
                SDL_RenderPresent(r);
                assert(speed==read_patch(s,x,y,m.badge.w,m.badge.h));
                int nx=left+(int)((ui_margin?ui_margin+4:30)*scale+.5f);
                read_patch(s,nx,y,n.image.w,n.image.h);
                int fx=left+(int)((ui_margin+32)*scale+.5f),fy=top+(int)(169*scale+.5f);
                int bx=left+(int)((ui_margin+151)*scale+.5f),by=top+(int)(9*scale+.5f);
                uint32_t prev=0,locked=0;
                for(int i=0;i<3;i++) {
                    card.id=i==0?-1:5;
                    name_badge(&u,r,&card,i==2,type>=0,type);
                    verify_image(&u.badge,152,30,scale);
                    strcpy(u.card.name,i==0?"OOOOOOOO":i==1?"QQQQQQQQ":"QUINTON");
                    rename_footer(&u,r,0,type);
                    verify_image(&u.footer,384,88,scale);
                    assert(!strcmp(u.footer_name,u.card.name));
                    SDL_RenderPresent(r);
                    uint32_t badge=read_patch(s,bx,by,u.badge.w,u.badge.h);
                    if(i==0)locked=badge;
                    else assert(badge!=locked);
                    uint32_t footer=read_patch(s,fx,fy,u.footer.w,u.footer.h);
                    if(i)assert(prev!=footer);
                    prev=footer;
                    tests++;
                }
                float sx;
                SDL_RenderGetScale(r,&sx,&sy);
                assert(sx==scale && sy==scale);
            }
        }
        rename_drop(&u);
        gd_drop(&n.image);
        pm_drop(&m);
        SDL_DestroyRenderer(r);
        SDL_FreeSurface(s);
    }
    ui_change_margin(0);
    printf("PASS %d HUD readbacks at %zu physical sizes. Speed, notices, rename footer and badge survive input changes, name changes and viewport toggles.\n",tests,SDL_arraysize(sizes));
}

// Exercise transient labels from partially populated saves, class lists
// scrolled away from the active card and a synthetic five-member forecast.
// Keep the test data in process and restore working memory before returning.
static void dynamic_labels(void) {
    static uint8_t original[sizeof g_wram];
    memcpy(original,g_wram,sizeof g_wram);
    memset(g_wram,0,sizeof g_wram);
    g_wram[0xca]=4;g_wram[0xcb]=1;g_wram[0xcc]=16;
    g_wram[0x1655]=1;g_wram[0x1603]=18;
    g_wram[0x85a]=1;g_wram[0x8fa]=128;
    g_wram[0x157c]=100;
    assert(pm_scene()==1);
    for(int t=0;t<(int)SDL_arraysize(types);t++) {
        int type=types[t];
        PauseMenu m={.type=type,.page=PM_CONTROLS,.context=GUIDE_RESULTS,.hover=-1,.branch=-1};
        for(int i=1;i<pm_tabs(&m,NULL);i++) {
            m.pos=i;
            pause_paint(&m);
        }
        m.page=PM_SAVE;
        for(int i=0;i<STATE_SLOTS;i++) {
            m.valid[i]=i==2?-1:1;
            strcpy(m.stamp[i],"2026-12-28  23:59");
        }
        strcpy(m.notice,"Could not write the state. Check the user folder.");
        pause_paint(&m);
        m.page=PM_REP;
        m.pos=1;
        for(int i=0;i<5;i++) {
            for(int j=0;j<5;j++) {
                g_wram[0xe81+j]=j<=i?j:255;
                g_wram[0xc1a+j]=100;
            }
            g_wram[0x1c4d]=i%2;
            g_wram[0x1bfd]=g_wram[0x1bfe]=i%2?100:0;
            assert(pm_forecast(0,0).count==i+1);
            pause_paint(&m);
            int forecast=0;
            for(int j=0;j<c.count;j++)if(strstr(c.lines[j].s,"Average ALI"))forecast++;
            assert(forecast==1);
        }
        m.pos=0;
        for(int i=0;i<BOOK_STEP;i++) {
            m.scroll=i;
            pause_paint(&m);
        }
        m.page=PM_CLASSES;
        for(int i=1;i<=125;i++) {
            pm_choose_class(&m,i);
            pause_paint(&m);
            if(type<0) {
                pm_class_list(&m,i<64?117:1,i<64?125:1);
                assert(m.book_index==i);
                pause_paint(&m);
                m.detail=1;
                pause_paint(&m);
                m.detail=2;
                pause_paint(&m);
                m.detail=0;
            }
        }
    }
    memcpy(g_wram,original,sizeof g_wram);
}

// Give the actual HD renderer a known cell for each supported character.
// The synthetic input distinguishes the glyph that was drawn from the
// source cell. Reverse the palette between renders to test cache keys.
static HdCell sample[128];
int __real_ppu_hd_cells(const HdCell **cells);
static int sample_count;
int __wrap_ppu_hd_cells(const HdCell **cells) {
    if(!sample_count)return __real_ppu_hd_cells(cells);
    *cells=sample;
    return sample_count;
}
static void game_font(void) {
    static uint32_t fb[256*224],out[256*224*8*8];
    sample_count=(int)strlen(hdfont_chars);
    assert(sample_count>0 && sample_count<=(int)SDL_arraysize(sample));
    int cases=0;
    for(int size=1;size<=8;size++) {
        int side=8*size,pitch=256*size;
        uint32_t first[128];
        for(int pal=0;pal<3;pal++) {
            uint32_t bg=pal==1?0xffffffffu:0xff000000u;
            uint32_t fg=pal==1?0xff000000u:0xffffffffu;
            for(int i=0;i<sample_count;i++) {
                HdCell *g=&sample[i];
                g->x=8*(i%16);
                g->y=8*(i/16);
                g->ch=hdfont_chars[i];
                for(int k=0;k<64;k++) {
                    g->px[k]=k==21;
                    fb[(g->y+k/8)*256+g->x+k%8]=g->px[k]?fg:bg;
                }
            }
            hdfont_render(fb,size,out);
            for(int i=0;i<sample_count;i++) {
                HdCell *g=&sample[i];
                int diff=0;
                uint32_t hash=1;
                const unsigned char *atlas=hdfont_atlas[i];
                for(int y=0;y<side;y++)for(int x=0;x<side;x++) {
                    uint32_t px=out[(g->y*size+y)*pitch+g->x*size+x];
                    diff+=(px!=bg);
                    hash=hash*33u+((px^bg)&255);
                    if(size==4) {
                        unsigned val=atlas[y*32+x];
                        assert((px&255)==(pal==1?255-val:val));
                    }
                }
                if(!diff)fprintf(stderr,"Blank atlas cell %c at %dx\n",g->ch,size);
                assert(diff);
                if(!pal)first[i]=hash;
                else assert(first[i]==hash);
                for(int j=0;j<i;j++)assert(first[j]!=hash);
                cases++;
            }
        }
    }
    sample_count=0;
    printf("PASS %d in-game HD font draws at 1x through 8x with foreground and background reversal.\n",cases);
}

int __wrap_headless_run(const Options *o) {
    (void)o;
    game_font();
    heads_up();
    atlas();book_labels();
    for(int t=0;t<(int)SDL_arraysize(types);t++) {
        guides(types[t]);
        pages(types[t]);
    }
    dynamic_labels();
    printf("PASS %d layouts for %zu input profiles, including %d guide contexts and 125 classes. %d labels checked for overlap and clipping, peak %d per panel.\n",
           panels,SDL_arraysize(types),GUIDE_PAGE_COUNT,lines,peak);
    printf("PASS %d glyph occurrences at %zu output heights from 224 to 4320, %d width checks, %d distinct raster cases.\n",
           letters,SDL_arraysize(heights),ratios,shapes);
    return 0;
}
