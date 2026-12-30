#include <string.h>
#include "ui.h"
#include "../game/guide_page.h"
#include "../game/wram.h"

#define MAX_TARGETS 64

static UiTarget targets[MAX_TARGETS];
static int n_targets;
int ui_title_choices;
UiTick ui_tick;
void ui_begin_tick(int index,int batch) {
    if (!index) ++ui_tick.sample;
    ui_tick.fast=batch>1;
    ui_tick.extra=index!=0;
}

int ui_pan_x, ui_pan_y, ui_pan_wait;
// Advance only when the game's camera actually accepts a request. A small
// nudge starts with one step. Carry fractional travel between polls so
// a held stick has the requested speed, even below one step per poll.
static struct { int sign, fraction; } pan_phase[3];
int ui_pan_step(UiPanAxis axis,int full) {
    int v=axis==PAN_FIELD_Y ? ui_pan_y : ui_pan_x;
    int sign=(v>0)-(v<0);
    if (sign!=pan_phase[axis].sign) {
        pan_phase[axis].sign=sign;
        pan_phase[axis].fraction=UI_PAN_FULL-1;
    }
    int total=pan_phase[axis].fraction+full*sign*v;
    pan_phase[axis].fraction=total%UI_PAN_FULL;
    return sign*(total/UI_PAN_FULL);
}
int guide_live=GUIDE_WAIT, guide_opening;
static int guide_ticks;
void guide_note(int context) {
    int page=context&GUIDE_PAGE_MASK;
    guide_live=context;
    guide_ticks=(page==GUIDE_OPEN_BAR ? 2 : page==GUIDE_SKIP ? 3 : 12);
    // Switching off battlefield music suspends the Options poll for about
    // 35 ticks. Retain the panel's controls and normal clock through it.
    if (page==GUIDE_MAP_OPTION) guide_ticks=48;
    if (page!=GUIDE_WAIT)
        guide_opening=page==GUIDE_TITLE_NEW || page==GUIDE_TITLE_BOTH ||
                      page==GUIDE_SKIP || page==GUIDE_INTRO || page==GUIDE_SPLASH;
}

static int mouse_x = -1, mouse_y = -1;
static int click_pending, overview_owner;
// The overview input poll can be further apart than a normal key tap.
// Keep a single rising edge only for the input owner that saw the press.
static int zoom_down, zoom_page, zoom_life;
int ui_take_zoom_tap(int page) {
    int take=zoom_life && zoom_page==page;
    zoom_life=0;
    return take;
}
static int click_x, click_y;
static UiClick click_button;
// Unclaimed clicks expire after this many further frames. The slowest input loop, the unit picker (02:AEE1),
// reads once every 5 frames, so a shorter life drops clicks there.
#define CLICK_LIFETIME 4
static int click_age; // frames since the click
// Unclaimed wheel steps expire too, but later than clicks: a screen may be busy redrawing for
// several frames after each step (the number prompt reprints its text), and a quick flick of the
// wheel should still land.
#define WHEEL_LIFETIME 15
static int wheel_steps, wheel_age;
static int mouse_moved;
static unsigned motion_serial;
static int motion_age = 1 << 30;

void ui_mouse_move(int x, int y) {
    if (x != mouse_x || y != mouse_y) { mouse_moved = 1; motion_serial++; motion_age = 0; }
    mouse_x = x;
    mouse_y = y;
}

void ui_mouse_click(int x, int y, UiClick button) {
    // A newer click, especially Back, invalidates a command or wheel
    // step waiting for the native widget focus to change.
    if (ui_editor_active) ++ui_map_epoch;
    // Cancel should restore the previous menu's selection. Do not carry
    // the movement that led to a right click into the menu it reveals.
    // Later movement can still change the selection, even before a poll.
    if (button == UI_CLICK_RIGHT) mouse_moved = 0;
    click_pending = 1;
    int page=guide_live&GUIDE_PAGE_MASK;
    overview_owner=(page==GUIDE_PLAY || page==GUIDE_TARGET) &&
                   (guide_page(-1)&GUIDE_OVERVIEW) ? page+1 : 0;
    click_x = x;
    click_y = y;
    click_button = button;
    click_age = 0;
}

