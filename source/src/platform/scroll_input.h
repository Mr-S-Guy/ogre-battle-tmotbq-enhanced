// SDL reports precise touchpad motion and rounded wheel ticks together.
// Use one source for each gesture so the rounded event is not counted twice.
#pragma once
#include <SDL.h>
#include "desktop_keys.h"

typedef struct {
    double fraction;
    Uint32 stamp, device;
    int target;
} ScrollInput;

static inline float scroll_vertical(const SDL_MouseWheelEvent *e) {
    float x=(float)e->x, y=(float)e->y;
#if SDL_VERSION_ATLEAST(2,0,18)
    if(e->preciseX || e->preciseY) {
        x=e->preciseX;
        y=e->preciseY;
    }
#endif
    // A sideways swipe must not change a setting or reclaim the cursor.
    // Validate the range before converting a fractional value to an integer.
    if(!(y>=-100 && y<=100 && x>=-100 && x<=100) || !y ||
       (x<0?-x:x)>(y<0?-y:y))return 0;
#if !DESKTOP_MAC
    // On macOS the delivered sign already reflects Natural Scrolling.
    if(e->direction==SDL_MOUSEWHEEL_FLIPPED)y=-y;
#endif
    return y;
}

// Keep fractional ticks local to a short gesture over the same control.
// Uint32 subtraction also handles SDL's millisecond counter rolling over.
static inline int scroll_ticks(ScrollInput *s,const SDL_MouseWheelEvent *e,int target) {
    float y=scroll_vertical(e);
    if(!y)return 0;
    if(s->target!=target || e->which!=s->device || e->timestamp-s->stamp>350 ||
       s->fraction*y<0)s->fraction=0;
    s->stamp=e->timestamp;s->device=e->which;s->target=target;
    s->fraction+=y;
    // A sequence of decimal float deltas can land just shy of a whole tick.
    int ticks=(int)(s->fraction+(y<0?-1e-6:1e-6));
    s->fraction-=ticks;
    if(s->fraction*y<0)s->fraction=0;
    return ticks;
}
