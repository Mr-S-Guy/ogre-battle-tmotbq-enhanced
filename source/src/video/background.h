// HD14. Display-only backgrounds for scenes with a fixed layout.
// Called after the original center has been drawn. Never sample a composed
// frame containing people, letters, menu cursors or HD text.
#pragma once

#include "desk.h"
#include "panorama.h"

static void background_line(int line, const PEnt *pl,int pn) {
    uint32_t *dest=wide_pixels[line-1];
    // Magic changes the size and scroll of BG2. The fixed desk shares
    // only BG1 with the two status panels. BG3 holds the messages.
    if (combat_layout()) {
        desk_line(line,pl,pn);
        return;
    }
    int story=bgmode==9 && bgsc[0]==0x59 && bgsc[1]==0x4c && bgnba[0]==2;
    // Text and credits change the BG1 character base but share BG2.
    int castle=bgmode==1 && bgsc[0]==0x52 && bgsc[1]==0x5a &&
               (bgnba[0]==3 || bgnba[0]==4);
    if(story || castle){
        panorama_line(line,pl,pn,story);
        return;
    }
    // Name entry, tarot prompts and Music Mode use a per-line backdrop.
    // Respect the original fades and black mattes on title cards. Never
    // assume that an unrecognised VRAM page is seamless scenery.
    uint32_t c=compose_pixel(pl,pn,0,0);
    for (int x=0;x<256;x++) dest[x]=c;
}