void ui_mouse_wheel(int steps) {
    if (ui_editor_active && steps) ++ui_map_epoch;
    wheel_steps += steps;
    wheel_age = 0;
}

// Allow short gaps in cursor polling while the game scrolls. Another
// UI owner overrides the timer immediately, including command menus.
int ui_margin, ui_target_x, ui_target_y, ui_target_on, ui_target_failed;
unsigned ui_map_epoch;
int ui_editor_active, ui_world_active;
static int menu_frames;
// The picker can take several frames to publish the next set of panels.
// Keep a short display-only copy so drawing one frame never makes the
// next one blink. Native hit testing still uses just the current poll.
static UiTarget side_panels[6];
static UiTarget editor_rects[MAX_TARGETS];
static int n_side, side_life, n_rects, editor_menu;
void ui_clear_editor_sides(void) {
    n_side=side_life=n_rects=editor_menu=0;
}
void ui_set_editor(int active) {
    if (ui_editor_active == active) return;
    ui_editor_active = active;
    ui_clear_editor_sides();
    if ((unsigned)click_x >= 256) click_pending = 0;
    ++ui_map_epoch;
}
void ui_add_editor_side(UiTarget panel) {
    if (n_side >= 6) return;
    side_panels[n_side++] = panel;
    side_life = 7;
    ui_add_target(panel.x, panel.y, panel.w, panel.h, panel.id);
}
const UiTarget *ui_editor_hit(int x, int y) {
    if (!ui_editor_active || !ui_margin || x < -ui_margin || x >= 256+ui_margin) return NULL;
    for (int i = 0; i < n_side; ++i) {
        UiTarget *t = &side_panels[i];
        if (x >= t->x && x < t->x+t->w && y >= t->y && y < t->y+t->h) return t;
    }
    return NULL;
}
static int map_frames, dialog_frames, viewing_destination;
int ui_native_pointer;
static int opening = 1, show_sword, region_frames;
static UiTarget pointer_region;
static UiPointer region_kind, menu_kind, visible_kind;
static unsigned native_kinds;
static int hand_checked;
static struct { int x,y; } hand_cells[MAX_TARGETS];
static int hand_count;
static int panel_x, panel_y, panel_rows, panel_pitch;
static struct { int16_t x,y; uint32_t under; UiPointer kind; } covered[2048];
static int covered_count;

void ui_pointer_frame(void) {
    ui_native_pointer=covered_count=panel_rows=hand_checked=0;
    native_kinds=0;
}

void ui_pointer_pixel(UiPointer kind, int x, int y, uint32_t under) {
    if ((unsigned)y>=224 || x < -ui_margin || x>=256+ui_margin) return;
    if (covered_count >= (int)(sizeof covered/sizeof *covered)) return;
    ui_native_pointer=1;
    native_kinds|=1u<<kind;
    covered[covered_count].kind=kind;
    covered[covered_count].x=x;
    covered[covered_count].y=y;
    covered[covered_count++].under=under;
}

// A shop or inventory list draws the finger into the panel's own tiles.
// Record the reserved marker cells before applying list calibration. On a
// redraw the game can still show the old row while the new one has focus.
void ui_list_hand_cell(int x, int y) {
    if (hand_count>=MAX_TARGETS || (unsigned)x>248 || (unsigned)y>216) return;
    menu_kind=UI_POINTER_LIST;
    hand_cells[hand_count].x=x;
    hand_cells[hand_count++].y=y;
}

// Lists can stay visible beneath a quantity prompt or tarot preview.
// The previous list selection must not masquerade as the live cursor.
void ui_list_panel(int x, int y, int rows, int pitch) {
    panel_x=x;
    panel_y=y;
    panel_rows=rows;
    panel_pitch=pitch;
}

