// HD32 controller guide. All coordinates below are 2x game pixels.
// The panel is cached independently of the SNES framebuffer and word atlas.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "gamepad.h"
#include "desktop_keys.h"
#include "game/guide_page.h"
#include "hdfont.h"
#include "guide_outlines.h"

static const char gd_locked_name[] = "LOCKED NAME";

enum { GD_W=488, GD_H=220, GD_TW=GD_W+4, GD_TH=GD_H+4, GD_MID=GD_W/2 };
typedef struct {
    const char *title,*lt,*rt,*lb,*rb,*start,*back;
    const char *face;
    int ps, xbox, pro, light, old;
} GuidePad;

static GuidePad guide_layout(SDL_GameControllerType type) {
    switch(type) {
    case SDL_CONTROLLER_TYPE_XBOX360:
        return (GuidePad){"XBOX 360","LT","RT","LB","RB","START","BACK","ABXY",.xbox=1,.light=1,.old=1};
    case SDL_CONTROLLER_TYPE_XBOXONE:
        return (GuidePad){"XBOX","LT","RT","LB","RB","MENU","VIEW","ABXY",.xbox=1};
    case SDL_CONTROLLER_TYPE_PS3:
        return (GuidePad){"PLAYSTATION","L2","R2","L1","R1","START","SELECT",NULL,.ps=1,.old=1};
    case SDL_CONTROLLER_TYPE_PS4:
        return (GuidePad){"PLAYSTATION","L2","R2","L1","R1","OPTIONS","SHARE",NULL,.ps=1};
    case SDL_CONTROLLER_TYPE_PS5:
        return (GuidePad){"PLAYSTATION","L2","R2","L1","R1","OPTIONS","CREATE",NULL,.ps=1,.light=1};
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
        return (GuidePad){"SWITCH PRO","ZL","ZR","L","R","+","-", "BAYX",.pro=1};
    default:
        // A custom mapping might use any legends. Show positions instead.
        return (GuidePad){"GAMEPAD","LT","RT","LB","RB","START","BACK",NULL,.ps=0};
    }
}

typedef uint32_t GuideColor;
#define GD_RGB(c) (0xff000000u | (c))
#define GD_INK GD_RGB(0x080920)
#define GD_PAPER GD_RGB(0xfffef9)
#define GD_GOLD GD_RGB(0xffd46a)
#define GD_LIGHT GD_RGB(0xfff5a8)
#define GD_METAL GD_RGB(0xaabde2)
typedef struct {
    int x,y,size,limit,center,shadow;
    GuideColor color;
    char s[128];
    int clip_top,clip_end;
} GuideLine;
typedef struct {
    int count;
    int clip_top,clip_end;
    GuideLine lines[96];
    GuideColor px[424][GD_TW];
} GuideCanvas;

static GuideColor gd_mix(GuideColor a,GuideColor b,int k) {
    unsigned s=255-k;
    return GD_RGB(((((a>>16)&255)*s+((b>>16)&255)*k)/255<<16) |
                  ((((a>>8)&255)*s+((b>>8)&255)*k)/255<<8) |
                  (((a&255)*s+(b&255)*k)/255));
}
static void gd_dot(GuideCanvas *c,int x,int y,GuideColor col) {
    if ((unsigned)x<GD_TW && (unsigned)y<424 &&
        (!c->clip_end || (y>=c->clip_top && y<c->clip_end))) c->px[y][x]=col;
}
static void gd_rect(GuideCanvas *c,int x,int y,int w,int h,GuideColor col) {
    for (int j=0;j<h;j++)
        for (int i=0;i<w;i++) gd_dot(c,x+i,y+j,col);
}
// Clipped corners in the same style as the game's blue windows.
static void gd_box(GuideCanvas *c,int x,int y,int w,int h,int cut,GuideColor col) {
    for (int j=0;j<h;j++) {
        int n=(j<h-1-j?j:h-1-j);
        int dx=n<cut ? cut-n : 0;
        gd_rect(c,x+dx,y+j,w-2*dx,1,col);
    }
}
static void gd_disk(GuideCanvas *c,int cx,int cy,int r,GuideColor col) {
    for(int j=-r;j<=r;j++) for(int i=-r;i<=r;i++)
        if (i*i+j*j<=r*r+r/2) gd_dot(c,cx+i,cy+j,col);
}
static void gd_gem(GuideCanvas *c,int x,int y,int r) {
    for(int j=-r;j<=r;j++) for(int i=-r+abs(j);i<=r-abs(j);i++){
        GuideColor col=i+j<0?GD_LIGHT:GD_RGB(0xc57325);
        if(abs(i)+abs(j)<r-1) col=j<0?GD_PAPER:GD_GOLD;
        gd_dot(c,x+i,y+j,col);
    }
}
static void gd_rule(GuideCanvas *c,int cx,int cy,int w) {
    for(int i=-w;i<=w;i++) {
        gd_dot(c,cx+i,cy,gd_mix(GD_RGB(0x384090),GD_GOLD,(w-abs(i))*255/w));
        gd_dot(c,cx+i,cy+1,GD_RGB(0x10134a));
    }
}

