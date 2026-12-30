// Linux installer GUI test. Link the normal installer with this file and
// -Wl,--wrap=SDL_WaitEventTimeout. Feed a real SDL drop or Ctrl+V followed
// by Esc. Check the output using --verify-install and the setup captures.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>
#include "platform/desktop_keys.h"
int __real_SDL_WaitEventTimeout(SDL_Event *, int);
int __wrap_SDL_WaitEventTimeout(SDL_Event *ev,int timeout){
    static int sent=0;
    if (sent==0 || sent==2) {
        SDL_Event event={0};
        const char *path=getenv("HD49_INPUT");
        assert(path);
        event.type=SDL_KEYDOWN;
        if (sent++) event.key.keysym.sym=SDLK_ESCAPE;
        else if (getenv("HD49_PASTE")) {
            // Explorer's Copy as path surrounds filenames with quotes.
            char value[1600];
            assert(snprintf(value,sizeof value," \"%s\"\r\n",path)<(int)sizeof value);
            assert(SDL_SetClipboardText(value)==0);
            event.key.keysym.mod=DESKTOP_MAC ? KMOD_LGUI : KMOD_LCTRL;
            event.key.keysym.sym=SDLK_v;
        } else {
            event.type=SDL_DROPFILE;
            event.drop.file=SDL_strdup(path);
            assert(event.drop.file);
        }
        assert(SDL_PushEvent(&event)==1);
    }
    int result=__real_SDL_WaitEventTimeout(ev,timeout);
    if (result && sent==1 && (ev->type==SDL_DROPFILE ||
        (ev->type==SDL_KEYDOWN && ev->key.keysym.sym==SDLK_v))) sent=2;
    return result;
}
