// Name entry (bank 04): a 10x5 grid of characters with END in the corner.
//
// 04:EA8F runs every frame: $0440 is the cursor column (0..9), $04A0 the row (0..4). Moving
// the cursor ends in 04:EBA5, which redraws it; A (04:EA95) types the character under the
// cursor or, on END, finishes; B (04:EAA8) deletes the last character.
// The grid is part of the screen layout: 16-pixel cells with an extra gap after column 4.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "../ui/ui.h"

#define POLL 0xEA8F
#define TYPE_CHAR 0xEA95
#define REDRAW_NAME 0xEC28
#define REDRAW_CURSOR 0xEBA5
#define RAM_COL 0x0440
#define RAM_ROW 0x04A0
#define COLS 10
#define ROWS 5

static int cell_x(int c) { return 44 + 16 * c + (c >= 5 ? 8 : 0); }
static int cell_y(int r) { return 68 + 16 * r; }

// Keep the live campaign isolated from the game's New Game scratch
// addresses (the opening grid reuses part of the army array).
#include <stdlib.h>
#include <string.h>
#include "name_session.h"
#include "names.h"
#include "wram.h"
extern const char *ui_owner;
void run_frame(void);
static uint8_t *suspended;
static size_t suspended_size;
static int target=-1, result, entered, ready;
static char accepted[NICK_MAX+1];
static NameCard suspended_card;
static char queue[48];
static unsigned queued;
static int pending_type=-1;
int rename_active(void) { return suspended!=NULL; }
int rename_done(void) { return result!=0; }
void rename_cancel(void) { if (suspended) result=-1; }
void rename_original(void) { if (suspended) { accepted[0]=0; result=1; } }
int name_screen(void) {
    return !strcmp(ui_owner,"name entry") && ram8(0xca)==3 && ram8(0xcb)==2 && ram8(0xcc)==2;
}
void name_input_reset(void) { queued=0; pending_type=-1; }
void name_type(const char *s) {
    if(!name_screen()) return;
    while(*s && queued<sizeof queue) {
        unsigned c=(unsigned char)*s++;
        if(c>='a' && c<='z') c-='a'-'A';
        if (c=='\r') c='\n';
        if (c=='\b' || c=='\n' || names_char(c)) queue[queued++]=(char)c;
    }
}
static void machine(StateIO *s) {
    snes_state(s); ppu_state(s); dma_state(s); apu_state(s);
}
static int startup(void) {
    if (!suspended) return 0;
    // Run the installed game's setup, skipping presentation and file
    // selection. No scripted clicks, title saves or ROM patches.
    if (cpu.pc==0x8035) cpu.pc=0x8039;
    else if (cpu.pc==0x8062) cpu.pc=0x80e1;
    else if (cpu.pb==4 && cpu.pc==0xe736) {
        if (!entered) {
            entered=1;
            // End of the prologue (04:E9B1). It selects the grid's
            // sprite bank, including the fairy, before the first draw.
            g_wram[0x322]=0; g_wram[0x76]=0x62;
            g_wram[0xcb]=2; g_wram[0xcc]=0;
        }
        return 0;
    } else return 0;
    return 1;
}
static int end_grid(void) {
    if (!suspended) return 0;
    // The native grid normally continues with a prompt on character
    // eight. Remain on the grid until the player selects END or Start.
    cpu.pc=0xeabd; // RTS
    return 1;
}
static void accept(void) {
    int n=ram8(0x442);
    if(n>NICK_MAX) return;
    for(int i=0;i<n;i++) accepted[i]=ram8(0x85a+2*i);
    while(n && accepted[n-1]==' ') n--;
    int first=0;
    while(first<n && accepted[first]==' ') first++;
    if(first==n) return;
    memmove(accepted,accepted+first,n-first);
    accepted[n-first]=0;
    result=1;
}
int rename_return(void) {
    if (!suspended) return 0;
    StateIO s={suspended,0,suspended_size,0,0};
    machine(&s);
    free(suspended); suspended=NULL;
    int ok=result>0 && !s.err && names_set(target,accepted);
    if (ok && suspended_card.id==target) names_refresh_card(&suspended_card);
    result=0; target=-1;
    name_input_reset();
    ui_map_reset(); ui_pointer_cancel(); ui_begin_targets(NULL);
    return ok;
}
int rename_begin(int id) {
    if (suspended || !names_allowed(id) || names_read_only()) return 0;
    StateIO s={malloc(1u<<20),0,1u<<20,1,0};
    if (!s.buf) return 0;
    machine(&s);
    if (s.err) { free(s.buf); return 0; }
    // The name grid changes the active UI. Keep the exact window and
    // spelling that were on screen when its snapshot was taken.
    names_card(&suspended_card);
    suspended=s.buf; suspended_size=s.pos;
    target=id; result=ready=entered=0;
    name_input_reset(); ui_map_reset(); ui_pointer_cancel(); ui_begin_targets(NULL);
    g_joy[0]=0;
    memset(g_wram,0,sizeof g_wram);
    soft_reset();
    int skip=g_ppu_skip_render;
    g_ppu_skip_render=1;
    for(int i=0;i<420 && !ready;i++) {
        int16_t pcm[4096];
        run_frame();
        ui_end_frame();
        while (apu_take_samples(pcm,2048)>0) {}
    }
    g_ppu_skip_render=skip;
    if (ready && name_screen()) return 1;
    rename_return();
    return 0;
}

