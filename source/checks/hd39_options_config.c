// Startup parser test. Stop just before allocating the display and controller.
#define SDL_MAIN_HANDLED
#include <stdio.h>
#include <stdlib.h>
#include "core/snes.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
int __wrap_frontend_run(const Options *o) {
    PauseMenu m={0};
    pm_init(&m);
    printf("CONFIG %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
        o->hd_font,o->explicit_scale,o->scale,m.values[0],m.values[1],
        m.values[2],m.values[3],m.fullscreen,m.widescreen,m.mouse_lock,
        m.maximized,m.window_w,m.window_h,m.changed);
    return 0;
}