void ui_find_list_hand(const uint32_t *frame) {
    // A panel can share a frame with a sprite from a different menu.
    // Inspect it independently, but only once when redisplaying a pause.
    if (hand_checked) return;
    hand_checked=1;
    int live=menu_frames && hand_count;
    for (int i=0;i<(live ? hand_count : panel_rows);i++) {
        int x=live ? hand_cells[i].x : panel_x;
        int y=live ? hand_cells[i].y : panel_y+panel_pitch*i;
        if ((unsigned)x>248 || (unsigned)y>216) continue;
        const uint32_t *cell=frame+y*256+x;
        uint32_t bg=cell[0], shape=2166136261u;
        // Palette-independent fingerprint of the 8x8 pointing hand.
        // Never clear a blank cell, an item, or an unrelated glyph.
        for (int r=0;r<8;r++)
            for (int c=0;c<8;c++)
                shape=(shape^(cell[r*256+c]!=bg))*16777619u;
        if (shape!=0xc4cab372u) continue;
        for (int r=0;r<8;r++)
            for (int c=0;c<8;c++)
                if (cell[r*256+c]!=bg)
                    ui_pointer_pixel(live?UI_POINTER_LIST:UI_POINTER_INACTIVE,x+c,y+r,bg);
        break;
    }
}

// World and tarot use direct position tests instead of ui_add_target.
// Refresh on input polls only, so an animation cannot inherit a live hit.
void ui_pointer_region(UiPointer kind, int x, int y, int w, int h) {
    opening=menu_frames=hand_count=0;
    pointer_region=(UiTarget){x,y,w,h,0};
    region_kind=kind;
    region_frames=4;
}

int ui_menu_sword(void) { return show_sword; }
UiPointer ui_visible_pointer(void) { return visible_kind; }

// Only change the presentation copy. Keep the active selector while
// concealing any underlying panel hand or cursor from a previous scene.
void ui_pointer_cover(uint32_t *center, uint32_t strips[][258]) {
    if (!show_sword && visible_kind==UI_POINTER_NONE) return;
    if (native_kinds==(1u<<visible_kind)) return;
    for (int i=0;i<covered_count;i++) {
        if (covered[i].kind==visible_kind) continue;
        int x=covered[i].x, y=covered[i].y;
        if (center && (unsigned)x<256) center[256*y+x]=covered[i].under;
        if (strips && (x<=0 || x>=255) && x>=-ui_margin && x<256+ui_margin)
            strips[y][x<=0 ? x+128 : x-126]=covered[i].under;
    }
}
int ui_dialog_active(void) { return dialog_frames > 0; }
int ui_destination_active(void) { return viewing_destination; }
void ui_change_margin(int n) {
    if (n==ui_margin) return;
    ui_margin=n;
    ui_clear_editor_sides();
    ui_pointer_leave();
    click_pending=0;
    ++ui_map_epoch;
    ui_target_on=0;
}
int ui_map_active(void) { return map_frames > 0; }
void ui_map_reset(void) {
    zoom_life=zoom_down=0;
    ui_pan_x=ui_pan_y=0;
    ui_pan_wait=0;
    memset(pan_phase,0,sizeof pan_phase);
    guide_opening=0;
    guide_note(GUIDE_WAIT);
    ui_title_choices=0;
    ui_set_editor(0);
    ui_world_active=0;
    menu_frames=region_frames=opening=show_sword=n_targets=hand_count=0;
    menu_kind=visible_kind=region_kind=UI_POINTER_NONE;
    ui_pointer_frame();
    viewing_destination=map_frames=dialog_frames=click_pending=wheel_steps=ui_target_on=ui_target_failed=0;
    ++ui_map_epoch;
}

void ui_pointer_leave(void) {
    if (viewing_destination) click_pending=0;
    if (ui_margin && mouse_y>=0) {
        ++ui_map_epoch;
        ui_target_on=click_pending=0;
    }
    mouse_x = mouse_y = -1;
    mouse_moved = 0;
    motion_age = 1 << 30;
}

// Switching devices must also drop any unclaimed mouse input between
// menu polls. Keep an already accepted command and the native selector.
void ui_pointer_cancel(void) {
    zoom_life=0;
    ui_pointer_leave();
    click_pending=wheel_steps=0;
}

