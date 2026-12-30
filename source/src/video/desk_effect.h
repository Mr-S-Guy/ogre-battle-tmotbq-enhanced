#pragma once
// The battle engine changes BG2's mapping while a single spell plays.
// $1cf2 gives the loaded effect kind (not the attack number). Read it
// together with the active PPU layout. Inactive texture pages often
// contain valid-looking art from the preceding spell or the status HUD.
typedef struct {
    int count, slope;
    uint32_t ink[WIDE_LIMIT];
} DeskWing;
static DeskWing wing[224][2];

// A zero entry is transparent. Bit 15 marks a solid foreground pixel.
// High-priority tiles cover the ground. Low-priority tiles can be
// shadows. Keep the priority until the color operator is known.
enum { FX_SOLID=0x8000, FX_HIGH=0x10000, FX_HALF=0x20000, FX_SUB=0x40000 };
static unsigned wing_pixel(int x,int y) {
    unsigned sx=bgsc[1], base=(sx&0xfc)<<8;
    unsigned page=((sx&1)&&(x&256)) + ((sx&2)&&(y&256))*(1+(sx&1));
    unsigned entry=vword(base+page*1024+((y&248)<<2)+((x&255)>>3));
    int fx=(x&7)^((entry&0x4000)?7:0);
    int fy=(y&7)^((entry&0x8000)?7:0);
    int c=decode_px(0x3000+(entry&1023)*16,4,fx,fy);
    if (!c) return 0;
    return FX_SOLID|((entry&0x2000)?FX_HIGH:0)|(cgram[((entry>>10)&7)*16+c]&0x7fff);
}
static unsigned wing_dim(unsigned color,int num,int den) {
    unsigned r=(color&31)*num/den, g=((color>>5)&31)*num/den, b=((color>>10)&31)*num/den;
    return r|(g<<5)|(b<<10);
}

// The Strength card uses three animation pages. Its incoming bolt
// begins exactly at x=0, with the impact stored at the opposite edge.
// Follow the live stroke into the margin along three different paths.
// Sampling the edge preserves its palette, outline and changing thickness.
static void desk_strength(int line,int sc) {
    if ((sc!=0x40 && sc!=0x44 && sc!=0x48) || bghofs[1] ||
        (bgvofs[1]&255)!=255 || win[1][0]) return;
    static const int8_t bend[3][17]={
        {0,4,3,-4,-5,-13,-16,-20,-23,-27,-29,-30,-33,-43,-40,-45,-52},
        {0,-3,-2,-8,-14,-12,-14,-23,-27,-26,-30,-38,-47,-46,-51,-58,-60},
        {0,-3,-10,-10,-7,-12,-22,-24,-22,-29,-38,-42,-41,-47,-57,-59,-66}
    };
    const int8_t *path=bend[(sc-0x40)/4];
    int y=line-1;
    DeskWing *r=&wing[y][0];
    for (int d=0;d<WIDE_LIMIT;d++) {
        int i=d>>3;
        int v=y-path[i]-(path[i+1]-path[i])*(d&7)/8;
        if ((unsigned)v>=224) continue;
        unsigned ink=wing_pixel(0,v)&32767;
        if (!ink) continue;
        while (r->count<d)r->ink[r->count++]=0;
        r->ink[r->count++]=(uint16_t)ink;
    }
}

