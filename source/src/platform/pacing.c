#include "pacing.h"

void pace_toggle_pause(Pacing *p) { p->paused ^= 1; }

int pace_batch(const Pacing *p, int rate) {
    if (!pace_runs_frame(p)) return 0;
    return rate>=1 && rate<=4 ? rate : 1;
}

int pace_runs_frame(const Pacing *p) { return !p->paused && !p->guide_open; }

double pace_audio_step(unsigned queued, unsigned block) {
    if (queued < block) return 0.0;
    if (queued < 2u*block) return 0.98;
    if (queued > 4u*block+block/2) return 1.02;
    return 1.0;
}