void ui_end_frame(void) {
    int page=guide_live&GUIDE_PAGE_MASK;
    int held=(g_joy[0]&0x10)!=0;
    if (zoom_life && (page!=zoom_page || ram8(RAM_MAP_BUSY))) zoom_life=0;
    if (zoom_life) --zoom_life;
    if (held && !zoom_down && (page==GUIDE_PLAY || page==GUIDE_TARGET) &&
        !ram8(RAM_MAP_BUSY)) {
        zoom_page=page;
        zoom_life=12;
    }
    zoom_down=held;
    if ((!ui_pan_x && !ui_pan_y) || !ui_map_active() ||
        (ui_pan_x && (ui_pan_x>0 ? 1:-1)!=pan_phase[PAN_FIELD_X].sign) ||
        (ui_pan_y && (ui_pan_y>0 ? 1:-1)!=pan_phase[PAN_FIELD_Y].sign))
        ui_pan_wait=0;
    else if (!ui_tick.extra && ui_pan_wait) --ui_pan_wait;
    ui_tick.fast=ui_tick.extra=0;
    if (!ui_pan_x || !ui_map_active()) pan_phase[PAN_FIELD_X].sign=0;
    if (!ui_pan_y || !ui_map_active()) pan_phase[PAN_FIELD_Y].sign=0;
    if (!ui_pan_x || !ui_world_active || ui_margin) pan_phase[PAN_WORLD_X].sign=0;
    ui_pan_x=ui_pan_y=0;
    if (guide_ticks && !--guide_ticks) guide_live=GUIDE_WAIT;
    if (side_life && !--side_life) ui_clear_editor_sides();
    if (menu_frames>0 && --menu_frames==0) ui_title_choices=0;
    if (region_frames>0) --region_frames;
    if (dialog_frames > 0) --dialog_frames;
    if (map_frames > 0 && --map_frames==0) { ++ui_map_epoch; ui_target_on=0; }
    if (motion_age < (1 << 30)) motion_age++;
    // The flag screen polls every eight frames at normal speed, and
    // cannot leave until the camera arrives. The native overview skips
    // the cursor and can also go over four frames between input polls.
    // A click queued for overview must never select a field unit after zoom.
    if (click_pending && overview_owner &&
        ((guide_live&GUIDE_PAGE_MASK)+1!=overview_owner || !(guide_page(-1)&GUIDE_OVERVIEW)))
        click_pending=0;
    if (click_pending && !viewing_destination &&
        ++click_age > (overview_owner ? 12 : CLICK_LIFETIME) &&
        (guide_live&GUIDE_PAGE_MASK)!=GUIDE_MAP_OPTION) click_pending = 0;
    if (wheel_steps && ++wheel_age > WHEEL_LIFETIME) wheel_steps = 0;
}

const char *ui_owner="";
void ui_begin_targets(const char *owner) {
    // The last click during the music transition belongs to Options only.
    if (click_pending && click_age>CLICK_LIFETIME &&
        (guide_live&GUIDE_PAGE_MASK)==GUIDE_MAP_OPTION &&
        (!owner || strcmp(owner,"map options"))) click_pending=0;
    guide_note(GUIDE_WAIT);
    ui_title_choices=0;
    ui_clear_editor_sides();
    if (ui_editor_active && (unsigned)click_x >= 256 && click_button != UI_CLICK_RIGHT &&
        (!owner || strcmp(owner, "unit picker"))) click_pending = 0;
    menu_frames=dialog_frames=region_frames=hand_count=0;
    ui_owner=owner?owner:"";
    editor_menu=ui_editor_active && (!strcmp(ui_owner,"unit picker") || !strcmp(ui_owner,"widget menu"));
    menu_kind=UI_POINTER_NONE;
    if (!strcmp(ui_owner,"name entry")) menu_kind=UI_POINTER_NAME;
    else if (!strcmp(ui_owner,"battle commands")) menu_kind=UI_POINTER_BATTLE;
    else if (!strcmp(ui_owner,"widget menu") || !strcmp(ui_owner,"unit picker") ||
             !strcmp(ui_owner,"map options"))
        menu_kind=UI_POINTER_MENU;
    opening = !strcmp(ui_owner,"intro scene") || !strcmp(ui_owner,"story scroll") ||
              !strcmp(ui_owner,"splash text") || !strcmp(ui_owner,"copyright text");
    int destination = !strcmp(ui_owner, "map: view destination");
    if (viewing_destination && !destination) click_pending = 0;
    viewing_destination = destination;
    n_targets = 0;
    int is_map=owner && !strcmp(owner,"map cursor");
    if (!is_map && map_frames) {
        ++ui_map_epoch;
        ui_target_on=0;
        if ((unsigned)click_x>=256) click_pending=0;
    }
    map_frames=is_map?12:0;

}

