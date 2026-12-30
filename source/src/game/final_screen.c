// After the credits the game shows Chaos Frame, Conquest and the Tarot
// card. Its 05:A4AB loop waits forever. Use the same soft reset as the
// existing mouse control, preserving the player's save data.
#include "cpu.h"
#include "guide_page.h"
#include "hooks.h"
#include "snes.h"
#include "wram.h"
#include "../ui/ui.h"

#define FINAL_LOOP 0xA4AB

static int final_poll(void) {
    UiClick button;
    // Confirm is keyboard X or the active controller's confirm button.
    // Ignore a button held through the credits or pressed on entry.
    static int armed;
    if (guide_live != GUIDE_RESULTS) armed = 0;
    int confirm = armed && (ram16(RAM_PAD_NEW) & 0x0080);
    if (!(g_joy[0] & 0x0080)) armed = 1;
    ui_begin_targets("last screen");
    guide_note(GUIDE_RESULTS);
    if ((ui_take_any_click(&button) && button == UI_CLICK_LEFT) || confirm)
        request_soft_reset();
    return 0;
}

void final_screen_install(void) {
    hook_register(HOOK_KEY(0x05, FINAL_LOOP, 1, 0), final_poll, "last screen: click or confirm to reset");
}
