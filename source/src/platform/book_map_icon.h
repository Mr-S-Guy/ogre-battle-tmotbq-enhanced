// Read-only illustrations for the field manual. Include after field_manual.h.
// No framebuffer or save-state dependency, even on the title screen.
#pragma once
#include "res/lzblock.h"

enum { BOOK_MAP_TOWN, BOOK_MAP_FRIENDLY, BOOK_MAP_TEMPLE, BOOK_MAP_FLAG, BOOK_MAP_SWORD };

static int book_map_icon(GuideCanvas *c,int id,int x,int y,int box) {
    if(!g_rom || g_rom_size<0x56200 || (unsigned)id>BOOK_MAP_SWORD || box<16)return 0;
    const int obj=id>=BOOK_MAP_FLAG;
    // Decode on first use. Scrolling only touches the selected tiles.
    static struct {const uint8_t *rom; uint8_t px[16][16];} cache[BOOK_MAP_SWORD+1];
    uint8_t (*pixels)[16]=cache[id].px;
    if(cache[id].rom!=g_rom) {
        if(!obj) {
            // Stage 0 Mode 7 pool. The two town colours share the same lower
            // wall. The temple uses its own tiles. See GRAPHICS.md, section 3.9.
            static const unsigned short pieces[][4]={
                {390,391,392,393},{388,389,392,393},{440,441,442,443}
            };
            if(g_rom_size<0x1022d5+4)return 0;
            size_t len=0;
            char err[128];
            LzRef ref={.master=-1,.audio=-1,.offset=0x1022d5};
            uint8_t *pool=lzblock_load(g_rom,g_rom_size,ref,NULL,&len,NULL,err,sizeof err);
            if(!pool || len!=768*64){free(pool);return 0;}
            for(int v=0;v<16;v++)for(int u=0;u<16;u++) {
                int tile=pieces[id][2*(v/8)+u/8];
                pixels[v][u]=pool[64*tile+8*(v%8)+u%8];
            }
            free(pool);
        } else {
            // The map's 4bpp object tiles and OBJ palette 5.
            int base=id==BOOK_MAP_FLAG?0x55500:0x55000;
            for(int v=0;v<16;v++)for(int u=0;u<16;u++) {
                unsigned off=base+512*(v/8)+32*(u/8)+2*(v%8);
                int index=0;
                for(int p=0;p<4;p++)
                    index|=((book_byte(off+(p/2)*16+p%2)>>(7-u%8))&1)<<p;
                pixels[v][u]=(unsigned char)index;
            }
        }
        cache[id].rom=g_rom;
    }
    int scale=box/16;
    x+=(box-16*scale)/2;
    y+=(box-16*scale)/2;
    for(int v=0;v<16;v++)for(int u=0;u<16;u++) {
        int index=pixels[v][u];
        if(obj && !index)continue;
        int color=book_word(obj?0x20e78+2*(index-1):0x56000+2*index);
        unsigned rgb=((color&31)<<16)|(((color>>5)&31)<<8)|((color>>10)&31);
        gd_rect(c,x+u*scale,y+v*scale,scale,scale,0xff000000u|(rgb<<3)|((rgb>>2)&0x070707));
    }
    return 1;
}
