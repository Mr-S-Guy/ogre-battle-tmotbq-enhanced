// HD13. Included by ppu.c. The world map has one 256-pixel-wide
// picture behind a fixed window. Unroll the paper in display space.
// Keep game OAM, the map's logical scroll and all menu positions intact.
#pragma once

static int parchment_layout(void) {
    return (ram8(0xca)==4 || ram8(0xca)==0x0c) && bgmode==9 && obsel==2 &&
           bgsc[0]==0x70 && bgsc[1]==0x74 && bgsc[2]==0x7a &&
           bgnba[0]==0 && bgnba[1]==0x66;
}

static int paper_wide;
static uint8_t paper_obj[544];
static void paper_pos(int i, int x, int big) {
    int s=2*(i&3);
    uint8_t *p=paper_obj+512+(i>>2);
    paper_obj[4*i]=(uint8_t)x;
    *p=(*p & ~(3<<s)) | ((((uint16_t)x>>8 & 1) | (big<<1))<<s);
}

// The game deliberately suspends animation outside the old window.
// Animate those flags and balloons from their own timing tables. Hidden
// stages have neither a frame nor the animation bit and stay hidden.
static int paper_frame(int obj) {
    int f=ram8(0x410+obj);
    if (!(ram8(0x350+obj)&0x80) || (ram8(0x320+obj) && f)) return f;
    int kind=ram8(0x650+obj);
    if (kind>2 || g_rom_size<0x60000) return f;
    const uint8_t *table=g_rom+0x5ed1d+2*kind;
    unsigned offset=table[0] | table[1]<<8;
    int count=kind ? 12 : 24;
    if (offset<0x8000 || offset>0x10000-3*count) return f;
    const uint8_t *seq=g_rom+0x50000+offset;
    unsigned duration=0;
    for (int n=0;n<count;n++) duration+=seq[n*3+1];
    if (!duration) return f;
    unsigned tick=(g_frame_count+(obj-3)*6u)%duration;
    for (int n=0;n<count;n++) {
        if (tick<seq[n*3+1]) return seq[n*3];
        tick-=seq[n*3+1];
    }
    return f;
}

// The frame table lives in bank 01, whose upper half maps to the
// same LoROM file offset. Read the installed image directly so that
// rendering never advances the emulated CPU or changes its bus latch.
static int paper_marker(int i, int obj) {
    if (!g_rom || g_rom_size<0x10000) return i;
    int f=paper_frame(obj);
    if (!((f>=2 && f<=10) || (f>=45 && f<=48))) return i;
    const uint8_t *table=g_rom+0xd149+2*f;
    unsigned address=table[0] | table[1]<<8;
    if (address<0x8000 || address>0x10000-21) return i;
    const uint8_t *a=g_rom+address;
    int x=ram8(0x440+2*obj), y=ram8(0x4a1+2*obj)+ram8(0x5c0+obj);
    if (!a[0]) { x+=(int8_t)a[1]; y+=(int8_t)a[2]; a+=3; }
    // Each marker uses two pieces, or four for a selectable sky island.
    int pieces=f>=45?4:2;
    if (i>128-pieces) return i;
    for (int n=0;n<pieces;n++)
        if ((a[n*5]&0xbf)!=(n==pieces-1 ? 0x09 : 0x89)) return i;
    // Bit 6 toggles the size for the rest of the list (01:81D4).
    int big=(ram8(0x3b0+obj)>>1)&1;
    for (int n=0;n<pieces;n++,i++) {
        uint16_t tile=(a[1] | a[2]<<8)+ram8(0x3e0+obj)+(ram8(0x380+obj)<<8);
        if (a[0]&0x40) big^=1;
        paper_pos(i,x,big);
        paper_obj[4*i+1]=y;
        paper_obj[4*i+2]=(uint8_t)tile;
        paper_obj[4*i+3]=tile>>8;
        if (n+1<pieces) { x+=(int8_t)a[3]; y+=(int8_t)a[4]; a+=5; }
    }
    return i;
}

static void paper_sprites(void) {
    memcpy(paper_obj,oam,sizeof paper_obj);
    int count=0, rolls=0;
    for (int i=0;i<128;i++) {
        const uint8_t *p=oam+i*4;
        if (p[1]>=224) continue;
        int x=p[0], attr=p[3];
        if ((attr==0x3e && (x==18 || x==34)) ||
            (attr==0x7e && (x==209 || x==225))) {
            paper_pos(i, x+(x<128?-48:48),1);
            ++rolls;
        } else if (!i && attr==0x32 && p[2]==0x6e) {
            paper_pos(i,x+(int16_t)ram16(0x80),1);
        } else if (rolls==48 && (attr==0x30 || attr==0x20 || attr==0x3e) && p[2]<0x20) {
            // Replace the native marker set. The frame, place name and
            // menu graphics are independent of the camera.
            paper_obj[4*i+1]=240;
            continue;
        }
        count=i+1;
    }
    if (rolls!=48) return;
    for (int i=3;i<=32;i++) count=paper_marker(count,i);
    for (int i=0;i<PLACE_MAX;i++)
        if (g_place[i].enabled) count=paper_marker(count,34+i);
}
