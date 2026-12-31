// HD18. Track each controller separately so one player's modifier never
// changes another device's buttons. The left stick retains the HD16 thresholds.
#pragma once
#include <SDL.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "ui/ui.h"

typedef struct {
    SDL_GameController *device;
    SDL_JoystickID id;
    Uint32 buttons, consumed, pending, menu_taps;
    Uint32 blocked_axes;
    int blocked_guide;
    int select_pending;  // Only this pad's trigger release can send Select.
    SDL_GameControllerType type;
    int direction[SDL_CONTROLLER_AXIS_MAX];
    int right[2],camera[2];
} GamePad;

static int pad_south_confirm(SDL_GameControllerType type) {
    switch (type) {
        case SDL_CONTROLLER_TYPE_XBOX360:
        case SDL_CONTROLLER_TYPE_XBOXONE:
        case SDL_CONTROLLER_TYPE_PS3:
        case SDL_CONTROLLER_TYPE_PS4:
        case SDL_CONTROLLER_TYPE_PS5: return 1;
        default: return 0; // preserve physical SNES positions on other pads
    }
}

static void pad_open(GamePad *pads, int index) {
    if (!SDL_IsGameController(index)) return;
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(index);
    for (int i=0; i<4; ++i)
        if (pads[i].device && pads[i].id==id) return;
    for (int i=0; i<4; ++i) {
        if (pads[i].device) continue;
        SDL_GameController *device=SDL_GameControllerOpen(index);
        if (device) {
            pads[i]=(GamePad){.device=device, .id=id,
                .type=SDL_GameControllerGetType(device)};
            fprintf(stderr,"controller: %s (confirm %s)\n",SDL_GameControllerName(device),
                    pad_south_confirm(pads[i].type) ? "bottom" : "right");
        }
        return;
    }
}

enum {
    PAD_LOAD=1, PAD_SAVE=2, PAD_FULL=4, PAD_WIDE=8,
    PAD_PAUSE=16, PAD_MENU=32, PAD_RATE=64, PAD_SELECT=128
};
// Only these trigger shortcuts are safe in the temporary naming session.
// The help panel and the input dispatcher use the same mask.
enum { PAD_WHILE_RENAMING=PAD_WIDE|PAD_FULL|PAD_SELECT };
#define PAD_KEY(x) (1u << SDL_CONTROLLER_BUTTON_##x)
// HD23. One binding table for command dispatch and the live help panel.
// Screenshots and mouse lock stay on the keyboard.
// SDL uses physical positions here. The artwork supplies the printed labels.
typedef struct {
    SDL_GameControllerButton button;
    unsigned action;
    const char *caption;
} PadShortcut;

static const PadShortcut pad_shortcuts[]={
    {SDL_CONTROLLER_BUTTON_BACK,          PAD_SELECT,     "SNES SELECT"},
    {SDL_CONTROLLER_BUTTON_A,             PAD_PAUSE,      "FULL PAUSE"},
    {SDL_CONTROLLER_BUTTON_Y,             PAD_WIDE,       "WIDESCREEN"},
    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  PAD_LOAD,       "LOAD STATE"},
    {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PAD_SAVE,       "SAVE STATE"},
    {SDL_CONTROLLER_BUTTON_START,         PAD_FULL,       "FULLSCREEN"},
};
#define PAD_SHORTCUT_COUNT (sizeof pad_shortcuts/sizeof pad_shortcuts[0])

static int pad_modifier(const GamePad *p) {
    return p->direction[SDL_CONTROLLER_AXIS_TRIGGERLEFT] ||
           (!p->blocked_guide && (p->buttons & PAD_KEY(GUIDE)));
}

// A trigger or stick can still be held when another application gives
// focus back. Ignore its old position until that control returns to rest.
// Other controls on this device and other controllers remain independent.
static void pad_suspend(GamePad *p) {
    p->consumed |= p->buttons;
    p->menu_taps=0;
    p->pending=0;
    p->select_pending=0;
    if (p->buttons & PAD_KEY(GUIDE)) p->blocked_guide=1;
    for (int i=0;i<SDL_CONTROLLER_AXIS_MAX;i++) {
        if (p->direction[i]) p->blocked_axes |= 1u<<i;
        p->direction[i]=0;
    }
    for (int i=0;i<2;i++) {
        if (p->camera[i]) p->blocked_axes |= 1u<<(SDL_CONTROLLER_AXIS_RIGHTX+i);
        p->right[i]=p->camera[i]=0;
    }
}

