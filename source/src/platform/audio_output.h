#pragma once
#include <SDL.h>

// Stereo frames, 32 kHz. Only committed samples affect latency or pacing.
// Extend only the speculative part when the renderer has fallen behind.
// The reserve is not queued. Menu generation checks an already played
// prefix before extending it. Only the unheard suffix enters the queue.
enum { OUTPUT_GAME_SPARE=4608, OUTPUT_MENU_SPARE=8192, OUTPUT_SPARE=32768 };
typedef struct {
    unsigned assisted, continued, underruns, missing, reconciled, joins;
} OutputStats;
void output_init(SDL_AudioSpec *spec,int hd);
void output_clear(SDL_AudioDeviceID device);
Uint32 output_depth(SDL_AudioDeviceID device);
int output_queue(SDL_AudioDeviceID device,const void *data,Uint32 bytes);
int output_balance(SDL_AudioDeviceID device);
int output_heard_prefix(SDL_AudioDeviceID device,const int16_t *pcm,int offset,int frames);
int output_needs_reserve(SDL_AudioDeviceID device,int target);
void output_reserve(SDL_AudioDeviceID device,const int16_t *pcm,int n);
OutputStats output_stats(SDL_AudioDeviceID device);