static void move_cursor(int cell) {
    g_wram[RAM_COL] = cell % COLS;
    g_wram[RAM_ROW] = cell / COLS;
    cpu.pc = REDRAW_CURSOR;
}

static int submit_cell(int k) {
    if (suspended && (k==48 || ram8(0x442)>=NICK_MAX)) {
        if(k==48) accept();
        cpu.pc=0xeabd;
    } else cpu.pc=TYPE_CHAR;
    return 1;
}
// The original B routine backs up the underline but leaves the glyph in
// the two-byte input cells and display string. Clear the cell and use the
// game's string builder and window redraw, just as after typing a letter.
static int erase_last(void) {
    unsigned n=ram8(0x442);
    cpu.pc=0xeabd; // RTS on an empty draft
    if (!n || n>NICK_MAX) return 1;
    --n;
    g_wram[0xd5]=0x6d;
    g_wram[0x442]=n;
    g_wram[0x443]-=8;
    g_wram[0x85a+2*n]=0;
    g_wram[0x85b+2*n]=0xff;
    cpu.pc=REDRAW_NAME;
    return 1;
}
static int name_entry_poll(void) {
    int cur = g_wram[RAM_ROW] * COLS + g_wram[RAM_COL];
    ready=1;
    ui_begin_targets("name entry");
    guide_note(GUIDE_NEW_NAME);
    for (int r=0;r<ROWS;r++) {
        for (int c=0;c<COLS;c++) {
            int end=r==ROWS-1 && c==COLS-2;
            ui_add_target(cell_x(c),cell_y(r),end?32:16,16,r*COLS+c);
            if(end) break;
        }
    }
    if (pending_type>=0) {
        int k=pending_type;
        pending_type=-1;
        if (k==cur) return submit_cell(k);
    }
    if (queued) {
        char key=queue[0];
        --queued; memmove(queue,queue+1,queued);
        if (key=='\b') return erase_last();
        int k=48;
        if (key!='\n') {
            k=0;
            while (k<48 && ram8(0x8fa+k*2)!=(uint8_t)key) k++;
            if (k==48) return 0;
        }
        if (k==cur) return submit_cell(k);
        pending_type=k; move_cursor(k);
        return 1;
    }
    UiClick button=UI_CLICK_NONE;
    int clicked=ui_take_click(&button);
    unsigned j=ram16(RAM_PAD_NEW);
    int back=(clicked!=-2 && button==UI_CLICK_RIGHT) || (j&0x8000);
    if (suspended) {
        if (j&0x1000) { accept();cpu.pc=0xeabd;return 1; }
        if (back && !ram8(0x442)) { rename_cancel();cpu.pc=0xeabd;return 1; }
        if (j&0x80) return submit_cell(cur);
    }
    if (back) return erase_last();
    if (clicked>=0) {
        if (clicked==cur) return submit_cell(cur);
        pending_type=clicked; move_cursor(clicked);
        return 1;
    }
    int hover=ui_hover_moved();
    if (hover>=0 && hover!=cur) { move_cursor(hover); return 1; }
    return 0;
}

void name_entry_install(void) {
    hook_register(HOOK_KEY(3,0xeea2,0,0),names_assign_hook,"fresh roster identity");
    hook_register(HOOK_KEY(0x04,POLL,1,0),name_entry_poll,"name entry grid");
    hook_register(HOOK_KEY(0,0x8035,1,0),startup,"rename skip splash");
    hook_register(HOOK_KEY(0,0x8062,1,0),startup,"rename skip title");
    hook_register(HOOK_KEY(4,0xe736,1,0),startup,"rename open name screen");
    hook_register(HOOK_KEY(4,0xeca6,1,0),end_grid,"rename stay at eight characters");
}
