// Original equipment symbols for the Items guide. Include after field_manual.h.
#pragma once

// 02:8BD6 and 06:877E use the type to choose a one-tile string via
// 06:806B. The shop at 05:9C69 uses the same strings directly at 07:C5F6.
// Type 12 is a space. An item's name suffix is independent of this tile.
static const uint8_t *item_icon_tile(int id,int *kind) {
    if(!g_rom || g_rom_size<0x52000 || id<1 || id>200)return NULL;
    unsigned type=book_byte(0x3c518+id);
    if(type>=12)return NULL;
    unsigned tile=book_byte(0x3c5f6+2*type);
    if(tile<=0x20)return NULL;

    // Use the 4bpp map inventory tiles at 0A:8000. These symbols
    // use only planes 0/1. The 2bpp font has a different shield.
    if(kind)*kind=(int)type;
    return g_rom+0x50000+32*tile;
}
static const char *item_icon_kind(int id) {
    static const char *const labels[]={
        "Sword","Spear","Axe","Weapon","Bow","Charm","Ring","Bugle",
        "Armor","Headgear","Arm gear","Shield"
    };
    int type;
    return item_icon_tile(id,&type)?labels[type]:NULL;
}
static int item_paint_icon(GuideCanvas *c,int id,int center_x,int center_y,int box_size) {
    if(!c || box_size<8)return 0;
    const uint8_t *tile=item_icon_tile(id,NULL);
    if(!tile)return 0;

    // Use the two ink colors of the original font palette. Leave the
    // background (index 1) transparent to match the guide's selected row.
    uint32_t ink[2];
    for(int i=0;i<2;i++) {
        unsigned col=book_word(0x20c5a+2*i);
        unsigned rgb=((col&31)<<16)|(((col>>5)&31)<<8)|((col>>10)&31);
        ink[i]=0xff000000u|(rgb<<3)|((rgb>>2)&0x070707);
    }
    int scale=box_size/8,drawn=0;
    for(int v=0;v<8;v++)for(int u=0;u<8;u++) {
        int mask=0x80>>u;
        if(!(tile[2*v+1]&mask))continue;
        gd_rect(c,center_x+(u-4)*scale,center_y+(v-4)*scale,
                scale,scale,ink[!!(tile[2*v]&mask)]);
        drawn=1;
    }
    return drawn;
}
