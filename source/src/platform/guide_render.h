// Guide panels keep their pixel-art shapes. Compose the lettering directly
// at the output pixel size so glyphs never pass through the game upscaler.
#pragma once
#include "guide_outlines.h"

// Coverage depends only on glyph and raster dimensions. Scrolling can
// reuse it for every color, offset and shadow, including clipped glyphs.
// Four sizes per character, bounded storage, direct path for huge text.
enum { INK_SETS=4, INK_PIXELS=8192 };
typedef struct { int w,h; uint8_t mask[INK_PIXELS]; } InkMask;
static void gd_ink(uint32_t *dst,int stride,int width,int height,int x,int y,
                   int w,int h,unsigned ch,uint32_t color) {
    if (ch>=128 || w<1 || h<1 || w>256) return;
    int begin=gd_ranges[ch][0],end=gd_ranges[ch][1];
    if (begin==end) return;
    int first=-(h+7)/8,last=(h*11+7)/8;
    static InkMask masks[128][INK_SETS];
    static unsigned next[128];
    InkMask *cache=NULL;
    int found=0;
    if(last-first<=INK_PIXELS/w) {
        for(int i=0;i<INK_SETS;i++) {
            InkMask *m=&masks[ch][i];
            if(m->w==w && m->h==h){cache=m;found=1;break;}
        }
        if(!found) {
            cache=&masks[ch][next[ch]++%INK_SETS];
            cache->w=w;cache->h=h;
        }
    }
    // Four sub-scanlines per row, analytic coverage in the horizontal
    // direction. Keep the overshoot of round letters and the tail of Q.
    if(!found) for(int row=first;row<last;row++) {
        if(!cache && (unsigned)(row+y)>=(unsigned)height) continue;
        int coverage[256]={0};
        for (int s=0;s<4;s++) {
            int line=((row*8+2*s+1)*128)/h;
            int cuts[32],n=0;
            for (int i=begin;i<end;i++) {
                const int16_t *e=gd_edges[i];
                if (line<e[1] || line>=e[3]) continue;
                int t=e[0]+(line-e[1])*(e[2]-e[0])/(e[3]-e[1]);
                if (n==32) break;
                int k=n++;
                while (k && cuts[k-1]>t) { cuts[k]=cuts[k-1]; k--; }
                cuts[k]=t;
            }
            for (int i=0;i+1<n;i+=2) {
                int a=cuts[i]*w,b=cuts[i+1]*w;
                while (a<b) {
                    int px=a/1024,stop=(px+1)*1024;
                    if (stop>b) stop=b;
                    coverage[px]+=stop-a;
                    a=stop;
                }
            }
        }
        if(cache) {
            for(int i=0;i<w;i++)cache->mask[(row-first)*w+i]=(coverage[i]*255+2048)/4096;
        } else {
            uint32_t *d=dst+(row+y)*stride;
            for(int i=0;i<w;i++) if(coverage[i] && (unsigned)(x+i)<(unsigned)width)
                d[x+i]=gd_mix(d[x+i],color,(coverage[i]*255+2048)/4096);
        }
    }
    if(cache)for(int row=first;row<last;row++) {
        if((unsigned)(row+y)>=(unsigned)height)continue;
        const uint8_t *a=cache->mask+(row-first)*w;
        uint32_t *d=dst+(row+y)*stride;
        for(int i=0;i<w;i++) if(a[i] && (unsigned)(x+i)<(unsigned)width)
            d[x+i]=gd_mix(d[x+i],color,a[i]);
    }
}