// Keep the fractional bearings of the actual outline font. A single
// horizontal scale gives the added panels their compact lettering.
static void gd_prepare(void) { /* Metrics are generated with the outlines. */ }
static const int16_t *gd_metric(char ch) {
    unsigned k=(unsigned char)ch;
    return gd_metrics[k<128 && gd_metrics[k][0]?k:'?'];
}
static int gd_units(const char *s) {
    int n=0;
    for(;*s;s++) n+=gd_metric(*s)[0];
    return n;
}
static int gd_measure(const char *s,int h) {
    return (int)(((int64_t)gd_units(s)*h*84+51200)/102400);
}
static void gd_text(GuideCanvas *c,int x,int cy,const char *s,int h,int limit,
                    int centered,GuideColor col,int shadow) {
    if(c->clip_end && (cy+h<=c->clip_top || cy-h>=c->clip_end))return;
    if(c->count<(int)(sizeof c->lines/sizeof c->lines[0])) {
        GuideLine *l=&c->lines[c->count++];
        *l=(GuideLine){x,cy,h,limit,centered,shadow,col,{0},c->clip_top,c->clip_end};
        snprintf(l->s,sizeof l->s,"%s",s);
    }
}
#include "guide_render.h"
typedef struct {
    GuideImage image;
    SDL_JoystickID owner;
    int type;
    Uint32 held;
    int valid, context, map_help;
} PadGuide;

// The face positions are SDL's physical south, east, west, north order.
static void gd_shape(GuideCanvas *c,int x,int y,int b,int r,GuideColor col) {
    int thick=r>=4?2:1;
    if (b==SDL_CONTROLLER_BUTTON_A) {
        for (int i=-r;i<=r;i++) for(int k=0;k<thick;k++){
            gd_dot(c,x+i,y+i+k,col); gd_dot(c,x+i,y-i+k,col);
            gd_dot(c,x+i+k,y+i,col); gd_dot(c,x+i-k,y-i,col);
        }
    } else if(b==SDL_CONTROLLER_BUTTON_B) {
        for (int i=-r;i<=r;i++) for (int j=-r;j<=r;j++) {
            int rr=i*i+j*j;
            if (rr<=r*r+r/2 && rr>=(r-thick+1)*(r-thick+1)-r/2)
                gd_dot(c,x+i,y+j,col);
        }
    } else if(b==SDL_CONTROLLER_BUTTON_X) {
        gd_rect(c,x-r,y-r,2*r+1,thick,col); gd_rect(c,x-r,y+r+1-thick,2*r+1,thick,col);
        gd_rect(c,x-r,y-r,thick,2*r+1,col); gd_rect(c,x+r+1-thick,y-r,thick,2*r+1,col);
    } else {
        for(int i=0;i<2*r;i++) {
            int d=(i+1)/2;
            gd_rect(c,x-d,y+i-r,thick,1,col); gd_rect(c,x+d+1-thick,y+i-r,thick,1,col);
        }
        gd_rect(c,x-r,y+r-thick,2*r+1,thick,col);
    }
}
static void gd_face(GuideCanvas *c,const GuidePad *p,int x,int y,int b,int r,int on) {
    static const GuideColor xbox[]={0xff85ed64,0xffff7666,0xff70bcff,0xffffdb54};
    static const GuideColor ps[]={0xff83caff,0xffff796d,0xffff9bd1,0xff6be4c9};
    int large=r>=9;
    if (on) gd_disk(c,x,y,r+2,GD_LIGHT);
    gd_disk(c,x,y+1,r,GD_INK);
    gd_disk(c,x,y,r,on?GD_GOLD:GD_RGB(0x8195b7));
    gd_disk(c,x,y,r-1,on?GD_RGB(0xf0a331):GD_RGB(0x111629));
    GuideColor col=on?GD_INK:p->ps?ps[b]:p->xbox?xbox[b]:GD_PAPER;
    if (p->ps) gd_shape(c,x,y,b,large?5:4,col);
    else if (p->face) {
        char t[]={p->face[b],0};
        gd_text(c,x,y,t,large?10:8,r*2-4,1,col,0);
    } else {
        const int dx[]={0,1,-1,0},dy[]={1,0,0,-1};
        for (int i=0;i<4;i++) gd_disk(c,x+dx[i]*(r-4),y+dy[i]*(r-4),2,i==b?GD_LIGHT:GD_RGB(0x59617f));
    }
}
// The View button is labelled with two overlapping rectangles on the
// controller. Show this symbol alongside its name wherever space allows.
static void gd_view(GuideCanvas *c,int x,int y,GuideColor ink,GuideColor fill) {
    gd_rect(c,x-6,y-5,9,8,ink); gd_rect(c,x-5,y-4,7,6,fill);
    gd_rect(c,x-3,y-3,11,10,fill);
    gd_rect(c,x-2,y-2,9,8,ink); gd_rect(c,x-1,y-1,7,6,fill);
}
// Fit the cap height before drawing, so long labels keep their proportions.
static int gd_cap_size(const char *label,int cap,int width) {
    while (cap>8 && gd_measure(label,cap)>width) --cap;
    return cap;
}
static void gd_key(GuideCanvas *c,int x,int y,const char *label,int w,int h,int on) {
    int l=x-w/2,t=y-h/2;
    gd_box(c,l-1,t-1,w+2,h+3,4,GD_INK);
    gd_box(c,l,t,w,h,3,on?GD_LIGHT:GD_METAL);
    gd_box(c,l+1,t+1,w-2,h-2,2,on?GD_GOLD:GD_RGB(0x283969));
    gd_rect(c,l+3,t+h-2,w-6,1,on?GD_RGB(0xbb6919):GD_RGB(0x10173c));
    int cap=h>=16?9:8;
    if (!strcmp(label,"+") || !strcmp(label,"-")) {
        gd_rect(c,x-5,y-1,11,3,on?GD_INK:GD_PAPER);
        if (*label=='+') gd_rect(c,x-1,y-5,3,11,on?GD_INK:GD_PAPER);
    } else if (!strcmp(label,"VIEW") && w>=44) {
        gd_view(c,x-15,y-1,on?GD_INK:GD_PAPER,on?GD_GOLD:GD_RGB(0x283969));
        gd_text(c,x+9,y,label,gd_cap_size(label,cap,w-22),w-22,1,on?GD_INK:GD_PAPER,0);
    } else gd_text(c,x,y,label,gd_cap_size(label,cap,w-5),w-5,1,on?GD_INK:GD_PAPER,0);
}

