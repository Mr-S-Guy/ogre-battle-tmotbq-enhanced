// A frozen map can change width without a simulation tick. Retain only
// its scanline registers. OAM, tile graphics and the palette are still
// available at the start of vblank. No second render during normal play.
#pragma once
typedef struct {
    uint8_t inidisp, obsel, bgmode, mosaic, bgsc[4], bgnba[2], m7sel;
    uint8_t w12sel, w34sel, wobjsel, wh[4], wbglog, wobjlog, tm, ts, tmw, tsw;
    uint8_t cgwsel, cgadsub, setini, coldata_r, coldata_g, coldata_b, oam_prio;
    uint16_t oamaddr, bghofs[4], bgvofs[4], mosaic_start_line;
    int16_t m7a, m7b, m7c, m7d, m7x, m7y, m7hofs, m7vofs;
    uint8_t range_over, time_over;
    uint16_t backdrop;
} MapRow;
static MapRow map_rows[224];
static int map_lines, map_repainted, view_ready;
static uint32_t frozen_center[224*256];

static void map_registers(MapRow *r,int capture) {
#define ROW(v) do { if (capture) memcpy(&r->v,&v,sizeof v); else memcpy(&v,&r->v,sizeof v); } while (0)
    ROW(inidisp); ROW(obsel); ROW(bgmode); ROW(mosaic); ROW(bgsc); ROW(bgnba); ROW(m7sel);
    ROW(w12sel); ROW(w34sel); ROW(wobjsel); ROW(wh); ROW(wbglog); ROW(wobjlog);
    ROW(tm); ROW(ts); ROW(tmw); ROW(tsw); ROW(cgwsel); ROW(cgadsub); ROW(setini);
    ROW(coldata_r); ROW(coldata_g); ROW(coldata_b); ROW(oam_prio); ROW(oamaddr);
    ROW(bghofs); ROW(bgvofs); ROW(mosaic_start_line); ROW(m7a); ROW(m7b); ROW(m7c);
    ROW(m7d); ROW(m7x); ROW(m7y); ROW(m7hofs); ROW(m7vofs); ROW(range_over); ROW(time_over);
    // HDMA changes the sky gradient on each field scanline.
    if (capture) r->backdrop=cgram[0]; else cgram[0]=r->backdrop;
#undef ROW
}

static void map_capture_line(int line) {
    if (line==1) {
        map_repainted=0;
        map_lines=-1;
        if (wide_capture && !g_ppu_skip_render && (parchment_layout() ||
            ((bgmode&7)==7 && (stage_objects(oam) || stage_objects(g_wram+0x100)))))
            map_lines=0;
    }
    if (map_lines==line-1 && (unsigned)(line-1)<224)
        map_registers(&map_rows[map_lines++],1);
}

static void draw_line(int line,int repaint);
void wide_repaint_map(void) {
    if (map_lines!=224 || g_ppu_skip_render) return;
    MapRow live;
    map_registers(&live,1);
    for (int i=0;i<224;i++) {
        map_registers(&map_rows[i],0);
        draw_line(i+1,1);
    }
    map_registers(&live,0);
    map_repainted=1;
}

// The saved emulated picture must not change when a view is resized.
const uint32_t *wide_center(void) { return map_repainted ? frozen_center : g_framebuf; }

// A save contains the native center but not the sides or the current
// text overlay. Store only display data in a separate disposable cache.
// The map needs scanline data in place of pixels because the HUD moves
// with the viewport. No CPU, order, clock or audio routine runs here.
typedef struct { int32_t map,world,cells; } Preview;
int wide_pack_view(void *dst) {
    if (!view_ready) return 0;
    uint8_t *p=dst;
    _Static_assert(sizeof(Preview)+sizeof wide_pixels+sizeof hd_cells<WIDE_PREVIEW_LIMIT,"preview size");
    _Static_assert(sizeof(Preview)+sizeof map_rows+sizeof paper_obj<WIDE_PREVIEW_LIMIT,"map preview size");
    Preview h={map_lines==224,!!ui_world_active,hd_ncells};
    memcpy(p,&h,sizeof h);
    p+=sizeof h;
    if (h.map) {
        memcpy(p,map_rows,sizeof map_rows);
        p+=sizeof map_rows;
        if (h.world) {memcpy(p,paper_obj,sizeof paper_obj);p+=sizeof paper_obj;}
    } else {
        memcpy(p,wide_pixels,sizeof wide_pixels);
        p+=sizeof wide_pixels;
        memcpy(p,hd_cells,h.cells*sizeof *hd_cells);
        p+=h.cells*sizeof *hd_cells;
    }
    return (int)(p-(uint8_t *)dst);
}

int wide_restore_view(const void *src,int size) {
    const uint8_t *p=src;
    // Never reuse pixels, markers or glyphs from the outgoing screen.
    map_lines=-1;
    view_ready=0;
    hd_ncells=wide_rows=wide_stage_hud=desk_rows=map_repainted=0;
    order_flag=(OrderFlag){.slot=-1};
    memset(wide_pixels,0,sizeof wide_pixels);
    memset(m7l_on,0,sizeof m7l_on);
    if (!src || size<(int)sizeof(Preview) || size>WIDE_PREVIEW_LIMIT) return 0;
    Preview h;
    memcpy(&h,p,sizeof h);
    p+=sizeof h;
    if ((unsigned)h.map>1 || (unsigned)h.world>1 || (unsigned)h.cells>HD_MAX_CELLS) return 0;
    if (h.map) {
        if (size!=sizeof h+sizeof map_rows+(h.world?sizeof paper_obj:0)) return 0;
        memcpy(map_rows,p,sizeof map_rows);
        if (h.world) memcpy(paper_obj,p+sizeof map_rows,sizeof paper_obj);
        map_lines=224;
        ui_world_active=h.world;
        wide_repaint_map();
    } else {
        if (size!=sizeof h+sizeof wide_pixels+h.cells*sizeof *hd_cells) return 0;
        const HdCell *cells=(const HdCell *)(p+sizeof wide_pixels);
        for (int i=0;i<h.cells;i++) for (int k=0;k<64;k++)
            if (cells[i].px[k]>=16) return 0;
        memcpy(wide_pixels,p,sizeof wide_pixels);
        memcpy(hd_cells,cells,h.cells*sizeof *hd_cells);
        hd_ncells=h.cells;
    }
    view_ready=1;
    return 1;
}