// Consume the other half of a shortcut until it is released, including
// when LT/L2/ZL or Guide comes up first. Never retrigger on a held button.
static int pad_buttons(GamePad *p, Uint32 down, unsigned *actions) {
    Uint32 fresh=down & ~p->buttons;
    // A complete Back tap may fit between two polls. Otherwise defer it
    // until pad_read so that a trigger arriving in this poll wins.
    if (p->pending & ~down & PAD_KEY(BACK)) *actions |= PAD_MENU;
    // A complete press/release between samples has no held state.
    // Retain just its unmodified edge for the pause menu. Shortcuts
    // already consumed on this pad never enter the menu input stream.
    if(!pad_modifier(p))p->menu_taps |= p->pending & ~down & ~p->consumed;
    p->buttons=down;
    if (!(down & PAD_KEY(GUIDE))) p->blocked_guide=0;
    p->consumed &= down;
    p->pending &= down;
    if (pad_modifier(p)) {
        // A single SDL poll can report a face button before LT even if
        // both arrived together. Include only presses not yet sampled.
        fresh |= p->pending;
        p->pending=0;
        p->consumed |= down;
        for (size_t i=0;i<PAD_SHORTCUT_COUNT;++i) {
            if (!(fresh & (1u<<pad_shortcuts[i].button))) continue;
            if (pad_shortcuts[i].action==PAD_SELECT) p->select_pending=1;
            else *actions |= pad_shortcuts[i].action;
        }
    } else p->pending |= fresh;
    return fresh!=0;
}

// Use a circular dead zone. The response is gentle around center and
// reaches the old speed at the rim, including at a diagonal. A narrow
// axial snap keeps a mostly horizontal or vertical adjustment straight.
static int pad_camera(GamePad *p,int axis,int value) {
    int component=axis==SDL_CONTROLLER_AXIS_RIGHTY;
    if (p->right[component]==value) return 0;
    p->right[component]=value;
    // Ignore an idle axis even when the other one is just outside
    // the dead zone. Otherwise 10% vertical drift can bend a fine pan.
    int ax=abs(p->right[0]), ay=abs(p->right[1]);
    float x=ax<4096 || 6*ax<ay ? 0 : p->right[0];
    float y=ay<4096 || 6*ay<ax ? 0 : p->right[1];
    float radius=SDL_sqrtf(x*x+y*y);
    int active=p->camera[0] || p->camera[1];
    if (radius<=(active?6554:8192)) {
        p->camera[0]=p->camera[1]=0;
        return 0;
    }
    float t=(radius-6554.0f)/(32112.0f-6554.0f);
    if (t>1) t=1;
    float speed=UI_PAN_FULL*t*(0.6f+0.4f*t);
    if (speed<8) speed=8;
    int changed=!active;
    for (int i=0;i<2;i++) {
        float a=(i?y:x)/radius;
        int old=p->camera[i];
        int sign=(a>0)-(a<0);
        float mag=sign*a;
        int next=sign*(int)(mag*speed+0.5f);
        if (next*old<0 || (!old && mag>0.5f)) changed=1;
        p->camera[i]=next;
    }
    return changed;
}

// A deliberate deflection takes control. Jitter, holding a direction and
// returning to neutral must not continually steal focus back from the mouse.
static int pad_axis(GamePad *p, int axis, int value) {
    if ((unsigned)axis>=SDL_CONTROLLER_AXIS_MAX) return 0;
    if (p->blocked_axes & (1u<<axis)) {
        int release=(axis==SDL_CONTROLLER_AXIS_LEFTX || axis==SDL_CONTROLLER_AXIS_LEFTY)?10000:4096;
        if (abs(value)>release) return 0;
        p->blocked_axes &= ~(1u<<axis);
    }
    if (axis==SDL_CONTROLLER_AXIS_RIGHTX || axis==SDL_CONTROLLER_AXIS_RIGHTY)
        return pad_camera(p,axis,value);
    if (axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        // SDL controller triggers travel from 0 to 32767. A quarter pull
        // engages and a separate release point avoids chatter near that mark.
        int was_down=p->direction[axis];
        if (value>=8192) p->direction[axis]=1;
        else if (value<=4096) p->direction[axis]=0;
        return !was_down && p->direction[axis];
    }
    int d=value>16000 ? 1 : value< -16000 ? -1 : 0;
    if (!d && value>-10000 && value<10000) p->direction[axis]=0;
    if (!d || d==p->direction[axis]) return 0;
    p->direction[axis]=d;
    return 1;
}