static void desk_effect_line(int line) {
    DeskWing *both=wing[line-1];
    both[0].count=both[1].count=0;
    both[0].slope=both[1].slope=0;
    if (bgmode!=9 || bgnba[0]!=0x30 || inidisp!=15 || !((tm|ts)&2)) return;
    int kind=ram8(0x1cf2)&127, sc=bgsc[1];
    int main_add=tm==6 && ts==0x11 && cgadsub==0x22 && cgwsel==2;
    int sub_add=tm==0x15 && ts==2 && cgadsub==3 && (cgwsel&2);
    int solid=0,width=0,reach=WIDE_LIMIT,fade=0,pattern=0,ray=0,clamp=0;
    switch (kind) {
    // Mapped from a 512-pixel canvas. Do not duplicate its first page.
    case 5: case 6: // Meteor
        if (sc!=0x43 || tm!=0x17 || ts) return;
        solid=1;width=128;break;
    case 9: case 10: case 11: case 12: // Katon, Suiton
        if (sc!=0x43 || !sub_add) return;
        width=256;break;
    case 13: case 14: // Phantom
        if (sc!=0x43 || tm!=0x17 || ts!=2) return;
        solid=1;width=256;break;
    case 25: // Banish
        if (sc!=0x41 || !sub_add) return;
        width=128;break;
    case 33: case 34: case 49: case 50: // Blade and Death
        if (sc!=0x43 || !main_add) return;
        width=kind<49?80:160;break;
    case 54: case 55: case 70: case 71: // Gale
    case 75: case 76: // Firewall
        if (sc!=0x43 || !main_add) return;
        width=256;break;
    case 61: case 62: case 68: case 69: // Fireball and Thunder, either team
        if (sc!=0x41 || !main_add) return; // $49 is handled by desk_spell_line
        width=kind>=68?80:48;break;
    case 72: case 73: // Stun
        if (sc!=0x43 || tm!=0x17 || ts!=2 || cgadsub!=0x43) return;
        width=88;solid=1;break;
    // A single 256-pixel page can be an animated repeating field, a
    // single translated object or an atlas. Only repeat the first group.
    case 19: case 20: case 21: case 31: case 32:
    case 40: case 45: case 46: case 47:
        if (!main_add || sc!=0x40) return;
        pattern=1;break;
    case 1: case 79: case 80: // Sun, Nova. The glow has only one core.
        if (sc!=0x40 || !main_add) return;
        clamp=1;break;
    case 48:
        if (main_add) desk_strength(line,sc);
        return;
    case 16: // Moon. Continue each ray from the same angle, once.
        if (sc!=0x42 || !main_add) return;
        ray=1;fade=1;break;
    case 17: // Local Charm, as opposed to the full-screen texture.
        if (sc!=0x40 || !main_add) return;
        reach=32;fade=1;break;
    case 18: // Tornado selects a single column of a multi-column atlas.
        if ((sc!=0x42 && sc!=0x43) || !main_add) return;
        reach=24;break;
    case 27: case 28: // Ikazuchi
        if ((sc!=0x40 && sc!=0x44 && sc!=0x48) || tm!=0x17 || ts!=0x11 || cgadsub!=0x22) return;
        reach=24;break;
    case 37: // Pumpkin
        if (sc!=0x42 || tm!=0x17 || ts) return;
        solid=1;width=64;break;
    case 57: case 58: // Cold
        if ((sc!=0x40 && sc!=0x44 && sc!=0x48) || !main_add) return;
        reach=32;break;
    case 59: // Kiss. Each heart in this row is a different frame.
        if (!main_add || sc!=0x40) return;
        reach=8;break;
    case 7: case 8: case 35: case 36: case 51: case 63: case 64:
    case 90: case 91: // Complete an intersecting fragment only.
        if (!main_add || (sc&1)) return;
        reach=16;break;
    default:return;
    }
    int h=(int16_t)bghofs[1],m=(mosaic&2)?(mosaic>>4)+1:1;
    int v=(line-(line-1)%m+bgvofs[1])&511;
    for (int side=0;side<2;side++) {
        int edge=side?255:0;
        if ((tmw&2) && win[1][edge]) continue;
        if (sub_add && (((tsw&2)&&win[1][edge]) || ((cgwsel&0x30)==0x20&&win[5][edge]))) continue;
        // The game clips slanted windows to 0..255. Record which
        // rows meet each edge before continuing the boundary at 2:1.
        int slope=(kind>=9&&kind<=12) || (kind>=19&&kind<=21) ||
                  kind==31 || kind==32 || kind==40 || kind==16;
        both[side].slope=slope;
        int piece=!width&&!pattern&&!clamp&&!ray;
        // A tiny window can expose one of several stored poses. Stop
        // at its first transparent gap, and don't start another copy.
        if (piece && !lopq[1][edge]) continue;
        DeskWing *out=&both[side];
        int limit=reach;
        // Single shots use signed positions through their complete
        // exit. Looping storms deliberately scroll between pages.
        int shot=kind==5 || kind==6 || (kind>=9 && kind<=14) || kind==33 || kind==34 ||
                 kind==49 || kind==50 || kind==72 || kind==73;
        if (width && (sc&1) && !shot) {
            int origin=side?((-h)&511):(((-h)&511)-512);
            int len=side?origin+width-256:-origin;
            if (len<limit) limit=len;
            if (limit<=0 || (side?origin>=384:origin+width<=-128)) continue;
            if (side && origin>=256 && origin+width>512) continue;
        }
        for (int d=0;d<limit;d++) {
            int x=side?256+d:-1-d;
            int u=h+x-((x%m+m)%m), y=v;
            if (shot && (unsigned)(u-(kind==72?512:0))>=(unsigned)width) continue;
            if (width && (u&((sc&1)?511:255))>=width) continue;
            if (clamp) {
                if (u<0) u=255;
                if (u>255) u=255;
            }
            if (ray) {
                u=side?255:0;
                int den=128+d;
                y=112+((v-112)*128+(v<112?-den/2:den/2))/den;
            }
            unsigned c=wing_pixel(u,y);
            if (piece && !(c&32767)) break;
            if (!c) continue;
            if (!solid) c&=32767;
            else if ((c&FX_HIGH) || (tmw&1 && win[0][edge])) c&=65535;
            else {
                // A low-priority tile behind the tabletop is visible
                // only via the subscreen. Honor the shadow window.
                if (!(ts&2) || !(cgadsub&1) || ((tsw&2)&&win[1][edge]) ||
                    ((cgwsel&0x30)==0x20 && win[5][edge])) continue;
                c=(c&32767)|((cgadsub&64)?FX_HALF:0)|((cgadsub&128)?FX_SUB:0);
            }
            if (fade) c=wing_dim(c,reach-d,reach);
            if (!c) continue;
            while(out->count<d)out->ink[out->count++]=0;
            out->ink[out->count++]=c;
        }
    }
}
static void desk_effect_finish(void) {
    for (int y=0;y<224;y++) for (int side=0;side<2;side++) {
        DeskWing *r=&wing[y][side];
        int limit=r->count;
        if (limit && r->slope) {
            for (int step=1;step*2<=limit;step++) {
                if ((y-step>=0 && !wing[y-step][side].slope) ||
                    (y+step<224 && !wing[y+step][side].slope)) {
                    limit=step*2-1;
                    break;
                }
            }
        }
        for(int i=0;i<limit;i++){
            unsigned c=r->ink[i];
            if (!c) continue;
            uint32_t *p=&wide_pixels[y][side?i:255-i];
            if (c&(FX_HALF|FX_SUB)) {
                unsigned rgb=0;
                for (int j=0;j<3;j++) {
                    int shift=16-j*8;
                    int a=(*p>>(shift+3))&31, b=(c>>(5*j))&31;
                    int v=c&FX_SUB?a-b:a+b;
                    if (c&FX_HALF) v/=2;
                    if (v<0) v=0;
                    if (v>31) v=31;
                    rgb|=(unsigned)v<<shift;
                }
                *p=0xff000000u|(rgb<<3)|((rgb>>2)&0x070707);
            } else if(c&FX_SOLID) {
                unsigned rgb=((c&31)<<16)|(((c>>5)&31)<<8)|((c>>10)&31);
                *p=0xff000000u|(rgb<<3)|((rgb>>2)&0x070707);
            } else desk_add(p,c);
        }
    }
}