static int gd_scale(int a,int width,int design) {
    return (a*width+design/2)/design;
}
// Round each ink edge once at output resolution. A word space has no
// ink, and the shadow offset must never be subtracted from the advance.
static int gd_glyph_bounds(int pos,char ch,int extent,int units,int *left) {
    const int16_t *m=gd_metric(ch);
    int a=((pos+m[1])*extent+units/2)/units;
    int b=((pos+m[2])*extent+units/2)/units;
    if(a<0)a=0;
    if(a>=extent)a=extent-1;
    if(b>extent)b=extent;
    *left=a;
    return b>a?b-a:1;
}
static void gd_letters(const GuideCanvas *c,int sw,int sh,uint32_t *dst,int stride,int w,int h) {
    for(int j=0;j<c->count;j++) {
        const GuideLine *l=c->lines+j;
        int natural=gd_measure(l->s,l->size),units=gd_units(l->s);
        if (!natural) continue;
        int size=gd_scale(l->size,h,sh);
        int extent=gd_scale(natural>l->limit?l->limit:natural,w,sw);
        if(extent<1 || size<1)continue;
        int x=gd_scale(l->x,w,sw)-(l->center?extent/2:0);
        int y=gd_scale(l->y,h,sh)-size/2;
        int gap=gd_scale(1,w,sw);
        if (gap<1) gap=1;
        // Crop partial rows at the same scroll boundary as the artwork.
        int top=0,end=h;
        if(l->clip_end) {
            top=gd_scale(l->clip_top,h,sh);
            end=gd_scale(l->clip_end,h,sh);
            if(top<0 || end>h || top>=end)continue;
        }
        for(int pass=l->shadow;pass>=0;pass--) {
            int pos=0,drop=pass?gap:0;
            for(const char *p=l->s;*p;p++) {
                int left;
                int width=gd_glyph_bounds(pos,*p,extent,units,&left);
                pos+=gd_metric(*p)[0];
                if(*p==' ')continue;
                gd_ink(dst+top*stride,stride,w,end-top,x+left+drop,y+drop-top,width,size,
                       (unsigned char)*p,pass?GD_INK:l->color);
            }
        }
    }
}

// Native, integer-aligned pixels for the outlines and nearest sampling for
// the hard-edged, SNES-style border and artwork. Never blur the final panel.
static void gd_raster(const GuideCanvas *c,int sw,int sh,uint32_t *dst,int stride,int w,int h) {
    int prev=-1;
    int cols[GD_TW*8];
    for(int i=0;i<w;i++) cols[i]=(2*i+1)*sw/(2*w);
    for(int j=0;j<h;j++) {
        uint32_t *d=dst+j*stride;
        int row=(2*j+1)*sh/(2*h);
        if (row==prev) memcpy(d,d-stride,w*sizeof *d);
        else for(int i=0;i<w;i++) d[i]=c->px[row][cols[i]];
        prev=row;
    }
    gd_letters(c,sw,sh,dst,stride,w,h);
}

typedef struct { SDL_Texture *texture; int w,h; } GuideImage;

static void gd_drop(GuideImage *a) {
    if(a->texture) SDL_DestroyTexture(a->texture);
    *a=(GuideImage){0};
}
static int gd_size(GuideImage *a,SDL_Renderer *r,int sw,int sh) {
    float sx=1,sy=1;
    SDL_RenderGetScale(r,&sx,&sy);
    int w=(int)(sw*sx/2+.5f),h=(int)(sh*sy/2+.5f);
    if(w<1 || h<1) return 0;
    // Cap the largest cached panel at 8x design size, including 8K.
    if(w>sw*8) w=sw*8;
    if(h>sh*8) h=sh*8;
    if(a->texture && (a->w!=w || a->h!=h)) gd_drop(a);
    if(!a->texture) {
        a->texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        if (!a->texture) return 0;
        SDL_SetTextureBlendMode(a->texture,SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(a->texture,SDL_ScaleModeNearest);
        a->w=w; a->h=h;
        return 2;
    }
    return 1;
}
static int gd_upload(GuideImage *a,const GuideCanvas *c,int sw,int sh) {
    void *pixels;
    int pitch;
    if (SDL_LockTexture(a->texture,NULL,&pixels,&pitch)<0) { gd_drop(a); return 0; }
    gd_raster(c,sw,sh,pixels,pitch/4,a->w,a->h);
    SDL_UnlockTexture(a->texture);
    return 1;
}

// SDL's integer destination conversion can truncate the scaled width by a
// pixel (e.g. a 497-pixel hint at 1080p becomes 496). Place the texture
// directly on the output grid, then restore the game's exact input scale.
static void gd_blit(const GuideImage *a,SDL_Renderer *r,int left,int top,int sw,int sh) {
    float sx,sy;
    SDL_RenderGetScale(r,&sx,&sy);
    SDL_Rect dest={(int)(left*sx+.5f),(int)(top*sy+.5f),
                   (int)(sw*sx/2+.5f),(int)(sh*sy/2+.5f)};
    if (SDL_RenderSetScale(r,1,1)<0) return;
    SDL_RenderCopy(r,a->texture,NULL,&dest);
    SDL_RenderSetScale(r,sx,sy);
}
