// The prologue scrolls 22 cards across a 512-pixel tile ring. Only five
// faces fit in live VRAM. A slot is repainted while the previous card is
// still visible in a wide view. Read the side faces from installed data
// and keep the game's frame tiles, scroll register and color math.
#pragma once
#include "res/lzblock.h"
static struct {
    int ready;
    uint8_t ink[96][48];
    uint16_t color[16];
} story_face[22];

static int story_load_face(int n){
    if(story_face[n].ready)return story_face[n].ready>0;
    story_face[n].ready=-1;
    if(!g_rom || g_rom_size<0x5aa63+30*22)return 0;
    // The last two master-table entries occur in reverse scroll order.
    int card=n<20?n:41-n;
    char error[96];size_t size=0;
    LzRef ref={.master=50+card,.audio=-1};
    uint8_t *tiles=lzblock_load(g_rom,g_rom_size,ref,NULL,&size,NULL,error,sizeof error);
    if(!tiles || size!=84*32){free(tiles);return 0;}
    const uint8_t *p=g_rom+0x5aa63+30*card;
    for(int i=1;i<=15;++i,p+=2)story_face[n].color[i]=(p[0]|(p[1]<<8))&0x7fff;
    for(int y=0;y<96;y++)for(int x=0;x<48;x++){
        // Six columns, packed in pairs of tile rows on a 16-tile sheet.
        int k=(y/16)*6+x/8;
        int tile=(k/16)*32+(k%16)+((y&8)?16:0);
        const uint8_t *s=tiles+tile*32+2*(y&7);
        int shift=7-(x&7);
        story_face[n].ink[y][x]=((s[0]>>shift)&1)|(((s[1]>>shift)&1)<<1)|
              (((s[16]>>shift)&1)<<2)|(((s[17]>>shift)&1)<<3);
    }
    free(tiles);
    story_face[n].ready=1;return 1;
}

static int story_ink(int n,int x,int y) {
    if(x>=8 && x<56 && y>=16 && y<112)return story_face[n].ink[y-16][x-8];
    int side=x<8 || x>=56;
    int tile=(y<8 || y>=120)?(side?1:3):(side?2:4);
    int fx=x&7,fy=y&7;
    if(x>=56)fx=7-fx;
    if(y<8 || (y<16 && !side))fy=7-fy;
    return decode_px(0x2000+16*tile,4,fx,fy);
}

static void extend_cards(int line) {
    memset(lopq[0],0,256);
    int y=line-48;
    if((unsigned)y>=128 || !((tm|ts)&1))return;
    int scroll=bghofs[0];
    for(int n=0;n<22;n++){
        int x=256+n*72-scroll;
        if(x+64<=-128 || x>=384 || (x>=0 && x<=192))continue;
        if(!story_load_face(n))continue;
        for(int u=0;u<64;u++){
            int sx=x+u;
            if((unsigned)sx<256 || sx< -128 || sx>=384)continue;
            int index=story_ink(n,u,y);
            if(!index)continue;
            int d=sx&255;
            lopq[0][d]=1;
            lpri[0][d]=1;
            // The shared frame always uses live palette 2, even
            // after that slot is recycled for a later illustration.
            int face=u>=8 && u<56 && y>=16 && y<112;
            lcol[0][d]=face?story_face[n].color[index]:cgram[32+index];
        }
    }
}