// Prompts poll at different rates. A different input owner takes over
// immediately. Bound the lifetime on screens without an explicit exit.
void ui_begin_dialog(const char *owner) {
    ui_begin_targets(owner);
    dialog_frames = 16;
}

void ui_add_target(int x, int y, int w, int h, int id) {
    // A picker can wait five frames between polls. The highlight is
    // cleared on presentation, so track cursor lifetime independently.
    menu_frames=8;
    UiTarget rect={x,y,w,h,id};
    if (n_targets < MAX_TARGETS) targets[n_targets++]=rect;
    if (editor_menu && n_rects<MAX_TARGETS) {
        editor_rects[n_rects++]=rect;
        side_life=7;
    }
}

static int rect_at(const UiTarget *list,int count,int x,int y) {
    for (int i = 0; i < count; i++) {
        const UiTarget *t = &list[i];
        if (x >= t->x && x < t->x + t->w && y >= t->y && y < t->y + t->h) return i;
    }
    return -1;
}

static int target_at(int x,int y) {
    return rect_at(targets,n_targets,x,y);
}

// Consume transient input targets once. Only the editor paint pass may
// use the last panel geometry between polls. Side cards get one SDL
// outline across the seam, with no partial highlight in the center.
static const UiTarget *hover_rect(void) {
    const UiTarget *list=targets;
    int count=n_targets;
    n_targets=0;
    if (ui_editor_hit(mouse_x,mouse_y)) return NULL;
    if (!count && editor_menu && side_life) {
        list=editor_rects;
        count=n_rects;
    }
    int i=rect_at(list,count,mouse_x,mouse_y);
    return i<0 ? NULL : &list[i];
}

void ui_pointer_choose(int x, int y, int enabled, int paused, int recent, int pad) {
    show_sword=0;
    visible_kind=UI_POINTER_NONE;
    if (!enabled) return;
    if (opening) { show_sword=1; return; }
    if (pad) return;
    if (paused) { show_sword=recent; return; }
    // Free map pointers already follow the mouse. Menu selectors snap
    // to a choice, so keep both the last selection and the precise tip.
    if (map_frames && (native_kinds & (1u<<UI_POINTER_STAGE))) {
        visible_kind=UI_POINTER_STAGE;
        return;
    }
    const UiTarget *p=&pointer_region;
    if (region_frames && region_kind==UI_POINTER_WORLD &&
        (native_kinds & (1u<<UI_POINTER_WORLD)) &&
        x>=p->x && x<p->x+p->w && y>=p->y && y<p->y+p->h) {
        visible_kind=UI_POINTER_WORLD;
        return;
    }
    UiPointer selector=region_frames && region_kind==UI_POINTER_DECK ? UI_POINTER_DECK :
                       menu_frames ? menu_kind : UI_POINTER_NONE;
    if (selector==UI_POINTER_MENU && (native_kinds & (1u<<UI_POINTER_ICON)))
        selector=UI_POINTER_ICON;
    if (native_kinds & (1u<<selector)) visible_kind=selector;
    show_sword=recent || menu_frames || region_frames || map_frames;
}

int ui_hovered_target(void) {
    int i = target_at(mouse_x, mouse_y);
    return i < 0 ? -1 : targets[i].id;
}

