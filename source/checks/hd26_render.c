// Compare every opaque guide pixel with a native, unstretched reference.
// No game assets, game window or video driver are used here.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "res/png.h"

static GuideCanvas ref;
static void match(SDL_Surface *s,int x,int y,int w,int h,const GuideImage *a) {
    assert(a->texture && a->w>0 && a->h>0);
    uint32_t *expected=malloc((size_t)a->w*a->h*4);
    assert(expected);
    gd_raster(&ref,w,h,expected,a->w,a->w,a->h);
    int best=1<<30;
    for (int dy=y-3;dy<=y+3 && best;dy++) for(int dx=x-3;dx<=x+3 && best;dx++) {
        if (dy<0 || dx<0 || dy+a->h>s->h || dx+a->w>s->w) continue;
        int diff=0;
        for(int j=0;j<a->h && diff<best;j++) {
            uint32_t *d=(uint32_t *)s->pixels+(dy+j)*(s->pitch/4)+dx;
            for(int i=0;i<a->w;i++) {
                uint32_t p=expected[j*a->w+i];
                if ((p>>24)==255 && ((p^d[i])&0xffffff)) diff++;
            }
        }
        if(diff<best) best=diff;
    }
    if(best) fprintf(stderr,"%dx%d, texture %dx%d, %d mismatches near %d,%d\n",s->w,s->h,a->w,a->h,best,x,y);
    assert(!best);
    free(expected);
}

