// HD46. Continue only the surface beyond a land map. The game's empty
// tile normally exposes black-to-blue bands there. Map coordinates stay
// out of range for every order, hit test and camera check.
#pragma once
typedef struct {
    int w,h,sand,snow;
    uint8_t surface[256];
} TerrainEdge;
static TerrainEdge rim;

// Several banks reuse the same tile IDs for completely different art.
// Validate every texel before using a plain material as a repeatable fill.
static int terrain_plain(int tile,unsigned first,unsigned last) {
    for(int i=0;i<64;i++) {
        unsigned entry=vram[128*tile+2*i+1];
        if(entry<first || entry>last)return 0;
    }
    return tile;
}

static void terrain_begin(void) {
    rim.w=rim.h=0;
    if (!wide_capture || !ui_margin || g_ppu_skip_render || (bgmode&7)!=7 ||
        m7sel!=0xc0 || (setini&0x40) || (cgwsel&1)) return;
    // Normal play and the stage restored after a fight use different
    // screen registers. Reject the castle, title and other Mode 7 art.
    if (!(bgsc[0]==0x70 && bgsc[1]==0x74) &&
        !(bgsc[0]==0x58 && bgsc[1]==0x40)) return;
    unsigned w=ram16(0x14d3), h=ram16(0x14d5);
    if (!w || !h || w>128 || h>128 || ((w|h)&31)) return;
    // Floating islands have transparent margins inside the board too.
    // Their animated sky must be continuous through the edges.
    if (!vram[0] || !vram[2*(w-1)] || !vram[256*(h-1)] ||
        !vram[256*(h-1)+2*(w-1)]) return;
    if(!terrain_plain(1,40,49) || !terrain_plain(2,32,48) || !terrain_plain(3,9,11))return;
    rim.sand=terrain_plain(159,115,119);
    rim.snow=terrain_plain(160,136,137);
    if(!rim.snow)rim.snow=terrain_plain(192,136,137);
    rim.w=w*8; rim.h=h*8;
    memset(rim.surface,0,sizeof rim.surface);
}

// Coarse material of a boundary tile. Only use the game's plain repeating
// textures. Never project towns, roads, towers or decorative objects.
static int terrain_surface(int tile) {
    if (rim.surface[tile]) return rim.surface[tile];
    const uint8_t *data=vram+tile*128+1;
    int water=0,shallow=0,sand=0,snow=0;
    for(int p=0;p<64;p+=3) {
        unsigned c=data[p*2];
        water+=c>=32 && c<=49;
        shallow+=(c>=40 && c<=47) || c==49;
        sand+=c>=115 && c<=119;
        snow+=c>=128 && c<=138;
    }
    int t=3; // grass
    if(water>=10)t=shallow*2>=water?1:2;
    else if(sand>=8 && rim.sand)t=rim.sand;
    else if(snow>=8 && rim.snow)t=rim.snow;
    return rim.surface[tile]=t;
}

static inline int terrain_texture(int x,int y,int offset) {
    int tx=x<0?0:x>=rim.w?rim.w-1:x;
    int ty=y<0?0:y>=rim.h?rim.h-1:y;
    int tile=vram[(ty>>3)*256+((tx>>3)*2)];
    return cgram[vram[128*terrain_surface(tile)+offset]];
}

static inline int terrain_tint(int a,int b,int t) {
    // Five-bit channel interpolation with packed red and blue.
    return (((a&0x7c1f)*(32-t)+(b&0x7c1f)*t+0x4010)>>5&0x7c1f) |
           (((a&0x03e0)*(32-t)+(b&0x03e0)*t+0x200)>>5&0x03e0);
}

// A small, continuous bend on each bank keeps shoreline and river
// features from projecting into straight stripes at the edge. The two
// periods are measured in world coordinates, never animation frames.
static int terrain_bend(int along,int across,int depth) {
    int a=32-abs(((along+across*2)&127)-64);
    int b=16-abs(((along*3-across)&63)-32);
    return (a+b)*(depth<48?depth:48)/72;
}

static int terrain_beyond(int x,int y) {
    int dx=x<0?-x:x>=rim.w?x-rim.w+1:0;
    int dy=y<0?-y:y>=rim.h?y-rim.h+1:0;
    int d=dx+dy;
    int at=((y&7)*8+(x&7))*2+1;
    // Slots 32..47 cycle for waves. Use the stable base tone for
    // distance haze so water can move without flashing the horizon.
    int haze=terrain_tint(cgram[48],cgram[136],7);
    if(d>=96)return haze;
    int c;
    if(dx && dy) c=terrain_texture(x,y,at);
    else {
        int u=dx ? y+terrain_bend(y,x,d) : x+terrain_bend(x,y,d);
        int dither=((x^y)&1) ? 1 : -1;
        u+=dither+4;
        int p=dx?terrain_texture(x,u-8,at):terrain_texture(u-8,y,at);
        int q=dx?terrain_texture(x,u,at):terrain_texture(u,y,at);
        int t=(u&7)*4+2;
        int smooth=d<24?d:24;
        t=((t*smooth+((u&4)?32:0)*(24-smooth))/24);
        c=terrain_tint(p,q,t);
    }
    // Atmospheric falloff measured in map pixels. Taper to a distant
    // blue derived from the current palette, keeping the limit visible.
    int phase=(x&1)*2+(y&1);
    int mix=d<32 ? 4+(d+(phase&1))/2 : 20+((d-32)*3+4*phase)/16;
    return terrain_tint(c,haze,mix);
}
