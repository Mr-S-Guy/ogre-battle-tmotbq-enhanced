// HD audio fix, 2026-12-26.
// SDL2 frontend: window, audio device, keyboard/gamepad/mouse input, frame pacing.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "cpu.h"
#include "platform.h"
#include "res/png.h"
#include "pacing.h"
#include "audio_output.h"
#include "paths.h"
#include "hdfont.h"
#include "res/fsutil.h"
#include "savestate.h"
#include "ui/ui.h"
#include "game/title_screen.h"
#include "gamepad.h"
#include "desktop_keys.h"
#include "pad_guide.h"
#include "display_hint.h"
#include "map_pointer.h"
#include "menu_pointer.h"
#include "wide_view.h"
#include "rename_ui.h"
#include "guide_key.h"
#include "core/hdtext.h"
#include "pause_menu.h"
#include "menu_audio.h"
#include "hardware.h"

void run_frame(void);

// The callback uses this prediction only if it runs out of real samples.
// Preserve the normal queue size, input timing and presentation schedule.
static void protect_game_audio(SDL_AudioDeviceID d) {
    _Static_assert((int)OUTPUT_SPARE <= (int)APU_LOOKAHEAD_MAX, "APU continuation capacity");
    // Never render a full second of audio on the event thread. Top up
    // in small steps, anchored at the end of the existing prediction.
    // A speed switch alone no longer discards this work. A new sound or
    // mix starts over with a short prediction, just as on first open.
    static int16_t spare[2*OUTPUT_SPARE];
    int balance=output_balance(d);
    int cached=apu_reserve_cached();
    int count=cached ? cached+2048 : OUTPUT_GAME_SPARE;
    int limit=10240+(balance<0 ? -balance : 0);
    if(count>limit)count=limit;
    if(count>OUTPUT_SPARE)count=OUTPUT_SPARE;
    int n=apu_reserve(spare,count);
    output_reserve(d,spare,n);
}

// Losing the default output needn't stop the game or require a restart.
// The callback starts paused and only reads from the protected queue.
static SDL_AudioDeviceID open_output(SDL_AudioSpec *want,SDL_AudioSpec *have) {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO)) return 0;
    return SDL_OpenAudioDevice(NULL,0,want,have,0);
}

static void remember_window(PauseMenu *m, SDL_Window *win) {
    Uint32 flags=SDL_GetWindowFlags(win);
    if (flags&(SDL_WINDOW_MINIMIZED|SDL_WINDOW_FULLSCREEN)) return;
    int maximized=!!(flags&SDL_WINDOW_MAXIMIZED);
    if (maximized!=m->maximized) {m->maximized=maximized;m->changed=1;}
    if (maximized) return;  // Retain the normal size for Restore.
    int w,h;
    SDL_GetWindowSize(win,&w,&h);
    if (w>=256 && h>=224 && (m->window_w!=w || m->window_h!=h)) {
        m->window_w=w;m->window_h=h;m->changed=1;
    }
}

// Both F11 and the controller shortcut must use the same transition.
static void toggle_fullscreen(SDL_Window *win, int *fullscreen, WideView *view, MapPointer *pointer) {
    pointer->dirty=1;
    ui_pointer_leave();
    if (SDL_SetWindowFullscreen(win,*fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) == 0) {
        *fullscreen = !*fullscreen;
        view->refresh = 1;
        view->retry = 0;
    } else {
        SDL_Log("Fullscreen change failed: %s",SDL_GetError());
        osd_show("DISPLAY CHANGE FAILED");
    }
}

static void toggle_wide(WideView *view) {
    view->disabled ^= 1;
    view->refresh=1;
    view->retry=0;
    osd_show(view->disabled ? "WIDESCREEN OFF" : "WIDESCREEN ON");
}

static void toggle_mouse(MapPointer *pointer, MenuPointer *cursor, SDL_Window *win) {
    pointer->disabled ^= 1;
    pointer->failed=0;
    if (pointer->disabled) map_release(pointer,win);
    else if (!pointer->controller) {
        cursor->last_use=SDL_GetPerformanceCounter();
        cursor->pad=0;
    }
    cursor->valid=0;
    ui_pointer_leave();
    osd_show(pointer->disabled ? "MOUSE FREE" :
             pointer->controller ? "AUTO LOCK ON" : "MOUSE LOCKED");
}

static void take_controller(MapPointer *pointer, MenuPointer *cursor) {
    if (pointer->controller) return;
    pointer->controller=1;
    cursor->pad=1;
    cursor->valid=0;
    ui_pointer_cancel();
}

// Only the two map handlers consume these one-frame requests. Equal
// directions never stack. Opposing inputs cancel across devices.
static void sample_camera(const GamePad *pads,const Uint8 *k,int block_s) {
    int left=k[SDL_SCANCODE_A]?UI_PAN_FULL:0, right=k[SDL_SCANCODE_D]?UI_PAN_FULL:0;
    int up=k[SDL_SCANCODE_W]?UI_PAN_FULL:0, down=!block_s && k[SDL_SCANCODE_S]?UI_PAN_FULL:0;
    for (int i=0;i<4;i++) {
        const GamePad *p=&pads[i];
        if (!p->device || pad_modifier(p)) continue;
        int x=p->camera[0],y=p->camera[1];
        if (-x>left) left=-x;
        if (x>right) right=x;
        if (-y>up) up=-y;
        if (y>down) down=y;
    }
    ui_pan_x=right && left?0:right-left;
    ui_pan_y=down && up?0:down-up;
}

// Mouse motion uses unscaled relative deltas to distinguish even a single
// physical pixel from zero-delta messages on a focus or display change.
static int mouse_activity(MapPointer *pointer, MenuPointer *cursor,
                          SDL_Window *win, const SDL_Event *e) {
    if (e->type!=SDL_MOUSEMOTION && e->type!=SDL_MOUSEBUTTONDOWN &&
        e->type!=SDL_MOUSEWHEEL) return 0;
    if (!map_input_enabled(win)) return 0;
    if (pointer->controller && e->type==SDL_MOUSEMOTION &&
        !e->motion.xrel && !e->motion.yrel) return 0;
    if(e->type==SDL_MOUSEWHEEL && !scroll_vertical(&e->wheel))return 0;
    pointer->controller=0;
    menu_pointer_event(cursor,e);
    return 1;
}