int ui_hover_moved(void) {
    if (!mouse_moved) return -1;
    mouse_moved = 0;
    return ui_hovered_target();
}

int ui_take_click(UiClick *button) {
    if (!click_pending) return -2;
    click_pending = 0;
    n_rects=0;
    if (button) *button = click_button;
    if (click_button == UI_CLICK_RIGHT) return -1;
    int i = target_at(click_x, click_y);
    return i < 0 ? -1 : targets[i].id;
}

int ui_take_wheel(void) {
    int s = wheel_steps;
    wheel_steps = 0;
    return s;
}

int ui_take_any_click(UiClick *button) {
    if (!click_pending) return 0;
    click_pending = 0;
    n_rects=0;
    if (button) *button = click_button;
    return 1;
}

void ui_draw_overlay(uint32_t *px) {
    const UiTarget *t=hover_rect();
    if (!t) return;
    // soft brighten + thin outline over the hovered option
    for (int y = t->y; y < t->y + t->h; y++)
        for (int x = t->x; x < t->x + t->w; x++) {
            if (x < 0 || x > 255 || y < 0 || y > 223) continue;
            uint32_t c = px[y * 256 + x];
            int edge = y == t->y || y == t->y + t->h - 1 || x == t->x || x == t->x + t->w - 1;
            if (edge) { px[y * 256 + x] = 0xffffe080u; continue; }
            uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
            r += (255 - r) / 5; g += (255 - g) / 5; b += (255 - b) / 5;
            px[y * 256 + x] = 0xff000000u | (r << 16) | (g << 8) | b;
        }
}

int ui_peek_click(int *x, int *y, UiClick *button) {
    if (!click_pending) return 0;
    if (x) *x = click_x;
    if (y) *y = click_y;
    if (button) *button = click_button;
    return 1;
}

int ui_mouse_pos(int *x, int *y) {
    *x = mouse_x;
    *y = mouse_y;
    return mouse_x >= -ui_margin && mouse_x < 256+ui_margin && mouse_y >= 0 && mouse_y < 224;
}

unsigned ui_motion_serial(void) { return motion_serial; }
int ui_motion_age(void) { return motion_age; }

// Multi-row text choices are measured from the marker. The selectable
// line begins three pixels below it. Other screens supply their own rects.
void ui_list_fit(UiTarget *a, int n) {
    if (n < 2) return;
    int first=a[0].y, last=first;
    for(int i=1;i<n;i++){
        if(a[i].y<first)first=a[i].y;
        if(a[i].y>last)last=a[i].y;
    }
    if(first==last)return;
    // Move the complete list together. Battle text already advances by
    // 13 pixels per line, including the lower rows of a full Tarot page.
    for(int i=0;i<n;i++) a[i].y+=3;
    for(int i=0;i<n;i++)for(int j=0;j<n;j++){
        int dy=a[j].y-a[i].y, dx=a[j].x-a[i].x;
        if(dy>0 && dy<a[i].h && dx<a[i].w && dx > -a[j].w)a[i].h=dy;
        if(!dy && dx>0 && dx<a[i].w)a[i].w=dx;
    }
}

// Draw after font replacement so the hover outline cannot invalidate a glyph.
void ui_hd_overlay(uint32_t *out,int scale){
    const UiTarget *rect=hover_rect();
    if (!rect) return;
    UiTarget t=*rect;
    int x0=t.x*scale,x1=(t.x+t.w)*scale,y0=t.y*scale,y1=(t.y+t.h)*scale;
    int stroke=(scale+1)/2;
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
        if((unsigned)y>=224u*scale || (unsigned)x>=256u*scale) continue;
        uint32_t *dst=&out[y*256*scale+x];
        if(y<y0+stroke||y>=y1-stroke||x<x0+stroke||x>=x1-stroke)*dst=0xffffe080;
        else *dst=0xff000000u | (((*dst&0xfefefeu)>>1) + ((*dst&0xfcfcfcu)>>2) + ((*dst&0xf8f8f8u)>>3) + 0x1f1f1fu);
    }
}
