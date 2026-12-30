// Timed status messages are composed at output resolution by the
// frontend. They never cover the cells inspected by the game HD font.
#include <string.h>
#include <stdio.h>
#include "platform.h"
#include "ui/ui.h"

static char msg[64];
static int msg_frames;

void osd_show(const char *text) {
    strncpy(msg, text, sizeof msg - 1);
    msg[sizeof msg - 1] = 0;
    msg_frames = 120;
}

void osd_clear(void) { msg_frames = 0; }

const char *osd_next(void) {
    if (msg_frames>0) {
        msg_frames--;
        return msg;
    }
    return ui_destination_active() ? "CLICK TO RETURN" : NULL;
}

// The persistent pause badge must not erase timed notices, especially
// errors from trying to save or load while the simulation is stopped.
const char *osd_status(int paused) {
    if (!paused) return osd_next();
    if (msg_frames<=0) return "PAUSED";
    static char caption[64];
    snprintf(caption,sizeof caption,"PAUSED / %.54s",osd_next());
    return caption;
}