// Process activity in SDL order. A quick tap, even one that ends before
// the next frame, can switch input or trigger a shortcut.
static int pad_event(GamePad *pads, const SDL_Event *e, unsigned *actions) {
    if (e->type==SDL_CONTROLLERDEVICEADDED) {
        pad_open(pads,e->cdevice.which);
        return 0;
    }
    SDL_JoystickID id;
    switch(e->type) {
        case SDL_CONTROLLERDEVICEREMOVED:
        case SDL_CONTROLLERDEVICEREMAPPED: id=e->cdevice.which; break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: id=e->cbutton.which; break;
        case SDL_CONTROLLERAXISMOTION: id=e->caxis.which; break;
        default: return 0;
    }
    for (int i=0;i<4;i++) {
        GamePad *p=&pads[i];
        if (!p->device || p->id!=id) continue;
        if (e->type==SDL_CONTROLLERDEVICEREMOVED) {
            SDL_GameControllerClose(p->device);
            *p=(GamePad){0};
            // A controller that arrived when all four slots were
            // occupied won't get another ADDED event when one frees up.
            for(int j=0,n=SDL_NumJoysticks();j<n && !p->device;j++)
                pad_open(pads,j);
            return 0;
        }
        if (e->type==SDL_CONTROLLERDEVICEREMAPPED) {
            p->type=SDL_GameControllerGetType(p->device);
            return 0;
        }
        if (e->type==SDL_CONTROLLERAXISMOTION) {
            int pressed=pad_axis(p,e->caxis.axis,e->caxis.value);
            // Resolve buttons reported earlier in this poll even if the
            // trigger is released again before we sample the frame.
            if (pressed && e->caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT)
                pad_buttons(p,p->buttons,actions);
            if (pressed && e->caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT && !pad_modifier(p))
                *actions |= PAD_RATE;
            return pressed;
        }
        if (e->cbutton.button>=SDL_CONTROLLER_BUTTON_MAX) return 0;
        Uint32 key=1u<<e->cbutton.button;
        return pad_buttons(p,e->type==SDL_CONTROLLERBUTTONDOWN ?
                           p->buttons|key : p->buttons&~key,actions);
    }
    return 0;
}

// Use the same physical mapping for held buttons and short menu taps.
static uint16_t pad_button_bits(const GamePad *p,Uint32 down) {
    uint16_t joy=0;
    if (down & PAD_KEY(A)) joy |= pad_south_confirm(p->type) ? 0x0080 : 0x8000;
    if (down & PAD_KEY(B)) joy |= pad_south_confirm(p->type) ? 0x8000 : 0x0080;
    if (down & PAD_KEY(X)) joy |= 0x4000;
    if (down & PAD_KEY(Y)) joy |= 0x0040;
    if (down & PAD_KEY(START)) joy |= 0x1000;
    if (down & PAD_KEY(DPAD_UP)) joy |= 0x0800;
    if (down & PAD_KEY(DPAD_DOWN)) joy |= 0x0400;
    if (down & PAD_KEY(DPAD_LEFT)) joy |= 0x0200;
    if (down & PAD_KEY(DPAD_RIGHT)) joy |= 0x0100;
    if (down & PAD_KEY(LEFTSHOULDER)) joy |= 0x0020;
    if (down & PAD_KEY(RIGHTSHOULDER)) joy |= 0x0010;
    return joy;
}

static uint16_t pad_take_menu_taps(GamePad *p) {
    Uint32 taps=p->menu_taps;
    p->menu_taps=0;
    return p->device && !pad_modifier(p)?pad_button_bits(p,taps):0;
}

// Reconcile pads already held at startup/hotplug and sample the game once
// per frame. A held button still plays normally after the mouse takes over.
static int pad_read(GamePad *p, uint16_t *joy, unsigned *actions) {
    if (!p->device) return 0;
    Uint32 down=0;
    for (int b=0;b<SDL_CONTROLLER_BUTTON_MAX;b++)
        if (SDL_GameControllerGetButton(p->device,(SDL_GameControllerButton)b)) down |= 1u<<b;
    int active=0;
    int a[SDL_CONTROLLER_AXIS_MAX];
    for (int i=0;i<SDL_CONTROLLER_AXIS_MAX;i++) {
        a[i]=SDL_GameControllerGetAxis(p->device,(SDL_GameControllerAxis)i);
        int pressed=pad_axis(p,i,a[i]);
        // The directional pad mapping below also reads the raw left stick.
        if (p->blocked_axes & (1u<<i)) a[i]=0;
        if (pressed && i==SDL_CONTROLLER_AXIS_TRIGGERRIGHT && !pad_modifier(p)) *actions|=PAD_RATE;
        active |= pressed;
    }
    // Sample LT before interpreting buttons on startup and reconnect.
    active |= pad_buttons(p,down,actions);
    if (p->pending & PAD_KEY(BACK)) *actions |= PAD_MENU;
    p->pending=0;
    if (pad_modifier(p)) return active;
    if (p->select_pending) {
        p->select_pending=0;
        *actions |= PAD_SELECT;
    }
    down &= ~p->consumed;
    *joy |= pad_button_bits(p,down);
    if (a[SDL_CONTROLLER_AXIS_LEFTY]<-16000) *joy |= 0x0800;
    if (a[SDL_CONTROLLER_AXIS_LEFTY]>16000) *joy |= 0x0400;
    if (a[SDL_CONTROLLER_AXIS_LEFTX]<-16000) *joy |= 0x0200;
    if (a[SDL_CONTROLLER_AXIS_LEFTX]>16000) *joy |= 0x0100;
    return active;
}
#undef PAD_KEY
