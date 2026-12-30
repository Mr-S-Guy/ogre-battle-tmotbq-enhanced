// Frontend pacing state: pause and simulation ticks. No SDL, so tests can drive it.
#pragma once

typedef struct {
    int paused;       // explicit pause requested by P or a pad shortcut
    int guide_open;   // temporary hold, independent of the player's pause setting
} Pacing;

void pace_toggle_pause(Pacing *p);
int pace_batch(const Pacing *p, int rate);
// 1 if this loop turn runs a game frame, 0 while paused.
int pace_runs_frame(const Pacing *p);
// Wall-clock delay multiplier for a running device before this tick's write.
double pace_audio_step(unsigned queued, unsigned block);
