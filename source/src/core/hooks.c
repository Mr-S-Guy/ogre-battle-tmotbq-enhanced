#include <stdio.h>
#include "hooks.h"
#include "cpu.h"
#include "game/orders.h"
#include "game/map_penalty.h"

#define MAX_HOOKS 256

typedef struct {
    uint32_t key;
    HookFn fn;
    const char *name;
} Hook;

static Hook hooks[MAX_HOOKS];
static int n_hooks;
// quick reject: one bit per low 16 address bits, so the dispatcher's common path stays cheap
static uint8_t maybe_hooked[0x10000 / 8];

void hook_register(uint32_t key, HookFn fn, const char *name) {
    if (n_hooks == MAX_HOOKS) {
        fprintf(stderr, "hooks: table full, cannot register %s\n", name);
        return;
    }
    hooks[n_hooks++] = (Hook){key, fn, name};
    uint16_t pc = key & 0xffff;
    maybe_hooked[pc >> 3] |= 1 << (pc & 7);
}

HookFn hook_wrap(uint32_t key, HookFn wrapper) {
    for (int i=0; i<n_hooks; ++i) {
        if (hooks[i].key!=key) continue;
        HookFn previous=hooks[i].fn;
        hooks[i].fn=wrapper;
        return previous;
    }
    hook_register(key,wrapper,"trace");
    return NULL;
}

HookFn hook_find(uint32_t key) {
    uint16_t pc = key & 0xffff;
    if (!(maybe_hooked[pc >> 3] & (1 << (pc & 7)))) return NULL;
    for (int i = 0; i < n_hooks; i++)
        if (hooks[i].key == key) return hooks[i].fn;
    return NULL;
}

void text_engine_install(void);
void world_map_install(void);
void scroll_map_install(void);
void tarot_deck_install(void);
void widget_menu_install(void);
void prompts_install(void);
void battle_menu_install(void);
void title_screen_install(void);
void save_slots_install(void);
void icon_rows_install(void);
void name_entry_install(void);
void options_screen_install(void);
void unit_picker_install(void);
void music_mode_install(void);
void final_screen_install(void);

// An interrupted effect transfer can leave the sender waiting for byte
// zero after the receiver has already gone idle. Only unwind this specific
// JSR/PHP pair after the same mismatch spans several complete frames.
// Reissue the original upload, including its setup and handshake.
static int retry_battle_effect(void) {
    static uint32_t last;
    static unsigned matches;
    static uint8_t effect;
    if ((cpu.y!=6 && cpu.y!=14) || (cpu.a&255) || cpu.x==0 || cpu.s>0x1ffc ||
        cpu.db!=12 || cpu.d || g_wram[0xd1]!=0xfd || g_wram[0xd2] ||
        g_wram[0xd3]<30 || g_wram[0xd3]>36 ||
        g_wram[cpu.s+2]!=0x5b || g_wram[cpu.s+3]!=0x80 ||
        (g_wram[cpu.s+1]&0x30)!=0x30 ||
        apu_read_port(3)!=1 || apu_read_port(0)!=1 ||
        apu_read_port(1)!=255 || apu_read_port(2)!=255) {
        matches=0;
        return 0;
    }
    if (matches && last==g_frame_count && effect==g_wram[0xd3]) return 0;
    if (last+1!=g_frame_count || effect!=g_wram[0xd3]) matches=0;
    effect=g_wram[0xd3];
    last=g_frame_count;
    if (++matches<4) return 0;
    matches=0;
    set_p(pull8());
    (void)pull16();
    g_wram[0xd2]=apu_read_port(3);
    cpu.pc=0x803f;
    fprintf(stderr,"Battle effect %u transfer restarted at frame %u.\n",effect,g_frame_count);
    return 1;
}

void hooks_install_all(void) {
    hook_register(HOOK_KEY(0x0c,0x80f3,1,0),retry_battle_effect,"battle effect transfer retry");
    text_engine_install();
    world_map_install();
    orders_install();
    map_penalty_install();
    scroll_map_install();
    tarot_deck_install();
    widget_menu_install();
    prompts_install();
    battle_menu_install();
    title_screen_install();
    save_slots_install();
    icon_rows_install();
    name_entry_install();
    options_screen_install();
    unit_picker_install();
    music_mode_install();
    final_screen_install();
}