static void verify(int w,int h,int logical,int resize) {
    SDL_Surface *out=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *r=SDL_CreateSoftwareRenderer(out);
    assert(out && r);
    PadGuide g={.owner=-1};
    DisplayHint hint={.last=-1};
    int types[]={SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
    GamePad pads[4]={0};
    for(int j=0;j<3;j++) {
        pads[j].device=(SDL_GameController *)&pads[j];pads[j].id=j;pads[j].type=types[j];
    }
    for(int t=0;t<=resize;t++) {
        int width=t?256:logical,margin=(width-256)/2;
        assert(!SDL_RenderSetLogicalSize(r,width,224));
        float scale,sy;
        SDL_RenderGetScale(r,&scale,&sy);
        assert(scale==sy);
        int left=(int)((w-width*scale)*.5f),top=(int)((h-224*scale)*.5f);
        for(int i=-1;i<3;i++) {
            hint.last=i;
            int key=guide_with(GUIDE_AMOUNT,i==1?35:14);
            SDL_RenderClear(r);
            hint_present(&hint,r,pads,margin);
            guide_present(&g,r,i<0?NULL:pads+i,margin,key);
            SDL_RenderPresent(r);
            float x,y;
            SDL_RenderGetScale(r,&x,&y);
            assert(scale==x && sy==y);
            int tw=i<0?HINT_KEYS:HINT_PAD;
            assert(tw==(i<0?(DESKTOP_MAC?196:168):212) && HINT_H==70);
            assert(hint.image.w==(int)(tw*.5f*scale+.5f) && hint.image.h==(int)(HINT_H*.5f*scale+.5f));
            assert(g.image.w==(int)(GD_TW*.5f*scale+.5f) && g.image.h==(int)(GD_TH*.5f*scale+.5f));
            hint_layout(&ref,i<0?-1:types[i]);
            match(out,left+(int)((width-4-tw/2)*scale),top+(int)(4*scale),tw,HINT_H,&hint.image);
            if(i<0) gd_keyboard_layout(&ref,key); else gd_pad_layout(&ref,types[i],0,key);
            match(out,left+(int)((width-GD_W/2)/2*scale),top+(int)((224-GD_H/2)/2*scale),GD_TW,GD_TH,&g.image);
        }
        printf("PASS %dx%d view %d, keyboard and 3 pad layouts. Native guide %dx%d and pad hint %dx%d.\n",
               w,h,width,g.image.w,g.image.h,hint.image.w,hint.image.h);
        fflush(stdout);
    }
    guide_drop(&g); hint_drop(&hint);
    SDL_DestroyRenderer(r); SDL_FreeSurface(out);
}
static int has(const KeyRows *r,const char *action,const char *key,const char *mouse) {
    for(int i=0;i<r->n;i++) {
        const KeyRow *a=&r->rows[i];
        if(strcmp(action,a->action)) continue;
        if(key && (!a->key || strcmp(a->key,key))) continue;
        if(mouse && (!a->mouse || strcmp(a->mouse,mouse))) continue;
        return 1;
    }
    return 0;
}
static void desktop_checks(void) {
    int modes=0;
    gd_prepare();
    for(int page=0;page<GUIDE_PAGE_COUNT;page++) for(int i=0;i<4;i++) {
        int key=page|(i&1?GUIDE_PAUSED:0);
        if(i&2) {
            if(page==GUIDE_EDIT || page==GUIDE_HEADER || page==GUIDE_DETAIL) key|=GUIDE_FIXED;
            if(page==GUIDE_LIST || page==GUIDE_SHOP || page==GUIDE_ITEMS) key|=GUIDE_HELP|GUIDE_PAGED;
            if(page==GUIDE_NEW_NAME || page==GUIDE_RENAME) key|=GUIDE_EMPTY;
        }
        if(page==GUIDE_AMOUNT) key=guide_with(key,(i&2)?35:14);
        GuideActions a=gd_actions(SDL_CONTROLLER_TYPE_XBOXONE,key);
        KeyRows game={0},shortcuts={0};
        gk_controls(&game,key,&a);
        gk_shortcuts(&shortcuts,key);
        gd_keyboard_layout(&ref,key);
        assert(!strcmp(ref.lines[0].s,a.heading) && ref.count<96);
        assert(game.n<=8 && shortcuts.n<=9 && shortcuts.n>=4);
        assert(has(&shortcuts,"WIDESCREEN",DK_LABEL(DK_WIDE),NULL));
        assert(has(&shortcuts,"FULLSCREEN",DK_LABEL(DK_FULL),NULL));
        assert(has(&shortcuts,"SCREENSHOT",DK_LABEL(DK_SHOT),NULL));
        assert(has(&shortcuts,"MOUSE LOCK",DK_LABEL(DK_LOCK),NULL));
        assert(has(&shortcuts,"PAUSE MENU","ESC",NULL));
        for(int j=0;j<ref.count;j++) {
            const GuideLine *l=ref.lines+j;
            assert(!strstr(l->s,"M4") && !strstr(l->s,"M5"));
            assert(l->y>10 && l->y<GD_H-10);
            assert(!strstr(l->s,"ROW UP") && !strstr(l->s,"RESET ROW") &&
                   !strstr(l->s,"F2") && !strstr(l->s,"F3") && !strstr(l->s,"F4"));
        }
        if (page==GUIDE_PLAY) {
            assert(has(&game,"MAP MENU","R","RIGHT") && has(&game,"PAN CAMERA","WASD","MAP EDGE"));
            assert(has(&game,"ALT PAN","F + ARROWS",NULL));
            assert(has(&game,"UNIT LIST","Q",NULL) && has(&game,"ZOOM","E",NULL));
        }
        if(page==GUIDE_AMOUNT) {
            assert(!strcmp(a.heading,i&2?"SHOP / SELL":"SHOP / BUY"));
            assert(has(&game,"INCREASE","DOWN","WHEEL UP") && has(&game,"DECREASE","UP","WHEEL DOWN"));
        }
        if (page==GUIDE_RENAME || page==GUIDE_NEW_NAME) {
            assert(has(&game,"INSERT SPACE","TAP SPACE","SPACE KEY") && has(&game,"FINISH",DK_START,"END"));
            if(page==GUIDE_RENAME) {
                assert(!has(&shortcuts,"SAVE STATE",NULL,NULL) && !has(&shortcuts,"LOAD STATE",NULL,NULL));
                assert(has(&game,"ORIGINAL",DK_LABEL(DK_NAME),"ORIGINAL"));
            }
        }
        if(page==GUIDE_SHOP && (i&2)) assert(has(&game,"ITEM INFO",DK_SELECT,"MIDDLE"));
        if(page==GUIDE_OPEN_BAR) assert(has(&game,"COMMANDS","X","RIGHT"));
        if(page==GUIDE_WORLD) {
            assert(has(&game,"OPEN MENU","R","RIGHT") && has(&game,"PAN MAP","A / D","MAP EDGE"));
            KeyRows unfolded={0};
            gk_controls(&unfolded,key|GUIDE_UNFOLDED,&a);
            assert(!has(&unfolded,"PAN MAP",NULL,NULL));
        }
        if(page==GUIDE_TARGET || page==GUIDE_AIM_UNIT)
            assert(has(&game,"PAN CAMERA","WASD","MAP EDGE"));
        if(page==GUIDE_EDIT && (i&2)) assert(!has(&game,"RENAME",NULL,NULL));
        modes++;
    }
    for(int i=0;i<4;i++) {
        static const char *const labels[]={"SPACE","LT","L2","ZL"};
        int types[]={-1,SDL_CONTROLLER_TYPE_XBOXONE,SDL_CONTROLLER_TYPE_PS5,SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO};
        hint_layout(&ref,types[i]);
        assert(ref.count>0 && !strcmp(ref.lines[ref.count-1].s,labels[i]));
        if(!i) {
            const char *const keys[]={"FULLSCREEN",DK_LABEL(DK_FULL),"WIDESCREEN",DK_LABEL(DK_WIDE),"GUIDE","HOLD","SPACE"};
            assert(ref.count==7);
            for(int j=0;j<ref.count;j++) assert(!strcmp(ref.lines[j].s,keys[j]));
        }
    }
    // A baseline-clipped Q could be mistaken for an O in the earlier atlas.
    uint32_t q[80*80]={0},o[80*80]={0};
    gd_ink(q,80,80,80,8,8,48,48,'Q',0xffffffff);
    gd_ink(o,80,80,80,8,8,48,48,'O',0xffffffff);
    int tail=0;
    for(int i=59*80;i<80*80;i++) {
        if(q[i]&0xffffff) ++tail;
        assert(!(o[i]&0xffffff));
    }
    assert(tail>8);
    printf("PASS %d desktop layouts, three startup shortcuts, WASD in map guides, trigger captions and Q descender.\n",modes);
}

int main(void) {
    assert(SDL_Init(0)==0);
    desktop_checks();
    verify(1920,1080,398,1);
    verify(2560,1440,398,1);
    verify(3840,2160,398,1);
    verify(3440,1440,512,1);
    verify(1366,768,398,1);
    verify(512,448,256,0);
    SDL_Quit();
    return 0;
}