static void take_shot(const Options *o, uint32_t frame, const uint32_t *hd_buf,
                      int hd_scale, int drew_plain) {
    char path[1300], name[64];
    snprintf(name,sizeof name,"ogre_shot_%06u.png",frame);
    paths_user_file(path,sizeof path,name);
    if (!hd49_optional_ok(path)) {
        osd_show("SCREENSHOT PATH BLOCKED");
        return;
    }
    if (ui_margin) view_save(path,hd_buf && !drew_plain ? hd_buf : wide_center(),
                             hd_buf && !drew_plain ? hd_scale : 1);
    else if (o->hd_font && hd_buf) write_png(path,hd_buf,256*hd_scale,224*hd_scale);
    else write_png(path,wide_center(),256,224);
    fprintf(stderr,"screenshot -> %s\n",path);
}

int frontend_run(const Options *o) {
    int scale = o->scale;
    uint32_t last_sram = sram_sum();
    int save_warned=0,backup_warned=0;
    char state_path[1200];
    snprintf(state_path, sizeof state_path, "%s/ogre.state", paths_user());
    // Keep tracking button releases while unfocused. Background input
    // never acts on the game, its saves, or its window settings.
#ifdef _WIN32
    // Request actual monitor pixels instead of a DPI-virtualized surface.
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS","permonitorv2");
#endif
#if DESKTOP_MAC
    // Let SDL translate the gesture, including both edges of the click.
    SDL_SetHint("SDL_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK","1");
#endif
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SCALING,"0");
    // Use physical positions, then swap A/B only for Xbox and PlayStation.
    SDL_SetHint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS","0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        hardware_error(NULL,"Cannot start video. Check that a desktop display is available and update its driver. Then start the game in Safe Mode.");
        SDL_Quit();
        return 1;
    }
    int pad_ready=SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)==0;
    PauseMenu menu={0};
    if (o->safe_mode || o->reset_settings) {
        pm_defaults(&menu);
        if (o->safe_mode) {
            menu.temporary=1;
            menu.widescreen=0;
        }
    } else pm_init(&menu);
    int width=256*scale, height=224*scale;
    Uint32 win_flags=SDL_WINDOW_RESIZABLE;
    // Render to the available backing pixels. Mouse input stays in SDL's
    // logical coordinates, including when moving between scaled monitors.
    if((DESKTOP_MAC || DESKTOP_LINUX) && !o->safe_mode) win_flags|=SDL_WINDOW_ALLOW_HIGHDPI;
    if (!o->explicit_scale) {
        SDL_Rect area;
        if (!SDL_GetDisplayUsableBounds(0,&area)) {
            if (menu.window_w && menu.window_h) {
                width=menu.window_w;
                height=menu.window_h;
            }
            if (area.w>=276) width=pm_bound(width,256,area.w-20);
            if (area.h>=272) height=pm_bound(height,224,area.h-48);
        }
        if (menu.maximized) win_flags|=SDL_WINDOW_MAXIMIZED;
    }
    SDL_Window *win = SDL_CreateWindow("Ogre Battle: The March of the Black Queen", SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED, width, height,win_flags);
    if (!win) {
        fprintf(stderr, "Cannot create game window: %s\n", SDL_GetError());
        hardware_error(NULL,"Cannot open a game window. Try Safe Mode for a smaller window and default display settings.");
        SDL_Quit();
        return 1;
    }
    SDL_Texture *tex=NULL;
    SDL_Renderer *ren=hardware_renderer(win,o->safe_mode,&tex);
    if (!ren) {
        hardware_error(win,"Cannot draw the game with either display driver. Close graphics overlays, check your video driver and try a local desktop session.");
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    if (o->reset_settings) {
        menu.changed=1;
        pm_store(&menu);
        if (menu.changed) {
            hardware_error(win,"Cannot reset HD settings. Check free disk space and write access to hd-settings.ini, or use Safe Mode to try temporary defaults.");
            SDL_DestroyTexture(tex);
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return 1;
        }
    }
    int video_error = 0;
    int hd_limit=8;
    int hd_scale = 0;           // output scale of the HD texture (0 = no HD texture yet)
    uint32_t *hd_buf = NULL;
    SDL_AudioSpec want = {0}, have;
    want.freq = 32000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
    // Font choice cannot affect sound delivery. Both renderers use the
    // protected output queue, including when HD initialization fails.
    output_init(&want,1);
    SDL_AudioDeviceID adev = open_output(&want,&have);
    Uint32 last_attempt=SDL_GetTicks();
    unsigned removed=0,reconnected=0;
    OutputStats closed_stats={0};
    // Start playback only after ~4 blocks of real audio are present.
    // SDL pulls 512 stereo samples at a time, the game produces ~532 per frame.
    static MenuAudio audio_preview;
    if(adev)menu_audio_init(&audio_preview);
    int priming = 1;
    uint32_t gaps = 0, low = 0, late = 0, errors = 0, full = 0;
    uint32_t active=0, presented=0, blocks=0, menus=0, wheel_events=0, menu_extra=0;
    double max_menu_ms=0, max_audio_ms=0, last_audio=0;
    unsigned gap_block=0;
    double gap_ms=0;
    double max_hd_ms = 0, max_frame_ms = 0;
    if (pad_ready && !o->safe_mode) {
        // optional community mappings for unusual pads
        char p[2048];
        char *base = SDL_GetBasePath();
#ifdef OGRE_PLAYER
        if (base && !o->no_mods && SDL_snprintf(p,sizeof p,"%sgamecontrollerdb.txt",base)<(int)sizeof p)
            SDL_GameControllerAddMappingsFromFile(p);
        SDL_free(base);
#else
        snprintf(p, sizeof p, "%sgamecontrollerdb.txt", base ? base : "");
        if (base) SDL_free(base);
        if (SDL_GameControllerAddMappingsFromFile(p) < 0) SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
#endif
    }
    GamePad pads[4] = {0};
    PadGuide guide={.owner=-1};
    GuideKey guide_key={0};
    DisplayHint hint={.last=-1};
    StatusNotice notice={0};
    apu_opening_end(0);
    title_reset_input();
    guide_opening=!o->load_state;
    int device_count=pad_ready?SDL_NumJoysticks():-1;
    for (int i=0;i<device_count;i++) pad_open(pads,i);
    hardware_report(o,ren,adev,&have,device_count,pads);
    if (sram_backup_failed()) {
        hd49_note("Campaign backup failed at startup. Check backup folder and free space.");
        osd_show("BACKUP FAILED / CHECK DISK");
        backup_warned=1;
    }

    uint64_t freq = SDL_GetPerformanceFrequency();
    double frame_t = (double)freq / 60.0988;
    double next = (double)SDL_GetPerformanceCounter();
    int running = 1, fullscreen = 0;
    int foreground=1;
    int auto_stopped=0;
    Uint8 suspended_keys[SDL_NUM_SCANCODES]={0};
    int held_menu_trigger=0;
    uint32_t last_check=0;
    Pacing pace = {0};
    MapPointer pointer = {0};
    ScrollInput game_scroll={0};
    MenuPointer cursor = {0};
    RenameUI rename_ui = {0};
    WideView view = {0};
    view.disabled=!menu.widescreen;
    pointer.disabled=!menu.mouse_lock;
    if (menu.fullscreen) toggle_fullscreen(win,&fullscreen,&view,&pointer);
    SDL_Texture *plain_map=NULL;
    SDL_Texture *sword=make_sword(ren);
    int drew_plain=0;
    int was_quiet = 0;
    int block_s = 0;
    // F8 can re-enable the sides behind a paused guide. Keep them from
    // the same frame even when presenting only the original viewport.
    wide_capture = 1;
    uint32_t frame = 0;
    while (running) {
        hd49_checkpoint(frame);
        double started = (double)SDL_GetPerformanceCounter();
        int loaded = 0;
        const int was_paused=pace.paused;
        const int was_guide=pace.guide_open && !menu.open;
        // SDL can emit a neutral trigger before its removal event.
        const SDL_JoystickID held_owner=guide.owner;
        int interrupted=0;
        double step = frame_t;
        SDL_Event ev;
        uint64_t previous_use=cursor.last_use;
        unsigned actions=0;
        int modal=menu.open;
        int esc_toggled=0;
        int initial_page=menu.open?menu.page:-1,initial_row=menu.row;
        menu.history_gate=HISTORY_READY;
        int reconnect=0;
        rename_scan(&rename_ui);
        int focus_id=rename_ui.focus ? rename_ui.card.id : -1;
        while (SDL_PollEvent(&ev)) {
            if (ev.type==SDL_AUDIODEVICEREMOVED || ev.type==SDL_AUDIODEVICEADDED) {
                // REMOVED identifies an open device. ADDED carries an
                // index instead. Leave a working output and all mics alone.
                if (ev.adevice.iscapture) continue;
                if (ev.type==SDL_AUDIODEVICEREMOVED && adev && ev.adevice.which==adev) {
                    SDL_PauseAudioDevice(adev,1);
                    output_clear(adev);
                    closed_stats=output_stats(adev);
                    SDL_CloseAudioDevice(adev);
                    adev=0;
                    removed++;
                    reconnect=1;
                    audio_preview.cursor=audio_preview.length;
                    audio_preview.pending=menu.preview_fx=0;
                } else if (ev.type==SDL_AUDIODEVICEADDED && !adev) reconnect=1;
                continue;
            }
            // Alt-Tab out and back can fit in the same SDL poll. Focus
            // getters report the final state, even for intervening events.
            if (ev.type==SDL_WINDOWEVENT) {
                if (ev.window.event==SDL_WINDOWEVENT_FOCUS_LOST ||
                    ev.window.event==SDL_WINDOWEVENT_MINIMIZED) {
                    foreground=0;
                    interrupted=1;
                    guide_key_reset(&guide_key);
                    ui_pointer_cancel();
                    menu.drag=0;
                }
                // Restoring a window does not give it keyboard focus.
                if (ev.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) foreground=1;
            }
            int active_event=foreground && game_focused(win);
            if (ev.type==SDL_CONTROLLERDEVICEREMOVED && ev.cdevice.which==held_owner)
                interrupted=1;
            int pad_input=pad_event(pads,&ev,&actions);
            if (!active_event) {
                actions=0;
                for (int i=0;i<4;i++) pad_suspend(&pads[i]);
                if (ev.type==SDL_WINDOWEVENT || ev.type==SDL_KEYDOWN)
                    memcpy(suspended_keys,SDL_GetKeyboardState(NULL),sizeof suspended_keys);
                if (ev.type==SDL_KEYDOWN || ev.type==SDL_TEXTINPUT ||
                    ev.type==SDL_MOUSEBUTTONDOWN || ev.type==SDL_MOUSEMOTION ||
                    ev.type==SDL_MOUSEWHEEL) continue;
            } else if (ev.type==SDL_KEYDOWN && (unsigned)ev.key.keysym.scancode<SDL_NUM_SCANCODES) {
                // A fresh press after focus returns supersedes the held
                // snapshot, even when the up/down pair arrived together.
                if (ev.key.repeat && suspended_keys[ev.key.keysym.scancode]) continue;
                suspended_keys[ev.key.keysym.scancode]=0;
            } else if (pad_input) {
                hint.last=ev.type==SDL_CONTROLLERAXISMOTION ? ev.caxis.which : ev.cbutton.which;
                take_controller(&pointer,&cursor);
                if (ev.type==SDL_CONTROLLERAXISMOTION && ev.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT)
                    guide.owner=ev.caxis.which;
            }
            if(ev.type==SDL_KEYDOWN &&
               !desktop_keydown(&ev.key,suspended_keys,rename_ui.typing || rename_active()))continue;
            if(ev.type==SDL_TEXTINPUT && (SDL_GetModState()&(KMOD_GUI|KMOD_CTRL)) &&
               !(SDL_GetModState()&(KMOD_MODE|KMOD_ALT)))continue;
            // Leave auxiliary mouse buttons entirely to the user.
            if((ev.type==SDL_MOUSEBUTTONDOWN || ev.type==SDL_MOUSEBUTTONUP) &&
               ev.button.button>SDL_BUTTON_RIGHT) continue;
            int mouse=mouse_activity(&pointer,&cursor,win,&ev);
            if (mouse || (ev.type==SDL_KEYDOWN && !ev.key.repeat)) hint.last=-1;
            // Escape has priority over text entry and either held guide.
            if (ev.type==SDL_KEYDOWN && ev.key.keysym.sym==SDLK_ESCAPE) {
                if(!ev.key.repeat) {
                    if(menu.open)pm_go(&menu,PM_BACK);
                    else pm_toggle(&menu,guide_page(focus_id)|(pace.paused?GUIDE_PAUSED:0));
                    guide_key_reset(&guide_key);
                    esc_toggled=1;
                    modal=1;
                }
                continue;
            }
            if (modal && ev.type!=SDL_QUIT && ev.type!=SDL_WINDOWEVENT &&
                ev.type!=SDL_RENDER_DEVICE_RESET && ev.type!=SDL_RENDER_TARGETS_RESET &&
                !(ev.type==SDL_KEYDOWN && (ev.key.keysym.sym==SDLK_F6 ||
                  ev.key.keysym.sym==SDLK_F8 || ev.key.keysym.sym==SDLK_F11))) {
                if(menu.open && game_focused(win)) {
                    if(ev.type==SDL_MOUSEWHEEL) {
                        wheel_events++;
                        // Keyboard entry and display changes need not send a
                        // motion event. Use the sword's logical coordinates.
                        if(mouse)pm_item_pointer(&menu,cursor.x,cursor.y);
                    }
                    pm_event(&menu,&ev,mouse);
                }
                continue;
            }
            if (!modal && guide_key_event(&guide_key,&ev,game_focused(win),
                                rename_ui.typing || rename_active(),pace.paused,
                                guide_active(&guide,pads)!=NULL)) continue;
            if (!modal && rename_event(&rename_ui,&ev,mouse,!pace.paused && game_focused(win))) continue;
            if (ev.type == SDL_QUIT) running = 0;
            else if (ev.type==SDL_KEYDOWN && !ev.key.repeat && pm_keynum(ev.key.keysym.sym) &&
                     !rename_ui.typing && !rename_active() && !(ev.key.keysym.mod&(KMOD_CTRL|KMOD_ALT|KMOD_GUI)))
                pm_rate(&menu,pm_keynum(ev.key.keysym.sym));
            else if (ev.type == SDL_KEYDOWN && !ev.key.repeat && ev.key.keysym.sym == SDLK_F6) {
                toggle_mouse(&pointer,&cursor,win);
            } else if (ev.type==SDL_KEYDOWN && !ev.key.repeat && ev.key.keysym.sym==SDLK_F8) {
                toggle_wide(&view);
            } else if (ev.type == SDL_RENDER_DEVICE_RESET || ev.type == SDL_RENDER_TARGETS_RESET) {
                pm_drop(&menu);
                guide_drop(&guide);
                gd_drop(&notice.image);
                hint_drop(&hint);
                rename_drop(&rename_ui);
                if (ev.type==SDL_RENDER_DEVICE_RESET) {
                    // A device reset invalidates every texture, including
                    // streaming ones. Recreate at the next draw's scale.
                    if (tex) SDL_DestroyTexture(tex);
                    tex=NULL;
                    if (plain_map) SDL_DestroyTexture(plain_map);
                    plain_map=NULL;
                    if (view.sides) SDL_DestroyTexture(view.sides);
                    view.sides=NULL;
                    SDL_DestroyTexture(sword);
                    sword=make_sword(ren);
                }
                view.refresh = 1;
                view.retry = 0;
            } else if (ev.type == SDL_WINDOWEVENT &&
                       (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                        ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
                        ev.window.event == SDL_WINDOWEVENT_MOVED ||
#if SDL_VERSION_ATLEAST(2,0,18)
                        ev.window.event == SDL_WINDOWEVENT_DISPLAY_CHANGED ||
#endif
                        ev.window.event == SDL_WINDOWEVENT_LEAVE ||
                        ev.window.event == SDL_WINDOWEVENT_MINIMIZED ||
                        ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                        ev.window.event == SDL_WINDOWEVENT_MAXIMIZED ||
                        ev.window.event == SDL_WINDOWEVENT_RESTORED)) {
                // Mouse-up may be delivered to another application. Stop
                // slider and scroll-bar drags before accepting motion again.
                menu.drag=0;
                menu.wheel=menu.items.place_wheel=0;
                game_scroll=menu.wheel_steps=(ScrollInput){0};
                view.refresh = 1;
                pointer.dirty = 1;
                cursor.valid=0;
                if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
                    ev.window.event == SDL_WINDOWEVENT_MINIMIZED) map_release(&pointer, win);
                ui_pointer_leave();
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat && ev.key.keysym.sym == SDLK_F11) {
                toggle_fullscreen(win,&fullscreen,&view,&pointer);
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat && ev.key.keysym.sym == SDLK_F12) {
                take_shot(o,frame,hd_buf,hd_scale,drew_plain);
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat &&
                       ev.key.keysym.sym == SDLK_F5) {
                if (ev.key.keysym.scancode==SDL_SCANCODE_S) block_s=1;
                if(!pm_history_claim(&menu))continue;
                osd_show(history_save() ? "STATE SAVED" : "STATE SAVE FAILED");
                fprintf(stderr, "save state -> %s\n", state_path);
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat &&
                       ev.key.keysym.sym == SDLK_F7) {
                if(!pm_history_claim(&menu))continue;
                osd_show((loaded |= history_load(0)) ? "STATE LOADED" : "NO STATE TO LOAD");
            } else if (ev.type == SDL_MOUSEMOTION) {
                // logical-size rendering gives us SNES screen coordinates directly
                if (mouse && !pace.paused)
                    ui_mouse_move(ev.motion.x-ui_margin, ev.motion.y);
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat && ev.key.keysym.sym == SDLK_p) {
                pace_toggle_pause(&pace);
            } else if (mouse && ev.type == SDL_MOUSEBUTTONDOWN && !pace.paused &&
                       (unsigned)ev.button.x < 256u+2*ui_margin && (unsigned)ev.button.y < 224 &&
                       (ui_map_active() || ui_destination_active() || (unsigned)(ev.button.x-ui_margin)<256 ||
                        (guide_page(-1)&GUIDE_OVERVIEW) ||
                        ui_editor_hit(ev.button.x-ui_margin, ev.button.y) ||
                        (ev.button.button==SDL_BUTTON_RIGHT && (view.battlefield || ui_world_active || ui_editor_active))) &&
                       (ev.button.button == SDL_BUTTON_LEFT || ev.button.button == SDL_BUTTON_RIGHT ||
                        ev.button.button == SDL_BUTTON_MIDDLE)) {
                if(title_request_skip())continue;
                ui_mouse_move(ev.button.x-ui_margin, ev.button.y);
                ui_mouse_click(ev.button.x-ui_margin, ev.button.y,
                               ev.button.button == SDL_BUTTON_RIGHT    ? UI_CLICK_RIGHT
                               : ev.button.button == SDL_BUTTON_MIDDLE ? UI_CLICK_MIDDLE
                                                                       : UI_CLICK_LEFT);
            } else if (ev.type == SDL_MOUSEWHEEL) {
                int mx,my;
                if (mouse && !pace.paused &&
                    (view.battlefield || ui_world_active || ui_editor_active ||
                     !ui_mouse_pos(&mx,&my) || (unsigned)mx<256)) {
                    int steps=scroll_ticks(&game_scroll,&ev.wheel,guide_live&GUIDE_PAGE_MASK);
                    if(steps)ui_mouse_wheel(steps);
                }
            }
        }
        foreground=game_focused(win);
        if (!foreground) guide_key_reset(&guide_key);
        else if (guide_key.pending) guide_key_tick(&guide_key,SDL_GetTicks());
        // Some backends can report a key as still down after Alt-Tab.
        // Suppress just those keys until release. Leave other keys live.
        const Uint8 *raw_keys=SDL_GetKeyboardState(NULL);
        Uint8 k[SDL_NUM_SCANCODES];
        for (int i=0;i<SDL_NUM_SCANCODES;i++) {
            if (!foreground || !raw_keys[i]) suspended_keys[i]=raw_keys[i];
            k[i]=raw_keys[i] && !suspended_keys[i];
        }
        if (!k[SDL_SCANCODE_S]) block_s=0;
        uint16_t j = 0;
        if (k[SDL_SCANCODE_Z]) j |= 0x8000;      // B
        if (k[SDL_SCANCODE_F]) j |= 0x4000;      // Y
        if (k[SDL_SCANCODE_RSHIFT] || k[SDL_SCANCODE_BACKSPACE]) j |= 0x2000; // Select
        if (k[SDL_SCANCODE_RETURN] || k[SDL_SCANCODE_KP_ENTER]) j |= 0x1000; // Start
        if (k[SDL_SCANCODE_UP]) j |= 0x0800;
        if (k[SDL_SCANCODE_DOWN]) j |= 0x0400;
        if (k[SDL_SCANCODE_LEFT]) j |= 0x0200;
        if (k[SDL_SCANCODE_RIGHT]) j |= 0x0100;
        if (k[SDL_SCANCODE_X]) j |= 0x0080;      // A
        if (k[SDL_SCANCODE_R]) j |= 0x0040;      // X
        if (k[SDL_SCANCODE_Q]) j |= 0x0020;      // L
        if (k[SDL_SCANCODE_E]) j |= 0x0010;      // R
        if (rename_ui.typing || rename_active()) j &= 0x0f00;
        uint16_t keys=j, pad_joy=0;
        for (int i=0; i<4; i++)
            if (pad_read(&pads[i],&pad_joy,&actions) && game_focused(win)) {
                hint.last=pads[i].id;
                take_controller(&pointer,&cursor);
            }
        if (!game_focused(win)) {
            // Sampling is still necessary for disconnects and release
            // edges. Consume held buttons until released on their own pad.
            for (int i=0;i<4;i++) pad_suspend(&pads[i]);
            j=pad_joy=0;
            actions=0;
            menu.drag=0;
        }
        j|=pad_joy;
        if((actions&PAD_MENU) && !esc_toggled && game_focused(win)) {
            pm_toggle(&menu,guide_page(focus_id)|(pace.paused?GUIDE_PAUSED:0));
            guide_key_reset(&guide_key);
            modal=1;
        }
        int was_classes=menu.page==PM_CLASSES;
        // Drain on every frame so gameplay, focus changes and page
        // switches cannot leave an old tap for the next menu.
        uint16_t taps=0;
        for(int i=0;i<4;i++)taps|=pad_take_menu_taps(&pads[i]);
        int stable=!interrupted && menu.page==initial_page;
        // Keyboard and mouse events have already been processed. Never
        // let a simultaneous controller confirm follow a moved selection
        // into a different page, out of pause or onto a save/quit choice.
        if((menu.page==PM_HOME || menu.page==PM_SAVE || menu.page==PM_QUIT) &&
           menu.row!=initial_row)stable=0;
        int accept=stable && menu.open && !(actions&PAD_MENU) && !esc_toggled && game_focused(win);
        pm_pad_edges(&menu,pad_joy,taps,accept);
        if(modal) {
            held_menu_trigger=1;
            if(menu.open && (actions&PAD_RATE) && menu.page==PM_SPEED) pm_flip(&menu,1);
            if(menu.open && (actions&PAD_RATE) && was_classes && menu.page==PM_CLASSES &&
               !(actions&PAD_MENU) && !esc_toggled)pm_day_toggle(&menu);
            actions=0;
        }
        if(menu.quit) running=0;
        if(menu.load) {loaded=1;menu.load=0;}
        if((actions&PAD_RATE) && !rename_active() && !rename_ui.typing && game_focused(win))
            pm_rate(&menu,0);
        // Decide what to display before advancing the game. Switching devices
        // or releasing just one of two holds must never run a frame in between.
        const GamePad *show=guide_active(&guide,pads);
        if(!show) held_menu_trigger=0;
        if (held_menu_trigger || (guide_key.open && hint.last<0)) show=NULL;
        pace.guide_open=menu.open || (foreground && (show || guide_key.open));
        // A lost guide hold is not an intentional release. Preserve the
        // pause across both a real absence and a rapid Alt-Tab round trip.
        if (was_guide && (interrupted || !foreground) && !pace.guide_open)
            pace.paused=1;
        if (!foreground && !auto_stopped) ui_pointer_cancel();
        auto_stopped=!foreground;
        j=guide_key_pad(&guide_key,j,modal || pace.guide_open);
        // The guide freezes the game. Send the legacy Select press once,
        // when that pad releases the modifier. Never carry it through
        // another shortcut, focus change, state load or pause menu.
        if (modal || loaded || pace.paused || guide_key.open || !game_focused(win) ||
            (actions & ~PAD_SELECT)) {
            for (int i=0;i<4;i++) pads[i].select_pending=0;
        } else if ((actions & PAD_SELECT) && !pace.guide_open) {
            j |= 0x2000;
        }
        if ((keys&j) && previous_use==cursor.last_use) cursor.pad=1; // keyboard keeps the lock
        if (rename_active()) actions &= PAD_WHILE_RENAMING;
        if(!modal) j=rename_pad(&rename_ui,j,!loaded && !pace.paused && game_focused(win));
        // Both shoulders together are ambiguous. Do not load and then
        // immediately save the old state back into the newest slot.
        unsigned history_action=actions & (PAD_LOAD|PAD_SAVE);
        if(history_action==PAD_LOAD && pm_history_claim(&menu))
            osd_show((loaded |= history_load(0)) ? "STATE LOADED" : "NO STATE TO LOAD");
        if(history_action==PAD_SAVE && pm_history_claim(&menu))
            osd_show(history_save() ? "STATE SAVED" : "STATE SAVE FAILED");
        if (actions & PAD_FULL) toggle_fullscreen(win,&fullscreen,&view,&pointer);
        if (actions & PAD_WIDE) toggle_wide(&view);
        // Controller takeover is temporary. Only F6 changes the saved lock.
        if (menu.fullscreen!=fullscreen || menu.widescreen!=(!view.disabled) ||
            menu.mouse_lock!=(!pointer.disabled)) {
            menu.fullscreen=fullscreen;
            menu.widescreen=!view.disabled;
            menu.mouse_lock=!pointer.disabled;
            menu.changed=1;
            pm_store(&menu);
        }
        if (!fullscreen && !o->explicit_scale && (view.refresh || !running || !frame))
            remember_window(&menu,win);
        if (actions & PAD_PAUSE) pace_toggle_pause(&pace);
        if (was_paused && !pace.paused) osd_clear();
        if ((j & 0x0c00) == 0x0c00) j &= ~0x0c00;
        if ((j & 0x0300) == 0x0300) j &= ~0x0300;
        int from_history=loaded;
        if (rename_ui.open && !loaded && foreground && pace_runs_frame(&pace) && running) {
            if (rename_begin(rename_ui.card.id)) { loaded=1; osd_clear(); }
            else osd_show(names_read_only()?"CHECK NAME FILE":"RENAME UNAVAILABLE");
        }
        rename_ui.open=0;
        if (rename_done()) {
            rename_return();
            loaded=1;
        }
        if (loaded) {
            if (!guide_key.open) guide_key_reset(&guide_key);
            j=0;
            rename_ui.blocked=1;
            rename_ui.focus=0;
            rename_ui.painted=-1;
            view.refresh=1;
            cursor.valid=0;
        }

        if (loaded || (modal && !menu.open)) {
            apu_opening_end(!loaded && running);
            if(loaded)title_reset_input();
            else title_menu_closed();
        }
        if (loaded) { ui_map_reset(); view.battlefield=0; }
        const int stopped=!running || auto_stopped || !pace_runs_frame(&pace);
        if(loaded || modal || stopped || pointer.controller)game_scroll=(ScrollInput){0};
        if(!foreground || pointer.controller) {
            menu.wheel_steps=(ScrollInput){0};
            menu.wheel=menu.items.place_wheel=0;
        }
        if (stopped && from_history) history_restore_view();
        if (loaded || !running || stopped || !map_input_enabled(win)) ui_pointer_leave();
        // ESC pauses simulation but keeps the current soundtrack and
        // the SDL queue running. Guide-only and manual pauses stay silent.
        int quiet=stopped && !(menu.open && running);
        // A newly selected default output may become available later
        // without an ADDED event. Retry infrequently while disconnected.
        if (running && !adev && (reconnect || SDL_GetTicks()-last_attempt>=5000u)) {
            adev=open_output(&want,&have);
            last_attempt=SDL_GetTicks();
            if (adev) {
                reconnected++;
                if (!audio_preview.length) menu_audio_init(&audio_preview);
                priming=1;
                last_audio=0;
            }
        }
        if(!adev || !menu.open || menu.page!=PM_SOUNDS) {
            audio_preview.cursor=audio_preview.length;
            audio_preview.pending=menu.preview_fx=0;
        }
        if (loaded || quiet != was_quiet) {
            was_quiet = quiet;
            if (adev) {
                SDL_PauseAudioDevice(adev, 1);
                output_clear(adev);
                priming = 1; last_audio=0;
            }
            next = (double)SDL_GetPerformanceCounter();
        }

        if (!stopped) {
            active++;
            if((j&0xf0f0) && title_request_skip()) {
                // Holding confirm to skip a demo must not choose New Game.
                guide_key.consumed|=j;
                j=0;
            }
            int scene=pm_scene();
            int batch=pace_batch(&pace,scene?menu.values[scene+1]:1);
            apu_playback(batch,menu.values[0],menu.values[1]);
            // The screen only consumes the last image in a speed batch.
            // Advance every game tick, including mapping, input and audio.
            // Avoid painting pixels that the next tick would overwrite.
            for(int sub=0;sub<batch;sub++) {
                // Keep held bits continuous. Pulsing them to slow the pointer
                // would turn one hold into repeated fresh button presses.
                ui_begin_tick(sub,batch);
                g_joy[0] = j;
                // Keep the camera separate from cursor directions and typed names.
                if (!modal && !loaded && game_focused(win) && !rename_ui.typing && !rename_active() &&
                    !(SDL_GetModState() & (KMOD_CTRL|KMOD_ALT|KMOD_GUI)))
                    sample_camera(pads,k,block_s);
                // Apply a resize before drawing the HUD and projecting input.
                if ((view.refresh || !frame) && view_update(&view,ren)) cursor.valid=0;
                g_ppu_skip_render = sub+1 < batch;
                run_frame();
                ui_end_frame();

                frame++;
            }
        }
        int protected_before_draw=0;
        if (!quiet) {
            static int16_t abuf[2*(OUTPUT_SPARE+2048+540)];
            int n=menu.open ? (adev ? menu_audio_block(&audio_preview,&menu,abuf):0)
                            : apu_take_samples(abuf,2048);
            if (adev) {
                int queued=(int)(output_depth(adev)/4);
                double now=(double)SDL_GetPerformanceCounter();
                double interval=last_audio ? (now-last_audio)*1000.0/freq : 0;
                last_audio=now;
                if(interval>max_audio_ms)max_audio_ms=interval;
                if(!priming) {
                    if(queued<have.samples)low++;
                    if(!queued) {
                        gaps++;
                        if(interval>gap_ms){gap_ms=interval;gap_block=blocks+1;}
                    }
                    // A low reading between device pulls is not an underrun.
                    // Keep playback live and catch up without bypassing a draw.
                    // Do not count an already late deadline twice.
                    if(queued>=have.samples || next+frame_t>=now)
                        step*=pace_audio_step(queued,have.samples);
                    if(menu.open && queued<have.samples) {
                        // The paused driver runs on the device clock, even
                        // when wheel redraws take longer than a game tick.
                        int balance=output_balance(adev);
                        if(balance+n<2*have.samples) {
                            // A combat stall can leave a sizeable already-heard
                            // prefix. Only advance over confirmed matches. Stop
                            // immediately if a volume change or a new cue differs.
                            int verified=0;
                            while(balance+n<1536) {
                                int end=n < -balance ? n : -balance;
                                if(end>verified && !output_heard_prefix(adev,abuf+2*verified,
                                                                      verified,end-verified))break;
                                verified=end;
                                n+=menu_audio_block(&audio_preview,&menu,abuf+2*n);
                                menu_extra++;
                            }
                            next=now;step=frame_t;
                        }
                    }
                    // Once recovered, do not turn catch-up time into a
                    // longer sound-effect queue.
                    if(queued>=2048 && next+frame_t<now)next=now-frame_t;
                    if(queued>=3584) {
                        // Apply backpressure after presenting and before polling
                        // the next input. Never wait on the current input.
                        step=frame_t*1.5;
                        if(next<now)next=now;
                    }
                }
                if(output_queue(adev,abuf,n*4)) {
                    errors++;
                    if(queued+n>16384)full++;
                } else {
                    blocks++;
                    if(priming && queued+n>=2048) {
                        SDL_PauseAudioDevice(adev,0);
                        priming=0;
                    }
                }
            }
        }
        // New effects may have invalidated the continuation at the last
        // write. Protect a low queue before a potentially slow presentation.
        if(adev && !quiet && !menu.open && !priming &&
           output_needs_reserve(adev,2048)) {
            protect_game_audio(adev);
            protected_before_draw=1;
        }
        // Precompute before a potentially expensive wheel redraw. Include
        // the current slider cue without advancing its live cursor twice.
        if(adev && menu.open && !quiet &&
           output_needs_reserve(adev,OUTPUT_MENU_SPARE)) {
            int16_t spare[2*OUTPUT_MENU_SPARE];
            int count=apu_reserve(spare,OUTPUT_MENU_SPARE);
            if(count && (audio_preview.pending || audio_preview.cursor<audio_preview.length)) {
                MenuAudio copy=audio_preview;
                menu_mix_cue(&copy,menu.values[1],spare,count);
            }
            output_reserve(adev,spare,count);
        }
        int previous_margin=ui_margin;
        if(view_update(&view,ren)) {
            if (stopped && previous_margin!=ui_margin) wide_repaint_map();
            cursor.valid=0;
        }
        if(ui_target_failed) { osd_show("TARGET OUT OF REACH"); ui_target_failed=0; }
        // Even while paused, follow device changes and the manual F6 preference.
        map_sync(&pointer,win,ren,running && game_focused(win));
        {
            double draw_start = (double)SDL_GetPerformanceCounter();
            static uint32_t shown[256 * 224];
            ui_find_list_hand(wide_center());
            menu_pointer_prepare(&cursor,ren,pointer.active && sword,stopped,
                                 SDL_GetPerformanceCounter(),freq);
            memcpy(shown, wide_center(), sizeof shown);
            ui_pointer_cover(shown,NULL);
            // Avoid generating and uploading a 14 MiB HD texture for an
            // unchanged nearest-neighbor map with no font cells.
            const HdCell *cells;
            drew_plain = ui_margin && o->hd_font && !ppu_hd_cells(&cells);
            if (drew_plain && !plain_map) {
                plain_map=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,256,224);
                if(!plain_map) drew_plain=0;
            }
            if(!o->hd_font) ui_draw_overlay(shown);
            if (drew_plain) {
                ui_hd_overlay(shown,1);
                video_error = SDL_UpdateTexture(plain_map,NULL,shown,256*4) != 0;
            } else if (o->hd_font) {
                // HD font: the picture is made at the output scale (whole multiples of 256x224 of the window)
                int ow, oh;
                if (SDL_GetRendererOutputSize(ren, &ow, &oh) != 0) ow = 256 * scale;
                int s = pm_bound((ow + 128) / 256,1,hd_limit);
                if (!tex || s != hd_scale) {
                    if(tex)SDL_DestroyTexture(tex);
                    free(hd_buf);
                    s=hardware_hd_texture(ren,&tex,&hd_buf,s,&hd_limit);
                    if (!s) {
                        fprintf(stderr, "HD texture allocation failed: %s\n", SDL_GetError());
                        video_error = 1;
                        break;
                    }
                    hd_scale = s;
                }
                hdfont_render(shown, s, hd_buf);
                ui_hd_overlay(hd_buf,s);
                video_error = SDL_UpdateTexture(tex, NULL, hd_buf, 256 * s * 4) != 0;
            } else {
                void *pix; int pitch;
                if (!tex) tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,256,224);
                if (!tex) {
                    fprintf(stderr,"Cannot restore game texture: %s\n",SDL_GetError());
                    video_error=1;
                    break;
                }
                if (!SDL_LockTexture(tex, NULL, &pix, &pitch)) {
                    for (int y = 0; y < 224; y++)
                        memcpy((uint8_t *)pix + y * pitch, shown + y * 256, 256 * 4);
                    SDL_UnlockTexture(tex);
                } else {
                    video_error = SDL_UpdateTexture(tex, NULL, shown, 256 * 4) != 0;
                }
            }
            if (video_error) {
                fprintf(stderr, "Cannot update game texture: %s\n", SDL_GetError());
                break;
            }
            SDL_RenderClear(ren);
            view_draw(&view,ren,drew_plain?plain_map:tex);
            if(!menu.open) rename_draw(&rename_ui,ren,&cursor,hint_type(&hint,pads));
            int scene=!menu.open && !pace.guide_open?pm_scene():0;
            if(scene) pm_speed_badge(&menu,ren,scene);
            if (!menu.open && !pace.guide_open) notice_present(&notice,ren,osd_status(pace.paused),ui_margin,scene);
            if (guide_opening && !menu.open) hint_present(&hint,ren,pads,ui_margin);
            // Display only. Save states, F12 and the emulated frame stay clean.
            if (running && menu.open) {
                pm_draw(&menu,ren,hint_type(&hint,pads));
                if(!cursor.pad && pointer.active) ui_pointer_choose(cursor.x-ui_margin,cursor.y,1,1,1,0);
            } else if (running && pace.guide_open) {
                int focus=rename_ui.focus ? rename_ui.card.id : -1;
                // Show the explicit pause setting that will survive release.
                int ctx=guide_page(focus)|(pace.paused?GUIDE_PAUSED:0);
                MapDays current={0};
                days_read(&current,ctx);
                guide.map_help=current.active;
                guide_present(&guide,ren,show,ui_margin,ctx);
            }
            if(!menu.open || !cursor.pad) menu_pointer_draw(ren,sword,&cursor);
            SDL_RenderPresent(ren);
            if(menu.open && running) {
                double ms=((double)SDL_GetPerformanceCounter()-started)*1000.0/freq;
                if(ms>max_menu_ms)max_menu_ms=ms;
                menus++;
            }
            if (!stopped) {
                presented++;
                double now = (double)SDL_GetPerformanceCounter();
                double ms = (now - draw_start) * 1000.0 / freq;
                if (ms > max_hd_ms) max_hd_ms = ms;
                ms = (now - started) * 1000.0 / freq;
                if (ms > max_frame_ms) max_frame_ms = ms;
                if (now - started > frame_t) late++;
            }
        }
        if (!g_slot_writing && !rename_active() && !stopped && frame-last_check>=120) {
            last_check=frame;
            uint32_t s = sram_sum();
            if (s != last_sram) {
                if (sram_save()) {
                    last_sram=s;
                    save_warned=0;
                    if (sram_backup_failed()) {
                        if (!backup_warned) hd49_note("Campaign saved but backup failed. Check backup folder and free space.");
                        osd_show("SAVED / BACKUP FAILED");
                        backup_warned=1;
                    } else backup_warned=0;
                } else {
                    if (!save_warned) hd49_note("Campaign save failed. Check profile permissions and free space.");
                    osd_show("SAVE FAILED - CHECK FILES");
                    save_warned=1;
                }
            }
        }
        {
            next += step;
            double now = (double)SDL_GetPerformanceCounter();
            // Normally use spare time after presentation. If playback
            // has overtaken the game, allow the prediction to extend
            // past its already-heard prefix. No extra audio is committed.
            // Aim for 256 ms of unread protection with available time,
            // 208 ms when late. This is speculative only and is refreshed
            // after presentation. The threshold is half the target.
            int target=2*(next-now>freq*0.003?8192:6656);
            if(adev && !quiet && !menu.open && !protected_before_draw &&
               output_needs_reserve(adev,target)) {
                protect_game_audio(adev);
                now=(double)SDL_GetPerformanceCounter();
            }
            if (next > now) SDL_Delay((uint32_t)((next - now) * 1000.0 / freq));
            else if (now - next > frame_t * 10) next = now;
        }
    }
    {
        char log_path[1300];
        paths_user_file(log_path, sizeof log_path, "hd-audio.log");
        FILE *log = hd49_optional_ok(log_path) ? fopen(log_path,"w") : NULL;
        if (log) {
            const char *driver = SDL_GetCurrentAudioDriver();
            fprintf(log, "HD50d / 1.0.2\naudio=%s block=%u last_scale=%d frames=%u\n",
                    adev && driver ? driver : "unavailable", adev ? (unsigned)have.samples : 0, hd_scale, frame);
            fprintf(log, "empty_queue_checks=%u low_queue_checks=%u queue_errors=%u queue_full=%u\n",
                    gaps, low, errors, full);
            fprintf(log, "over_budget=%u skipped_presentations=%u max_draw_ms=%.2f max_frame_ms=%.2f\n",
                    late, active-presented, max_hd_ms, max_frame_ms);
            fprintf(log, "active_presentations=%u queued_blocks=%u\n",presented,blocks);
            OutputStats st=adev?output_stats(adev):closed_stats;
            fprintf(log,"output_removals=%u output_recoveries=%u\n",removed,reconnected);
            fprintf(log,"device_underruns=%u missing_frames=%u assisted_reads=%u reserve_frames=%u matched_frames=%u joins=%u\n",
                    st.underruns,st.missing,st.assisted,st.continued,st.reconciled,st.joins);
            fprintf(log,"max_write_ms=%.2f longest_empty_block=%u empty_interval_ms=%.2f menu_frames=%u wheel_events=%u extra_menu_blocks=%u max_menu_ms=%.2f\n",
                    max_audio_ms,gap_block,gap_ms,menus,wheel_events,menu_extra,max_menu_ms);
            fprintf(log, "mouse_lock=%s\n",
                    pointer.disabled ? "off" : pointer.controller ? "controller" : pointer.failed ? "window" : "on");
            fclose(log);
        }
    }
    if (rename_active()) { rename_cancel(); rename_return(); }
    pm_store(&menu);
    pm_drop(&menu);
    if (rename_ui.typing) SDL_StopTextInput();
    rename_drop(&rename_ui);
    for (int i=0;i<4;i++) if (pads[i].device) SDL_GameControllerClose(pads[i].device);
    gd_drop(&notice.image);
    hint_drop(&hint);
    guide_drop(&guide);
    if(sword)SDL_DestroyTexture(sword);
    if(plain_map)SDL_DestroyTexture(plain_map);
    if(view.sides)SDL_DestroyTexture(view.sides);
    free(hd_buf);
    map_release(&pointer, win);
    if (adev) SDL_CloseAudioDevice(adev);
    int save_error=!sram_save();
    if (save_error) {
        hardware_error(win,"The game could not finish saving. Recent progress may be missing. Keep the entire user folder, check free space and file permissions, and look in user/backups for earlier saves.");
    } else if (sram_backup_failed()) {
        hd49_note("Campaign saved but backup failed on exit.");
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING,"Ogre Battle HD50d",
            "Your current campaign was saved, but its backup failed. Check free disk space and write access to the backup folder.",win);
    }
    if (video_error)
        hardware_error(win,"The display stopped responding. Restart in Safe Mode or reduce the window size. Check for a working display driver.");
    SDL_Quit();
    return video_error || save_error;
}