static void gd_stick(GuideCanvas *c,int x,int y,int r,int on) {
    gd_disk(c,x,y+2,r+1,GD_INK);
    gd_disk(c,x,y,r,on?GD_GOLD:GD_RGB(0x8c98ad));
    gd_disk(c,x,y,r-1,GD_RGB(0x15192a));
    gd_disk(c,x,y-1,r-3,GD_RGB(0x747f95));
    gd_disk(c,x,y,r-4,GD_RGB(0x414c63));
    gd_disk(c,x,y-1,r-6,GD_RGB(0x242b40));
    gd_rect(c,x-2,y-r+5,5,1,GD_RGB(0x99a7c2));
}
static void gd_cross(GuideCanvas *c,int x,int y,int r,int split,Uint32 held) {
    const int dirs[]={SDL_CONTROLLER_BUTTON_DPAD_UP,SDL_CONTROLLER_BUTTON_DPAD_DOWN,
                      SDL_CONTROLLER_BUTTON_DPAD_LEFT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
    int k=r>=10?4:3;
    if(!split) gd_rect(c,x-k,y-k,2*k+1,2*k+1,GD_RGB(0x363e58));
    for (int i=0;i<4;++i) {
        int sign=(i&1)?1:-1;
        int on=!!(held & (1u<<dirs[i]));
        GuideColor fill=on?GD_GOLD:GD_RGB(0x414b65);
        for(int d=split?2:k;d<=r;d++) {
            int z=split&&d<=k?d-1:k;
            for(int j=-z;j<=z;j++) {
                int u=i<2?j:sign*d,v=i<2?sign*d:j;
                GuideColor color=(abs(j)==z || d==r)?GD_INK:fill;
                if ((abs(j)==z-1 || d==r-1) && j<z && d<r && j>-z)
                    color=on?GD_LIGHT:GD_RGB(0x8895ac);
                if (d>=r-5 && d<=r-3 && abs(j)<=r-3-d)
                    color=on?GD_INK:GD_PAPER;
                gd_dot(c,x+u,y+v,color);
            }
        }
    }
}
// Hand-drawn half profiles. Outer edge from shoulder to grip tip, then
// the cutout between the grips. Separate silhouettes keep each pad distinct.
typedef struct { int y,x; } GuideEdge;
static int gd_edge(const GuideEdge *pts,int y) {
    if(y<pts[0].y) return 0;
    while(pts[1].y<y) pts++;
    int h=pts[1].y-pts[0].y;
    return pts[0].x+((pts[1].x-pts[0].x)*(y-pts[0].y))/h;
}
static void gd_shell(GuideCanvas *c,const GuidePad *p,int top) {
    static const GuideEdge xb[]={{0,52},{2,58},{7,63},{14,66},{28,70},{50,75},{73,79},{89,79},{94,77},{98,73},{99,68}};
    static const GuideEdge xbIn[]={{0,0},{59,0},{60,17},{62,28},{66,36},{75,45},{92,57},{97,62},{99,65}};
    static const GuideEdge ps[]={{0,54},{2,60},{6,65},{15,70},{26,72},{39,73},{57,77},{75,79},{92,78},{98,75},{101,70},{102,66}};
    static const GuideEdge psIn[]={{0,0},{56,0},{57,8},{60,13},{66,17},{68,29},{69,37},{70,40},{81,46},{97,57},{101,62},{102,64}};
    static const GuideEdge ds[]={{0,55},{3,61},{12,68},{19,70},{27,70},{45,73},{74,79},{87,78},{93,74},{96,69},{97,65}};
    static const GuideEdge dsIn[]={{0,0},{57,0},{58,7},{62,11},{66,16},{68,29},{69,37},{70,43},{87,52},{94,58},{97,62}};
    static const GuideEdge sw[]={{0,46},{2,55},{6,60},{13,65},{27,69},{46,73},{71,78},{87,78},{94,74},{98,68},{99,64}};
    static const GuideEdge swIn[]={{0,0},{62,0},{63,23},{65,31},{70,39},{90,52},{97,59},{99,63}};
    const GuideEdge *out=p->ps?(p->light?ps:ds):p->pro?sw:xb;
    const GuideEdge *in=p->ps?(p->light?psIn:dsIn):p->pro?swIn:xbIn;
    int h=p->ps?(p->light?102:97):99;
    // Rasterize once, then shade the bevel with a top-left light.
    unsigned char mask[112*170]={0};
    for(int y=0;y<=h;y++) {
        int left=gd_edge(in,y),right=gd_edge(out,y);
        for(int x=-right;x<=right;x++) {
            int a=abs(x);
            int rise=p->ps&&!p->light?5:p->pro?2:6;
            if (a<left || (a<46 && y<(46-a)*rise/29)) continue;
            mask[(y+4)*170+x+84]=1;
        }
    }
    for(int y=-2;y<=h+2;y++) for(int x=-81;x<=81;x++){
        int a=abs(x);
        unsigned char *m=&mask[(y+4)*170+x+84];
        GuideColor col;
        if (!*m) {
            if (m[-1]||m[1]||m[170]||m[-170]) col=GD_RGB(0xd2def1);
            else if(m[-2]||m[2]||m[340]||m[-340]) col=GD_INK;
            else continue;
        } else {
            int white=p->light;
            int seam=p->ps ? 51-(y>34?(y-34)/2:0) : p->pro?47+(y<38?(38-y)/3:0) : 56;
            int grip=a>seam && y>35;
            int split=p->ps && p->light && a<(y<36?30+y/4:43);
            if (split) white=0;
            col=white?gd_mix(GD_RGB(0xf5f5ff),GD_RGB(0x99a8c3),y*2+18)
                     :gd_mix(GD_RGB(0x586478),GD_RGB(0x202438),y*2+18);
            if (p->pro) col=gd_mix(GD_RGB(0x525e6a),GD_RGB(0x242738),y*2+20);
            if(grip && !p->light) {
                col=gd_mix(col,GD_INK,72);
                if(p->pro && ((x+2*y)&3)==0 && (y&1)==0) col=gd_mix(col,GD_METAL,50);
            }
            if (a==seam && y>35 && !p->light) col=GD_RGB(0x1a2033);
            if(p->ps && p->light && a>=37 && a<=43 && y>=35 && y<87) {
                if(a>=38+(y-35)/7) col=GD_RGB(0xc4c9df);
                else col=GD_RGB(0x20253b);
            }
            if(p->xbox && y<22 && a<32-y/3) col=gd_mix(col,GD_INK,60);
            if (p->xbox && y==22 && a<=25) col=GD_RGB(0x1b2132);
            if(!m[-340] || !m[-2]) col=gd_mix(col,GD_PAPER,120);
            if(!m[340] || !m[2]) col=gd_mix(col,GD_INK,130);
            if(!m[170] || !m[-170] || !m[-1] || !m[1]) col=GD_INK;
        }
        gd_dot(c,GD_MID+x,top+y,col);
    }
}
static void gd_diagram(GuideCanvas *c,const GuidePad *p,Uint32 held) {
    int x=GD_MID,y=86;
    for(int side=-1;side<=1;side+=2) {
        int a=x+side*48;
        gd_box(c,a-12,55,25,43,6,GD_INK);
        gd_key(c,a,56,side<0?p->lt:p->rt,30,16,side<0);
        int b=side<0?SDL_CONTROLLER_BUTTON_LEFTSHOULDER:SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        gd_key(c,a,76,side<0?p->lb:p->rb,39,15,!!(held&(1u<<b)));
    }
    gd_shell(c,p,y);
    if(p->ps && !p->old) {
        // The touch surface, light strip, speaker and inset options keys.
        gd_box(c,x-26,y+6,53,31,5,GD_INK);
        gd_box(c,x-25,y+7,51,29,4,GD_RGB(0x75abff));
        gd_box(c,x-24,y+8,49,27,4,p->light?GD_RGB(0xd8deee):GD_RGB(0x31394c));
        for(int i=-20;i<=20;i+=4) for(int j=11;j<33;j+=4)
            gd_dot(c,x+i,y+j,p->light?GD_RGB(0xb3bed2):GD_RGB(0x414c61));
        for(int i=-6;i<=6;i+=3) for(int j=39;j<=41;j+=2)
            gd_dot(c,x+i,y+j,GD_INK);
    }
    if(p->ps) {
        if(p->old) gd_rect(c,x-9,y+13,19,3,GD_RGB(0xb4bedb));
        gd_disk(c,x,y+(p->old?34:48),5,GD_INK);
        gd_disk(c,x,y+(p->old?34:48),3,GD_RGB(0x8c96ab));
        gd_cross(c,x-52,y+27,15,1,held);
        gd_stick(c,x-23,y+53,15,0);
        gd_stick(c,x+23,y+53,15,0);
    } else {
        gd_stick(c,x-49,y+27,16,0);
        gd_stick(c,x+23,y+49,15,0);
        if (!p->pro) gd_disk(c,x-23,y+48,16,GD_RGB(0x252f43));
        gd_cross(c,x-23,y+48,13,0,held);
        if (p->pro) {
            gd_box(c,x-17,y+26,10,10,2,GD_INK);
            gd_disk(c,x-12,y+30,3,GD_RGB(0x6d7a85));
            gd_disk(c,x+12,y+30,6,GD_METAL);
            gd_disk(c,x+12,y+30,5,GD_INK);
            gd_rect(c,x+10,y+29,5,4,GD_METAL);
            gd_rect(c,x+11,y+28,3,1,GD_METAL);
            for (int i=-6;i<8;i+=4) gd_rect(c,x+i,y+58,2,1,i==-6?GD_RGB(0x86e06a):GD_INK);
        } else {
            gd_disk(c,x,y+16,9,GD_INK);
            gd_disk(c,x,y+16,7,p->old?GD_RGB(0x90d55b):GD_PAPER);
            if (p->xbox) gd_shape(c,x,y+16,SDL_CONTROLLER_BUTTON_A,4,GD_RGB(0x344559));
        }
    }
    for(int side=-1;side<=1;side+=2) {
        int on=!!(held&(1u<<(side<0?SDL_CONTROLLER_BUTTON_BACK:SDL_CONTROLLER_BUTTON_START)));
        GuideColor fill=on?GD_GOLD:GD_INK;
        GuideColor ink=on?GD_INK:GD_PAPER;
        if(p->ps && !p->old) {
            int u=x+side*33;
            gd_box(c,u-3,y+7,7,13,3,fill);
            gd_rect(c,u-1,y+9,2,6,ink);
        } else if(p->pro) {
            int u=x+side*22;
            gd_rect(c,u-5,y+14,11,4,fill);
            if(side>0) gd_rect(c,u-2,y+11,4,10,fill);
            gd_rect(c,u-4,y+15,9,1,ink);
            if (side>0) gd_rect(c,u,y+12,1,8,ink);
        } else if(p->old) {
            int u=x+side*17,v=y+24;
            if (p->ps && side<0) {
                gd_rect(c,u-6,v-4,13,9,fill);
                gd_rect(c,u-4,v-2,9,5,ink);
            } else {
                if (p->xbox) gd_disk(c,u,v,6,fill);
                for (int i=-3;i<=3;i++) {
                    int k=(4-i)/2;
                    gd_rect(c,u+side*i,v-k,1,2*k+1,ink);
                }
            }
        } else {
            int u=x+side*17,v=y+29;
            gd_disk(c,u,v,6,fill);
            if(side<0) {
                gd_rect(c,u-3,v-3,5,5,ink); gd_rect(c,u-2,v-2,3,3,fill);
                gd_rect(c,u-1,v-1,5,5,ink); gd_rect(c,u,v,3,3,fill);
            } else for(int i=-2;i<=2;i+=2) gd_rect(c,u-3,v+i,7,1,ink);
        }
    }
    const int dx[]={0,14,-14,0},dy[]={14,0,0,-14};
    for(int i=0;i<4;i++)
        gd_face(c,p,x+(p->ps?50:48)+dx[i],y+29+dy[i],i,7,!!(held&(1u<<i)));
}

// Direction pairs refer to either the D-pad or left stick.
enum { GD_LR=-2, GD_UD=-3, GD_UP=-4, GD_DOWN=-5, GD_PAN=-6, GD_STICK_PAN=-7 };
static void gd_arrow(GuideCanvas *c,int x,int y,int dx,int dy) {
    gd_disk(c,x,y+1,10,GD_INK);
    gd_disk(c,x,y,9,GD_METAL);
    gd_disk(c,x,y,8,GD_RGB(0x273969));
    for (int k=-4;k<=4;k++)
        gd_rect(c,x+k*dx-1,y+k*dy-1,3,3,GD_PAPER);
    for (int k=0;k<5;k++) for (int t=-k;t<=k;t++)
        gd_dot(c,x+(5-k)*dx+t*dy,y+(5-k)*dy+t*dx,GD_PAPER);
}

static void gd_binding(GuideCanvas *c,const GuidePad *p,int x,int y,int button,int on) {
    if (button==GD_PAN || button==GD_STICK_PAN) {
        gd_key(c,x,y,"R STICK",51,16,0);
    } else if (button==GD_LR || button==GD_UD) {
        int v=button==GD_UD;
        gd_arrow(c,x-11,y,v?0:-1,v?-1:0);
        gd_arrow(c,x+11,y,v?0:1,v?1:0);
    } else if (button==GD_UP || button==GD_DOWN) {
        gd_arrow(c,x,y,0,button==GD_UP?-1:1);
    } else if (button>=SDL_CONTROLLER_BUTTON_A && button<=SDL_CONTROLLER_BUTTON_Y) {
        gd_face(c,p,x,y,button,9,on);
    } else if (button==SDL_CONTROLLER_BUTTON_LEFTSTICK) {
        for (int i=0;i<3;i++) {
            GuideColor tone=i==0?GD_INK:i==1?GD_METAL:GD_RGB(0x384576);
            gd_rect(c,x-22+i,y-4+i,19-2*i,9-2*i,tone);
            gd_rect(c,x-17+i,y-9+i,9-2*i,19-2*i,tone);
        }
        gd_disk(c,x-13,y,2,GD_PAPER);
        gd_text(c,x-1,y,"/",9,6,1,GD_METAL,0);
        gd_disk(c,x+12,y,9,GD_INK);
        gd_disk(c,x+12,y-1,8,GD_METAL);
        gd_disk(c,x+12,y,7,GD_RGB(0x293b68));
        gd_text(c,x+12,y,"L",8,9,1,GD_PAPER,0);
    } else {
        const char *label=button==SDL_CONTROLLER_BUTTON_START?p->start:
                          button==SDL_CONTROLLER_BUTTON_BACK?p->back:
                          button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER?p->lb:
                          button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER?p->rb:p->rt;
        int w=!strcmp(label,"VIEW")?51:gd_measure(label,9)+8;
        gd_key(c,x,y,label,w<27?27:w>52?52:w,16,on);
    }
}

static void gd_border(GuideCanvas *c,int width,int height) {
    memset(c,0,sizeof *c);
    gd_box(c,4,4,width,height,10,0x9a080515);
    gd_box(c,0,0,width,height,9,GD_RGB(0x13091b));
    gd_box(c,2,2,width-4,height-4,8,GD_RGB(0x8b3b12));
    gd_box(c,2,2,width-6,height-6,8,GD_RGB(0xff9c32));
    gd_box(c,3,3,width-8,height-8,7,GD_RGB(0xffec79));
    gd_box(c,6,6,width-12,height-12,5,GD_RGB(0x8c4718));
    gd_box(c,7,7,width-14,height-14,4,GD_RGB(0x080e44));
    gd_box(c,9,9,width-18,height-18,3,GD_RGB(0x424a9a));
    for(int y=11;y<height-10;y++) {
        int k=(y<13 || y>height-13)?1:0;
        gd_rect(c,11+k,y,width-22-2*k,1,gd_mix(GD_RGB(0x252581),GD_RGB(0x102664),y*220/height));
    }
    gd_rect(c,10,3,width-20,1,GD_RGB(0xffffca));
    gd_rect(c,3,10,1,height-20,GD_RGB(0xffffca));
    for(int i=0;i<4;i++) {
        int x=i&1?width-8:7,y=i&2?height-8:7;
        gd_disk(c,x,y,5,GD_RGB(0x803c22));
        gd_gem(c,x,y,5);
    }
}
static void gd_frame(GuideCanvas *c,const GuidePad *p,const char *heading) {
    gd_border(c,GD_W,GD_H);
    gd_text(c,84,26,heading,11,130,1,GD_LIGHT,1);
    int title_size=gd_cap_size(p->title,13,152);
    int tw=gd_measure(p->title,title_size);
    gd_text(c,GD_MID,26,p->title,title_size,152,1,GD_PAPER,1);
    for(int i=-1;i<=1;i+=2) gd_gem(c,GD_MID+i*(tw/2+12),26,4);
    int keyboard=!strcmp(p->lt,"SPACE");
    gd_text(c,GD_W-(keyboard?119:108),26,"HOLD",12,57,1,GD_LIGHT,1);
    gd_key(c,GD_W-55,25,p->lt,keyboard?58:33,18,1);
    for(int i=-1;i<=1;i++) gd_rule(c,GD_MID+158*i,39,74);
}

// Regular actions are read with the guide trigger released. Physical
// button indices are shared with the SDL input path, including Switch A.
typedef struct { int button; const char *label; int dim; } GuideRow;
typedef struct { const char *heading; int count; GuideRow row[10]; } GuideActions;
static void gd_add(GuideActions *a,int button,const char *label) {
    if(a->count<(int)SDL_arraysize(a->row))a->row[a->count++]=(GuideRow){button,label,0};
}
#include "guide_actions.h"
static GuideActions gd_actions(SDL_GameControllerType type,int context) {
    int south=pad_south_confirm(type);
    int accept=south?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B;
    int back=south?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A;
    int move=SDL_CONTROLLER_BUTTON_LEFTSTICK,top=SDL_CONTROLLER_BUTTON_Y;
    GuidePage page=context&GUIDE_PAGE_MASK;
    int editable=!(context&(GUIDE_FIXED|GUIDE_ALT));
    GuideActions a={.heading="UNIT CARD"};
    switch (page) {
    case GUIDE_EDIT:
        a.heading="VIEW STATUS";
        gd_add(&a,move,"MEMBER");
        if (editable) gd_add(&a,top,"FOCUS NAME");
        gd_add(&a,back,"CLOSE");
        break;
    case GUIDE_DETAIL:
        gd_add(&a,move,"TURN PAGE");
        if (editable) gd_add(&a,top,"FOCUS NAME");
        gd_add(&a,accept,"CLOSE");
        gd_add(&a,back,"CLOSE");
        break;
    case GUIDE_ENEMY:
        a.heading="ENEMY CARD";
        gd_add(&a,accept,"CLOSE"); gd_add(&a,back,"CLOSE");
        break;
    case GUIDE_COMMAND: case GUIDE_MEMBER: case GUIDE_HEADER:
        a.heading="SQUAD CARD";
        gd_add(&a,move,"NAVIGATE");
        if (page==GUIDE_HEADER) {
            gd_add(&a,accept,editable?"RENAME":"NEXT PAGE");
            if (editable) gd_add(&a,SDL_CONTROLLER_BUTTON_X,"NEXT PAGE");
        } else {
            gd_add(&a,accept,page==GUIDE_MEMBER?"VIEW STATS":"CONFIRM");
            if (editable) gd_add(&a,top,"FOCUS NAME");
            if (page==GUIDE_COMMAND) gd_add(&a,SDL_CONTROLLER_BUTTON_BACK,"MENU HELP");
        }
        gd_add(&a,back,"CLOSE");
        break;
    case GUIDE_FOCUS:
        gd_add(&a,accept,"RENAME"); gd_add(&a,back,"BACK");
        gd_add(&a,move,"BACK"); gd_add(&a,top,"BACK");
        break;
    case GUIDE_NEW_NAME: case GUIDE_RENAME:
        a.heading=page==GUIDE_RENAME?"RENAME":"NAME ENTRY";
        gd_add(&a,move,"MOVE FAIRY");
        gd_add(&a,accept,"SELECT KEY");
        gd_add(&a,SDL_CONTROLLER_BUTTON_X,"ERASE");
        a.row[a.count-1].dim=!!(context&GUIDE_EMPTY);
        if (page==GUIDE_RENAME) {
            gd_add(&a,SDL_CONTROLLER_BUTTON_START,"FINISH");
            a.row[a.count-1].dim=!!(context&GUIDE_EMPTY);
            gd_add(&a,SDL_CONTROLLER_BUTTON_BACK,"CANCEL");
            gd_add(&a,top,"ORIGINAL");
            if (context&GUIDE_EMPTY) gd_add(&a,back,"CANCEL");
        }
        break;
    case GUIDE_NAME_OK:
        a.heading="CHECK NAME";
        gd_add(&a,move,"YES / NO"); gd_add(&a,accept,"CONFIRM");
        gd_add(&a,back,"RE-ENTER");
        break;
    default:
        gd_context_rows(&a,context,accept,back);
        break;
    }
    if (context&GUIDE_PAUSED) {
        for (int i=0;i<a.count;i++) a.row[i].dim=1;
    }
    // RT still cycles the preset during a full pause.
    if (page!=GUIDE_RENAME && page!=GUIDE_NEW_NAME) gd_add(&a,-1,"CYCLE SPEED");
    return a;
}

// Keep the logical Select action in gd_actions for the keyboard guide.
// On controllers it moves to the trigger column with its specific use.
static GuideActions gd_pad_actions(SDL_GameControllerType type,int context,GuideRow *select) {
    GuideActions a=gd_actions(type,context);
    *select=(GuideRow){SDL_CONTROLLER_BUTTON_BACK,"SNES SELECT",!!(context&GUIDE_PAUSED)};
    int n=0;
    for (int i=0;i<a.count;i++) {
        if (a.row[i].button==SDL_CONTROLLER_BUTTON_BACK) *select=a.row[i];
        else a.row[n++]=a.row[i];
    }
    a.count=n;
    gd_add(&a,SDL_CONTROLLER_BUTTON_BACK,"PAUSE MENU");
    return a;
}

static void gd_pad_layout(GuideCanvas *c,SDL_GameControllerType type,Uint32 buttons,int context) {
    GuidePad p=guide_layout(type);
    GuideRow select;
    GuideActions actions=gd_pad_actions(type,context,&select);
    int editing=(context&GUIDE_PAGE_MASK)==GUIDE_RENAME;
    gd_prepare();
    gd_frame(c,&p,actions.heading);
    int pitch=actions.count>8?18:actions.count==8?20:actions.count==7?22:actions.count>=5?25:30;
    int pan=0;
    for (int i=0;i<actions.count;i++) {
        int cy=125+(2*i-actions.count+1)*pitch/2;
        const GuideRow *row=&actions.row[i];
        if ((editing || (context&GUIDE_PAGE_MASK)==GUIDE_NEW_NAME) &&
            row->button==SDL_CONTROLLER_BUTTON_X && !(context&GUIDE_EMPTY)) {
            gd_face(c,&p,28,cy,SDL_CONTROLLER_BUTTON_X,9,0);
            gd_text(c,41,cy,"/",10,7,1,GD_METAL,0);
            gd_face(c,&p,54,cy,pad_south_confirm(type)?SDL_CONTROLLER_BUTTON_B:SDL_CONTROLLER_BUTTON_A,9,0);
        } else gd_binding(c,&p,37,cy,row->button,0);
        int label_x=66;
        if (row->button==GD_PAN || row->button==GD_STICK_PAN) pan=1;
        if (row->button==GD_PAN) {
            // Free movement also has the original face-button + direction.
            gd_text(c,70,cy,"/",10,7,1,GD_METAL,0);
            gd_face(c,&p,83,cy,SDL_CONTROLLER_BUTTON_X,8,0);
            gd_text(c,97,cy,"+",9,9,1,GD_LIGHT,0);
            gd_cross(c,111,cy,8,0,0);
            label_x=126;
        }
        gd_text(c,label_x,cy,row->label,10,162-label_x,0,row->dim?GD_RGB(0x9299bd):GD_PAPER,1);
    }
    if ((context&GUIDE_FIXED) || (context&GUIDE_PAGE_MASK)==GUIDE_ENEMY)
        gd_text(c,86,193,gd_locked_name,10,126,1,GD_METAL,1);
    _Static_assert(PAD_SHORTCUT_COUNT==6,"update the guide for new bindings");
    Uint32 lit=0;
    const PadShortcut *selected=NULL;
    int shown=0;
    for (int i=0;i<(int)PAD_SHORTCUT_COUNT;i++) {
        const PadShortcut *shortcut=&pad_shortcuts[i];
        if (editing && !(shortcut->action&PAD_WHILE_RENAMING)) continue;
        int cy=editing ? 64+32*shown : 58+26*shown;
        ++shown;
        int button=shortcut->button;
        int on=!!(buttons & (1u<<button));
        if(on) {
            gd_box(c,326,cy-10,148,21,3,GD_LIGHT);
            gd_box(c,327,cy-9,146,19,2,GD_RGB(0x4645ac));
            selected=shortcut;
            lit|=1u<<button;
        }
        gd_binding(c,&p,352,cy,button,on);
        const char *label=shortcut->action==PAD_SELECT ? select.label :
                          shortcut->action==PAD_PAUSE && (context&GUIDE_PAUSED) ?
                          "RESUME" : shortcut->caption;
        int dim=shortcut->action==PAD_SELECT && select.dim;
        gd_text(c,381,cy,label,10,91,0,on?GD_LIGHT:dim?GD_RGB(0x9299bd):GD_PAPER,1);
    }
    if (editing) {
        gd_rule(c,400,151,67);
        gd_text(c,400,165,"GAME PAUSED",11,135,1,GD_LIGHT,1);
        gd_text(c,400,181,"SAVE / LOAD",11,135,1,GD_METAL,1);
        gd_text(c,400,196,"UNAVAILABLE",11,135,1,GD_METAL,1);
    }
    gd_diagram(c,&p,lit);
    if (pan) gd_text(c,GD_MID+23,p.ps?139:135,"R",9,10,1,GD_LIGHT,1);
    // Show the current chord between the grips. The example remains
    // visible even if the shortcut changes the viewport or pauses play.
    if (selected) {
        int menu=selected->button==SDL_CONTROLLER_BUTTON_START || selected->button==SDL_CONTROLLER_BUTTON_BACK;
        gd_key(c,GD_MID-(menu?30:23),178,p.lt,27,16,1);
        gd_text(c,GD_MID-(menu?9:1),178,"+",11,11,1,GD_LIGHT,0);
        gd_binding(c,&p,GD_MID+(menu?23:20),178,selected->button,1);
    } else {
        gd_text(c,GD_MID-14,169,"RELEASE",9,52,1,GD_PAPER,1);
        gd_key(c,GD_MID+28,169,p.lt,24,14,1);
        gd_text(c,GD_MID,186,"TO CLOSE",9,80,1,GD_PAPER,1);
    }

}

static void guide_drop(PadGuide *g) {
    gd_drop(&g->image);
    g->valid=0;
}
static const GamePad *guide_active(PadGuide *g,const GamePad *pads) {
    const GamePad *pick=NULL;
    for(int i=0;i<4;i++) {
        if(!pads[i].device || !pads[i].direction[SDL_CONTROLLER_AXIS_TRIGGERLEFT]) continue;
        if (!pick) pick=&pads[i];
        if (pads[i].id==g->owner) return &pads[i];
    }
    g->owner=pick?pick->id:-1;
    return pick;
}
#include "keyboard_guide.h"

// Use the same button art on the tracker and both guides. Classes
// reserves the west face for the parent class, so use the trigger there.
static int gd_days_icon_width(int type,int classes) {
    return type<0?13:classes?30:20;
}
static void gd_days_icon(GuideCanvas *c,int x,int y,int type,int classes) {
    if(type<0)gk_mouse_icon(c,x,y,1,0);
    else {
        GuidePad p=guide_layout((SDL_GameControllerType)type);
        gd_binding(c,&p,x,y,classes?-1:SDL_CONTROLLER_BUTTON_X,0);
    }
}
static void gd_days_help(GuideCanvas *c,int y,int type,GuideColor color) {
    const char *first=type<0?"Click Map Days in the pause menu to show or hide it.":
                             "Show or hide Map Days in the pause menu";
    const char *second="In Classes";
    int a=gd_measure(first,10),b=gd_measure(second,10);
    int icon=gd_days_icon_width(type,0),trigger=gd_days_icon_width(type,1);
    int width=icon+6+a+(type<0?0:20+trigger+6+b);
    int x=GD_MID-width/2;
    gd_days_icon(c,x+icon/2,y,type,0);
    x+=icon+6;
    gd_text(c,x,y,first,10,a,0,color,1);
    if(type>=0) {
        x+=a+20;
        gd_days_icon(c,x+trigger/2,y,type,1);
        gd_text(c,x+trigger+6,y,second,10,b,0,color,1);
    }
}
static void gd_days_footer(GuideCanvas *c,int type) {
    gd_box(c,2,GD_TH+2,GD_W,28,6,GD_GOLD);
    gd_box(c,4,GD_TH+4,GD_W-4,24,5,GD_RGB(0x151c5b));
    gd_days_help(c,GD_TH+16,type,GD_LIGHT);
}

// Both devices use one texture. Changing devices, resolution or active
// controls invalidates it, even while the emulated machine is paused.
static void guide_present(PadGuide *g,SDL_Renderer *ren,const GamePad *pad,int margin,int context) {
    int type=pad?(int)pad->type:-1;
    Uint32 held=pad?pad->buttons:0;
    int gh=GD_TH+(g->map_help?32:0);
    int status=gd_size(&g->image,ren,GD_TW,gh);
    if (!status) return;
    if(status==2 || !g->valid || g->type!=type || g->held!=held || g->context!=context) {
        static GuideCanvas canvas;
        if (pad) gd_pad_layout(&canvas,pad->type,held,context);
        else gd_keyboard_layout(&canvas,context);
        if(g->map_help)gd_days_footer(&canvas,type);
        if(!gd_upload(&g->image,&canvas,GD_TW,gh)) return;
        g->valid=1;
        g->type=type;
        g->held=held;
        g->context=context;
    }
    gd_blit(&g->image,ren,margin+(256-GD_W/2)/2,(224-(gh-4)/2)/2,GD_TW,gh);
}
#undef GD_RGB
#undef GD_INK
#undef GD_PAPER
#undef GD_GOLD
#undef GD_LIGHT
#undef GD_METAL
