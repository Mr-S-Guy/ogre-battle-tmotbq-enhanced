// Widescreen margins for the two cloud panoramas. No drawing through the
// center frame. Samples come from BG2 before objects or text are composed.
#pragma once
#include "prologue_cards.h"

// Three native lighting palettes share the same masonry, brick and roof
// entries in CGRAM bank 6. Draw a row of varied, overlapping pitched roofs.
// Coordinates are continuous across both margins and always face the same
// light as the original street. Rows below a roof belong to its own facade.
typedef struct { int16_t x; uint8_t y,w,rise,gable,brick,chimney; } TownHouse;

static int town_material(int x,int y) {
    static const TownHouse houses[]={
        // Back street, then foreground, from left to right.
        {-155,166,39,9,7,0,6}, {-121,158,23,10,6,1,15},
        {-101,162,29,7,5,0,9}, {-77,155,27,11,7,0,16},
        {-54,161,23,7,5,1,6}, {-36,159,20,9,5,0,12},
        {-146,172,30,9,6,0,0}, {-122,176,36,10,7,1,19},
        {-91,168,27,10,6,0,12}, {-70,175,26,7,5,0,0},
        {-48,171,32,11,7,1,13}, {-22,181,24,9,5,0,0},
        {278,161,27,8,5,0,13}, {300,157,29,11,6,1,7},
        {326,162,29,8,5,0,18}, {351,154,33,12,7,0,12},
        {378,162,25,7,5,1,15}, {268,180,30,9,6,0,0},
        {292,170,31,11,7,0,18}, {316,176,26,9,6,1,10},
        {338,166,25,10,6,0,13}, {358,172,29,12,7,1,8}
    };
    for(int i=(int)(sizeof houses/sizeof *houses)-1;i>=0;i--){
        const TownHouse *b=houses+i;
        int u=x-b->x,v=y-b->y,w=b->w,h=b->rise,g=b->gable;
        if(u<0 || u>=w || v< -5)continue;
        int k=u-b->chimney;
        if(b->chimney && k>=0 && k<4 && v<4){
            if(v==-5)return k==0?12:4;
            if(v==-4)return k==0?8:2;
            return k==0?11:k==3?2:(v+k)&1?5:4;
        }
        int e=(v*g+h/2)/h;
        if(v<0 || u<g-e || (v<h && u>=w-g+e))continue;
        int grain=(x*17+y*43+(x&7)*y)&15;
        int stone=(u<2*g && (i%3==1 || i==7))?9:12;
        if(v< h) {
            if(u==g-e)return stone;
            if(u<g+e)return u==g-e+1?stone:u==g+e-1?7:grain<3?9:stone;
            if(!v)return b->brick?10:7;
            if(u==g+e)return 2;
            if(b->brick)return v==h-1?2:grain<2?8:grain<6?5:4;
            return v==h-1?1:grain<2?7:grain<6?6:3;
        }
        if(v==h)return u<g*2?9:2;
        if(v==h+1)return u<g*2?12:6;
        int side=u<2*g;
        int col=side?u:u-2*g,span=side?2*g:w-2*g;
        int dx=(col+5)%(5+i%3),dy=(v-h-2)%10;
        if(!col || col==span-1)return side?9:3;
        if(!dy)return side?9:6;
        if(col>=2 && col<span-2 && dx<=2 && dy>=2 && dy<=7){
            if(dx==2 || dy==7)return side?9:6;
            return dy==2?3:2;
        }
        return side?(grain<2?9:stone):(grain<3?6:i%3==2?6:7);
    }
    return 0;
}

// The native street was assembled with adjacent tiles $249 and $24a
// straddling x=255/0. Let those runs meet before adding new buildings.
// The sunset version reverses the original town, including the shading.
static void extend_town(int y) {
    int flip=(bgvofs[1]&256)==0;
    for(int i=0;i<256;++i){
        int x=i>=128?i-256:i+256;
        if(flip)x=255-x;
        if(x>=-12 && x<268)continue;
        int material=town_material(x,y);
        if(!material && y>=159 && (x< -30 || x>=290)) {
            int hill=160+(((unsigned)(x*3)>>4)&3);
            material=y<=hill?15:y<hill+3?3:y<hill+5?6:3;
        }
        if(material){
            lcol[1][i]=cgram[96+material];
            lopq[1][i]=1;lpri[1][i]=0;
        }
    }
}

static uint16_t panorama_mix(uint16_t a,uint16_t b,int k){
    int lo=((a&0x7c1f)*(16-k)+(b&0x7c1f)*k+0x2008)>>4;
    int mid=((a&0x3e0)*(16-k)+(b&0x3e0)*k+0x100)>>4;
    return (lo&0x7c1f)|(mid&0x3e0);
}

// Continue the cloud banks in their original direction. The far ends of
// the native picture have different highlights. Ease the join over a
// short irregular band instead of reflecting entire clouds or water.
static void extend_clouds(int y) {
    uint16_t original[256];memcpy(original,lcol[1],sizeof original);
    for(int side=0;side<2;side++){
        uint16_t row[128];
        int dir=side?1:-1,edge=side?255:0;
        int length=6+abs((y+7*side)%18-9);
        int drift=abs((y+22*side)%56-28)/3;
        for(int d=0;d<128;d++){
            int x=side?d:255-d;
            int sample=side?x+45-drift:x-40-drift;
            uint16_t c=original[sample];
            if(d<length) {
                int near=edge-dir*((d*4+2)/5);
                c=panorama_mix(original[near],c,(d*16+length/2)/length);
            }
            row[d]=c;
        }
        for(int d=0;d<128;d++)lcol[1][side?d:255-d]=row[d];
    }
}

static void panorama_line(int line,const PEnt *pl,int pn,int story){
    int y=line-1;
    uint32_t *dest=wide_pixels[y];
    if(story)extend_cards(line);
    if((tm|ts)&2){
        if(story || y<159)extend_clouds(y);
        if(!story && y>=149 && y<=190)extend_town(y);
    }
    for(int x=0;x<256;x++)dest[x]=compose_pixel(pl,pn,x,story?3:2);
}
