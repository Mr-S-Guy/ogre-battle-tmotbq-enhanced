// Verify the paths we actually use. A headless system can lack sound or
// gamepads without losing keyboard/mouse play. Keep diagnostic messages
// free of device identifiers, local paths and per-user environment data.
#pragma once

static void hardware_error(SDL_Window *win,const char *message) {
    hd49_note(message);
    fprintf(stderr,"%s\n",message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Ogre Battle HD50d",message,win);
}

// Even a renderer which opens successfully may reject streaming textures.
// Try the full setup before giving up on the other rendering backend.
// Do not present a test frame, advance the game, or start the audio clock.
static SDL_Renderer *hardware_renderer(SDL_Window *win,int safe,SDL_Texture **tex) {
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    for (int pass=0;pass<2;pass++) {
        int soft=pass ? !safe : !!safe;
        SDL_Renderer *r=SDL_CreateRenderer(win,-1,soft?SDL_RENDERER_SOFTWARE:SDL_RENDERER_ACCELERATED);
        if (r && !SDL_RenderSetLogicalSize(r,256,224)) {
            *tex=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,256,224);
            if (*tex) {
                const Uint32 black=0xff000000;
                SDL_Rect one={0,0,1,1};
                if (!SDL_UpdateTexture(*tex,&one,&black,4) &&
                    !SDL_RenderCopy(r,*tex,&one,&one)) return r;
                SDL_DestroyTexture(*tex);
                *tex=NULL;
            }
        }
        fprintf(stderr,"Cannot start %s rendering: %s\n",soft?"software":"accelerated",SDL_GetError());
        if (r) SDL_DestroyRenderer(r);
        if (!pass) hd49_note(soft ? "Software display unavailable. Trying accelerated display."
                                  : "Accelerated display unavailable. Trying software display.");
    }
    return NULL;
}

static void hardware_report(const Options *o,SDL_Renderer *ren,SDL_AudioDeviceID adev,
                            const SDL_AudioSpec *have,int devices,const GamePad *pads) {
    char line[240];
    SDL_version runtime;
    SDL_GetVersion(&runtime);
    SDL_RendererInfo info={0};
    SDL_GetRendererInfo(ren,&info);
    int w=0,h=0,connected=0;
    SDL_GetRendererOutputSize(ren,&w,&h);
    const char *video=SDL_GetCurrentVideoDriver();
    const char *audio=SDL_GetCurrentAudioDriver();
    for (int i=0;i<4;i++) connected+=!!pads[i].device;
    snprintf(line,sizeof line,
        "%s. SDL %d.%d.%d. Video %.30s, renderer %.30s, output %d x %d. Streaming texture verified.",
        o->first_launch?"First launch":"Startup check",runtime.major,runtime.minor,runtime.patch,
        video?video:"unknown",info.name?info.name:"unknown",w,h);
    hd49_note(line);
    if (adev) {
        snprintf(line,sizeof line,"Audio %.30s, %d Hz, %d channels, %d frames per block.",
                 audio?audio:"unknown",have->freq,have->channels,have->samples);
        hd49_note(line);
    } else hd49_note("Audio unavailable. Check the system output device. The game will retry.");
    if (devices<0) hd49_note("Controller detection unavailable. Use the mouse or keyboard and reconnect before restarting.");
    else {
        snprintf(line,sizeof line,"Joysticks detected %d. Gamepads opened %d of 4 available inputs.",devices,connected);
        hd49_note(line);
        if (devices && !connected) hd49_note("No supported gamepads opened. Check the controller connection and mappings.");
    }

    if (o->safe_mode) {
        hd49_note("Safe mode. Temporary settings only.");
        osd_show("SAFE MODE / TEMPORARY");
    } else if (o->reset_settings) {
        hd49_note("HD settings reset.");
        osd_show("SETTINGS RESET");
    }
    if (!adev) osd_show("NO AUDIO / CHECK OUTPUT");
    else if (devices<0 || (devices && !connected)) osd_show("NO PAD / USE KEYBOARD");
    hd49_note("Hardware check passed");
}

// A driver may allow the base picture but cap larger streaming textures,
// especially during a resize. Retain the lower successful limit for this
// run. This avoids retrying a failed large allocation every frame.
static int hardware_hd_texture(SDL_Renderer *r,SDL_Texture **tex,uint32_t **pixels,
                               int wanted,int *limit) {
    for (int n=wanted;n>=1;n--) {
        uint32_t *p=malloc((size_t)256*224*n*n*4);
        if (p) {
            *tex=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,256*n,224*n);
            if (*tex) {
                *pixels=p;
                if (n<wanted) {
                    *limit=n;
                    hd49_note("Large display texture unavailable. Reduced font scale for this session.");
                    osd_show("FONT SCALE REDUCED");
                }
                return n;
            }
            free(p);
        }
    }
    *tex=NULL;
    *pixels=NULL;
    return 0;
}
