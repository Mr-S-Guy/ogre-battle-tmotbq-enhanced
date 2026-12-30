#pragma once
// In a fight BG1 holds the desk, playing surface AND both status boxes.
// Finish the two short ends of the board from its own material. A 2:1
// isometric edge advances by one row per pair of pixels. The grain and
// bevel are sampled from clear portions of the current scene, excluding
// the status boxes at x=8..87 and x=168..247.
static uint32_t desk[224][256];
static int desk_rows;
// The first page of the 512-wide spell map holds a moving projectile
// (BG2 $48) or an expanding cloud ($40). The second page is padding.
// Keep only a span of genuine spell pixels translated beyond the camera.
// In particular, never wrap the opposite side of a 256-wide effect.
// Store 5-bit colors at scanline time. The desk is assembled after row 224.
typedef struct {
    int start, count;
    uint16_t ink[WIDE_LIMIT];
} DeskSpellRow;
static DeskSpellRow desk_spell[224];
static void desk_spell_line(int line) {
    DeskSpellRow *row=&desk_spell[line-1];
    row->count=0;
    if (bgmode!=9 || bgnba[0]!=0x30 || (bgsc[1]!=0x43 && bgsc[1]!=0x49) ||
        tm!=6 || ts!=0x11 || tmw!=2 || tsw || cgwsel!=2 || cgadsub!=0x22 ||
        inidisp!=15 || (mosaic&2) || w12sel!=0xc0) return;

    int h=(int16_t)bghofs[1], cloud=bgsc[1]==0x43;
    if (cloud && (ram8(0x1cf2)&127)!=74) return;
    // Alternate double-page layouts (e.g. Tornado) use the other
    // tilemap page and must remain under the original game mask.
    if (!h || (cloud && (h<=-128 || h>=128))) return;
    int edge=h>0?0:255;
    if (win[1][edge]) return;
    int lo=h>0?-WIDE_LIMIT:256, hi=h>0?0:256+WIDE_LIMIT;
    if (lo < -h) lo=-h;
    int span=cloud?192:64;
    if (hi>span-h) hi=span-h;
    // The ICECLOUD reveal is a symmetric window. When one end hits
    // the hardware limit continue the radius from the other end.
    if (cloud && h==12 && wh[2]==0 && wh[3]<255) {
        int left=160-(int)wh[3];
        if (lo<left) lo=left;
    }
    if (hi<=lo) return;
    int y=(line+bgvofs[1])&(cloud?511:255);
    int base=((bgsc[1]&0xfc)<<8)+((y&256)?0x800:0)+((y>>3)&31)*32;
    row->start=lo&255;
    row->count=hi-lo;
    for (int x=lo;x<hi;) {
        int u=h+x;
        uint16_t entry=vword(base+(u>>3));
        int fy=(y&7)^((entry&0x8000)?7:0), flip=(entry&0x4000)?7:0;
        uint16_t tile=0x3000+(entry&1023)*16;
        int n=8-(u&7);
        if (n>hi-x) n=hi-x;
        for (int i=0;i<n;i++,x++) {
            int c=decode_px(tile,4,((u+i)&7)^flip,fy);
            row->ink[x-lo]=c?cgram[((entry>>10)&7)*16+c]:0;
        }
    }
}

// The desk and additive effects use the same 5-bit math as compose_pixel.
static void desk_add(uint32_t *p,unsigned ink) {
    unsigned r=((*p>>19)&31)+(ink&31);
    unsigned g=((*p>>11)&31)+((ink>>5)&31);
    unsigned b=((*p>>3)&31)+((ink>>10)&31);
    if (r>31) r=31;
    if (g>31) g=31;
    if (b>31) b=31;
    unsigned rgb=(r<<16)|(g<<8)|b;
    *p=0xff000000u|(rgb<<3)|((rgb>>2)&0x070707);
}

#include "desk_obj.h"
#include "desk_effect.h"

static void desk_spell_finish(void) {
    for (int y=0;y<224;y++) {
        DeskSpellRow *row=&desk_spell[y];
        for (int j=0;j<row->count;j++) {
            unsigned ink=row->ink[j];
            if (!ink) continue;
            uint32_t *p=&wide_pixels[y][row->start+j];
            desk_add(p,ink);
        }
    }
}

static void desk_finish(void) {
    for (int side=0;side<2;side++) {
        int mid=100+48*side;
        for (int d=1;d<=WIDE_LIMIT;d++) {
            int dst=side?d-1:256-d;
            int k=(128-d)&7, shift=(k+d)/2;
            int edge=side?255-k:k;
            int tex=side?191+d:64-d;
            int half=20-d/2;
            for (int y=0;y<224;y++) {
                // Dark wood under the books. The first/last eight
                // columns are outside both character panels.
                int row=168+((y+(side?shift:-shift))&31);
                uint32_t color=desk[row][k];
                if (!side && y+shift<35+k/2) color=desk[y+shift][edge];
                if (side && y>=60+d/2 && y<115-d/2) {
                    int v=y<87 ? y-d/2 : y+d/2;
                    int x=255-((d*3+y/4)&3);
                    color=desk[v][x];
                }
                if (half>0 && y>=mid-half && y<mid+half+9) {
                    if (y>=mid-half+7 && y<mid+half-7)
                        color=desk[y][tex]; // the floor repeats every 64 pixels
                    else if (y<mid && y<mid+half-7)
                        color=desk[y-32][tex];
                    else
                        color=desk[y+shift][edge];
                }
                wide_pixels[y][dst]=color;
            }
        }
    }
    desk_obj_finish();
    desk_spell_finish();
    desk_effect_finish();
}

static void desk_line(int line,const PEnt *pl,int pn) {
    // Keep all source pixels used by desk_finish, even with narrow
    // margins. Its wood and edge samples use the outer eight columns.
    // Floor samples require half>0 (d=1..39) and read y or y-32
    // within mid-20..mid+28, so keep rows mid-52 through mid+28.
    // Quake uses the scrolling desk itself as the second operand.
    // Sample its offset blend before extending the floor and bevels.
    int mask=(bgsc[1]==0x58 && bgnba[0]==0 && tm==0x15 && ts==2 &&
              cgwsel==0x22 && cgadsub==0x43 && (ram8(0x1cf2)&127)==15)?3:1;
    int y=line-1;
    for (int x=0;x<8;x++) desk[y][x]=compose_pixel(pl,pn,x,mask);
    for (int x=248;x<256;x++) desk[y][x]=compose_pixel(pl,pn,x,mask);
    if (y>=48 && y<=128)
        for (int x=25;x<=63;x++) desk[y][x]=compose_pixel(pl,pn,x,mask);
    if (y>=96 && y<=176)
        for (int x=192;x<=230;x++) desk[y][x]=compose_pixel(pl,pn,x,mask);
    desk_spell_line(line);
    desk_effect_line(line);
    desk_obj_line(line,pl,pn);
    if (++desk_rows==224) desk_finish();
}
