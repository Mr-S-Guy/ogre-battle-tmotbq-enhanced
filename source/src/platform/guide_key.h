// Space has no SNES binding. Only the two name grids need to distinguish
// an ordinary typed space from a deliberate guide hold.
#pragma once
typedef struct {
    Uint32 started;
    uint16_t consumed;
    int down,pending,open;
} GuideKey;

static void guide_key_reset(GuideKey *k) { *k=(GuideKey){0}; }
static void guide_key_show(GuideKey *k) {
    k->open=1;
    k->pending=0;
    // Stop map edge scrolling without cancelling an already queued order.
    ui_mouse_move(-1,-1);
}
static void guide_key_tick(GuideKey *k,Uint32 now) {
    if (k->pending && now-k->started>=250) guide_key_show(k);
}
static int guide_key_event(GuideKey *k,const SDL_Event *e,int focused,int typing,int paused,int pad_open) {
    if(!focused || (e->type==SDL_WINDOWEVENT && (e->window.event==SDL_WINDOWEVENT_FOCUS_LOST ||
                                                 e->window.event==SDL_WINDOWEVENT_MINIMIZED))) {
        guide_key_reset(k);
        return 0;
    }
    int press=e->type==SDL_KEYDOWN;
    if((press || e->type==SDL_KEYUP) && e->key.keysym.sym==SDLK_SPACE) {
        if(press) {
            if (!k->down && !e->key.repeat) {
                k->down=1;
                if(typing && !paused && !pad_open) { k->pending=1; k->started=e->key.timestamp; }
                else guide_key_show(k);
            }
        } else {
            if(k->pending && typing && !paused && !pad_open && e->key.timestamp-k->started<250) name_type(" ");
            k->pending=k->down=k->open=0;
        }
        return 1;
    }
    if (!k->down && !pad_open) return 0;
    // SDL normally also posts TEXTINPUT for Space, including auto-repeat.
    if (e->type==SDL_TEXTINPUT && !strcmp(e->text.text," ")) return 1;
    if (k->pending) {
        if (!typing || paused || pad_open) guide_key_show(k);
        else if(e->type==SDL_TEXTINPUT || e->type==SDL_MOUSEBUTTONDOWN ||
                (press && (e->key.keysym.sym<128 || e->key.keysym.sym==SDLK_KP_ENTER))) {
            // Complete a fast typed space before the next letter or Enter.
            name_type(" ");
            k->pending=0;
        }
    }
    // Never queue a click, letter or confirmation behind either guide.
    // Keep pause, display and save shortcuts available.
    if (!k->open && !pad_open) return 0;
    // A controller release may be polled after a mouse motion in this
    // batch. The frontend drops that motion if still frozen after polling.
    if(e->type==SDL_TEXTINPUT || (k->open && e->type==SDL_MOUSEMOTION) || e->type==SDL_MOUSEWHEEL)
        return 1;
    if(e->type==SDL_MOUSEBUTTONDOWN && e->button.button<=SDL_BUTTON_RIGHT) return 1;
    if(press && (e->key.keysym.sym==SDLK_F10 || e->key.keysym.sym==SDLK_F9 ||
                 e->key.keysym.sym==SDLK_RETURN || e->key.keysym.sym==SDLK_KP_ENTER ||
                 e->key.keysym.sym==SDLK_BACKSPACE)) return 1;
    return 0;
}

static uint16_t guide_key_pad(GuideKey *k,uint16_t buttons,int guide_open) {
    // A key or second controller held when the guide closes must not
    // select a menu entry. Shortcut actions are dispatched separately.
    k->consumed &= buttons;
    if(guide_open) k->consumed |= buttons;
    return buttons & ~k->consumed;
}
