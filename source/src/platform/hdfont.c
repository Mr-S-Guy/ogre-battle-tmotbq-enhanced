#include <stdlib.h>
#include <string.h>
#include "hdfont.h"
#include "core/hdtext.h"
#include "res/lz.h"

#define FONT_OFFSET 0x90000   // block 12:8000

int hdfont_init(const uint8_t *image, uint32_t size) {
    char err[128];
    size_t n;
    if (size <= FONT_OFFSET) return -1;
    uint8_t *font = lz_decompress(image + FONT_OFFSET, size - FONT_OFFSET, &n, NULL, err, sizeof err);
    if (!font) return -1;
    if (n < 4096) { free(font); return -1; }
    ppu_hd_set_font(font, hdfont_chars);
    free(font);
    g_hd_text = 1;
    return 0;
}

static uint32_t mix(uint32_t bg, uint32_t fg, int a) {   // a: 0..255 coverage of fg
    uint32_t r = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        int b = (bg >> sh) & 255, f = (fg >> sh) & 255;
        r |= (uint32_t)((b * (255 - a) + f * a + 127) / 255) << sh;
    }
    return 0xff000000u | r;
}

// Bilinear coverage of glyph g at (u, v) in atlas pixels, 8.8 fixed point.
static int coverage(const unsigned char *g, int u, int v) {
    int x0 = u >> 8, y0 = v >> 8, fx = u & 255, fy = v & 255;
    int x1 = x0 + 1 < HDFONT_CELL ? x0 + 1 : x0, y1 = y0 + 1 < HDFONT_CELL ? y0 + 1 : y0;
    int a = g[y0 * HDFONT_CELL + x0], b = g[y0 * HDFONT_CELL + x1];
    int c = g[y1 * HDFONT_CELL + x0], d = g[y1 * HDFONT_CELL + x1];
    return ((a * (256 - fx) + b * fx) * (256 - fy) + (c * (256 - fx) + d * fx) * fy) >> 16;
}

// HD audio fix, 2026-12-26. Cache final shaded glyphs by actual colour and
// scale. The atlas never changes. The renderer is called by one thread.
typedef struct {
    uint32_t bg, fg;
    int scale;
    uint32_t pixels[64*64];
} CachedGlyph;

static const uint32_t *get_glyph(int index, int scale, uint32_t bg, uint32_t fg) {
    static CachedGlyph entries[256*2];
    unsigned palette = (bg * 0x9e3779b9u) ^ (fg * 0x85ebca6bu);
    CachedGlyph *e = &entries[index * 2 + (palette >> 31)];
    if (e->scale != scale || e->bg != bg || e->fg != fg) {
        e->scale = scale; e->bg = bg; e->fg = fg;
        const unsigned char *g = hdfont_atlas[index];
        int cs = 8 * scale, pos[64];
        for (int i = 0; i < cs; i++) {
            int u = (2*i+1) * HDFONT_CELL * 128 / cs - 128;
            pos[i] = u < 0 ? 0 : u;
        }
        for (int y = 0; y < cs; y++)
            for (int x = 0; x < cs; x++)
                e->pixels[y*cs+x] = mix(bg, fg, coverage(g, pos[x], pos[y]));
    }
    return e->pixels;
}

void hdfont_render(const uint32_t *fb, int scale, uint32_t *out) {
    if (scale < 1 || scale > 8) return;
    int ow = 256 * scale;
    // Nearest neighbour: expand a source row once and copy the remaining
    // rows. No divides per destination pixel, including at 8x fullscreen.
    for (int y = 0; y < 224; y++) {
        uint32_t *line = out + y * scale * ow;
        for (int x = 0; x < 256; x++) {
            uint32_t pixel = fb[y*256+x];
            for (int k = 0; k < scale; k++) line[x*scale+k] = pixel;
        }
        for (int j = 1; j < scale; j++) memcpy(line+j*ow, line, ow*sizeof *line);
    }
    const HdCell *cells;
    int n = ppu_hd_cells(&cells);
    int cs = 8 * scale;
    for (int i = 0; i < n; i++) {
        const HdCell *c = &cells[i];
        const char *p = strchr(hdfont_chars, c->ch);
        if (!p || !*p || c->x + 8 > 256 || c->y + 8 > 224) continue;
        // the tile shows colour index bg (its corner) and ink (its highest index); every index has to be one
        // colour on screen, or something is drawn over the cell
        int bgi = c->px[0], ink = 0;
        for (int k = 0; k < 64; k++) if (c->px[k] > ink) ink = c->px[k];
        if (ink == bgi) continue;
        uint32_t col[16] = {0};
        int have[16] = {0}, ok = 1;
        for (int k = 0; k < 64 && ok; k++) {
            uint32_t v = fb[(c->y + k / 8) * 256 + c->x + k % 8];
            int i2 = c->px[k];
            if (!have[i2]) { have[i2] = 1; col[i2] = v; }
            else if (col[i2] != v) ok = 0;
        }
        if (!ok) continue;
        const uint32_t *glyph = get_glyph((int)(p-hdfont_chars), scale, col[bgi], col[ink]);
        for (int y = 0; y < cs; y++)
            memcpy(out + (c->y*scale+y)*ow + c->x*scale, glyph+y*cs, cs*sizeof *out);
    }
}
