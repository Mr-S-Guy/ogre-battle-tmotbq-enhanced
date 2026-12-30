#pragma once
// Only the combat desk uses these 8/16-pixel pieces. The original game
// parks inactive digits and other parts in the upper half of OBJ X. A
// blanket outer OBJ pass would turn them into stray numbers and flashes.
// Keep pieces crossing a seam and a matching, directly adjoining piece
// (e.g. the dragon's tail). The center and its sprite limits are untouched.
enum { DESK_REACH = 32 };
typedef struct { int x, y, size, tile, attr; } DeskObj;
static DeskObj desk_objs[128];
static int desk_nobjs;
static uint32_t desk_ink[224][2*DESK_REACH];

static void desk_obj_begin(void) {
    desk_nobjs=0;
    if (obsel!=3) return;
    int first=oam_prio ? (oamaddr>>2)&127 : 0;
    DeskObj near[128];
    int n=0;
    for (int k=0;k<128;k++) {
        int i=(first+k)&127;
        int hi=(oam[512+(i>>2)]>>((i&3)*2))&3;
        int x=oam[4*i]+((hi&1)<<8), y=oam[4*i+1];
        if (x>=384) x-=512;
        int s=obj_w[0][hi>>1];
        if ((x>0 && x+s<256) || x< -DESK_REACH || x+s>256+DESK_REACH || y>=224) continue;
        int tile=oam[4*i+2], a=oam[4*i+3];
        if (pointer_kind(i,tile,a,0)) continue;
        near[n++]=(DeskObj){x,y,s,tile,a};
    }
    for (int i=0;i<n;i++) {
        DeskObj p=near[i];
        int keep=p.x<256 && p.x+p.size>0;
        if (keep && p.x>=0 && p.x+p.size<=256) continue;
        for (int j=0;!keep && j<n;j++) {
            DeskObj q=near[j];
            if (q.x>=256 || q.x+q.size<=0 || ((p.attr^q.attr)&63)) continue;
            if (p.x+p.size!=q.x && q.x+q.size!=p.x) continue;
            keep=p.y<q.y+q.size && q.y<p.y+p.size;
        }
        if (keep) desk_objs[desk_nobjs++]=p;
    }
    if (desk_nobjs) memset(desk_ink,0,sizeof desk_ink);
}

// Called after the native image and desk samples have been consumed.
// Reuse the compositor's edge slots for windows, color math and fades.
// BG2 is added separately after the desk and its figures are assembled.
static void desk_obj_line(int line,const PEnt *pl,int pn) {
    if (line==1) desk_obj_begin();
    if (!((tm|ts)&16)) return;
    int y=line-1;
    for (int i=desk_nobjs-1;i>=0;i--) {
        DeskObj p=desk_objs[i];
        int dy=y-p.y;
        if ((unsigned)dy>=(unsigned)p.size) continue;
        int a=p.attr, edge=p.x<0 ? 0 : 255;
        if (a&128) dy=p.size-1-dy;
        int base=(a&1)?0x7000:0x6000;
        for (int k=0;k<p.size;k++) {
            int x=p.x+k;
            if ((unsigned)x<256) continue;
            int dx=(a&64)?p.size-1-k:k;
            int tile=((p.tile+(dy>>3)*16)&240)|((p.tile+(dx>>3))&15);
            int c=decode_px(base+tile*16,4,dx&7,dy&7);
            if (!c) continue;
            lcol[L_OBJ][edge]=cgram[128+((a>>1)&7)*16+c];
            lpri[L_OBJ][edge]=(a>>4)&3;
            lopq[L_OBJ][edge]=1;
            objpal_hi[edge]=(a&8)!=0;
            desk_ink[y][DESK_REACH+x-(x<0?0:256)]=compose_pixel(pl,pn,edge,16);
        }
    }
}

static void desk_obj_finish(void) {
    if (!desk_nobjs) return;
    for (int y=0;y<224;y++) for (int u=0;u<2*DESK_REACH;u++)
        if (desk_ink[y][u]) wide_pixels[y][(u-DESK_REACH)&255]=desk_ink[y][u];
}
