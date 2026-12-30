// Startup help follows actual activity independently of pointer lock.
#pragma once
typedef struct {
    GuideImage image;
    SDL_JoystickID last;
    int painted;
} DisplayHint;

static void hint_drop(DisplayHint *h) { gd_drop(&h->image); }

static int hint_type(DisplayHint *h,const GamePad *pads) {
    if (h->last>=0) {
        for (int i=0;i<4;i++)
            if (pads[i].device && pads[i].id==h->last) return pads[i].type;
        h->last=-1;
    }
    return -1;
}

// Three rows use the same vertical spacing on every input device.
enum { HINT_H=70, HINT_KEYS=DESKTOP_MAC?196:168, HINT_PAD=212 };

static void hint_layout(GuideCanvas *c,int type) {
    int w=type<0 ? HINT_KEYS : HINT_PAD;
    int h=HINT_H;
    gd_prepare();
    c->count=c->clip_top=c->clip_end=0;
    memset(c->px,0,HINT_H*sizeof c->px[0]);
    gd_box(c,0,0,w,h,7,0xff08091d);
    gd_box(c,2,2,w-4,h-4,6,0xffa96c26);
    gd_box(c,3,3,w-6,h-6,5,0xffffdb86);
    gd_box(c,4,4,w-8,h-8,4,0xff121c4d);
    gd_rect(c,10,4,w-20,1,0xff62588c);
    GuidePad p=guide_layout((SDL_GameControllerType)(type<0?0:type));
    static const char *const labels[]={"FULLSCREEN","WIDESCREEN","GUIDE"};
    for(int i=0;i<3;i++) {
        int y=15+i*20;
        if(i) gd_rect(c,10,y-10,w-20,1,0xff3e4672);
        gd_text(c,10,y,labels[i],10,95,0,0xfffff4c0,1);
        if(i==2) {
            gd_text(c,type<0?w-87:124,y,"HOLD",10,40,1,0xffffd46a,1);
            gd_key(c,w-(type<0?33:37),y,type<0?"SPACE":p.lt,type<0?50:32,16,1);
        } else if(type<0) {
            int wide_key=DESKTOP_MAC && !i;
            gd_key(c,w-(wide_key?51:33),y,DK_LABEL(i?DK_WIDE:DK_FULL),wide_key?86:50,16,1);
        }
        else {
            gd_key(c,116,y,p.lt,28,16,1);
            gd_text(c,140,y,"+",10,12,1,0xfff4dfae,0);
            if(i) gd_face(c,&p,w-37,y,3,8,0);
            else gd_key(c,w-37,y,p.start,!strcmp(p.start,"OPTIONS")?58:48,16,0);
        }
    }
}

static void hint_present(DisplayHint *h,SDL_Renderer *r,const GamePad *pads,int margin) {
    int type=hint_type(h,pads);
    int w=type<0 ? HINT_KEYS : HINT_PAD;
    int status=gd_size(&h->image,r,w,HINT_H);
    if(!status) return;
    if(status==2 || type!=h->painted) {
        static GuideCanvas canvas;
        hint_layout(&canvas,type);
        if(!gd_upload(&h->image,&canvas,w,HINT_H)) return;
        h->painted=type;
    }
    gd_blit(&h->image,r,256+2*margin-4-w/2,4,w,HINT_H);
}

// Share badge typography with pause, status and destination messages.
// The two badges can coexist in both viewport widths.
typedef struct {
    GuideImage image;
    char painted[64];
} StatusNotice;
static void notice_present(StatusNotice *n,SDL_Renderer *r,const char *s,int margin,int speed) {
    if (!s || !*s) return;
    gd_prepare();
    int w=gd_measure(s,11)+18;
    if (w>264)w=264;
    int status=gd_size(&n->image,r,w,22);
    if (!status) return;
    if (status==2 || strcmp(n->painted,s)) {
        static GuideCanvas panel;
        panel.count=0;
        memset(panel.px,0,22*sizeof panel.px[0]);
        gd_box(&panel,0,0,w,22,4,0xff090a24);
        gd_box(&panel,1,1,w-2,20,3,0xffffd46a);
        gd_box(&panel,2,2,w-4,18,2,0xff15205b);
        gd_text(&panel,w/2,11,s,11,w-14,1,0xfffff5c5,1);
        if(!gd_upload(&n->image,&panel,w,22))return;
        snprintf(n->painted,sizeof n->painted,"%s",s);
    }
    int left=margin+4;
    if (speed && left<30)left=30;
    gd_blit(&n->image,r,left,4,w,22);
}
