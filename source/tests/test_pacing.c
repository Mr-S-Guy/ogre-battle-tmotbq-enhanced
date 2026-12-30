// Speed presets and both kinds of pause: a frame loop driven by the pacing state.
#include "check.h"
#include "../src/platform/pacing.h"

int main(void) {
    Pacing p = {0};
    unsigned frames = 0;
    for (int k=1;k<=4;k++) CHECK(pace_batch(&p,k)==k);
    CHECK(pace_batch(&p,0)==1 && pace_batch(&p,5)==1);
    CHECK(pace_audio_step(0,512)==0.0);
    CHECK(pace_audio_step(256,256)==0.98);
    CHECK(pace_audio_step(511,512)==0.0);
    CHECK(pace_audio_step(512,512)==0.98);
    CHECK(pace_audio_step(1024,512)==1.0);
    CHECK(pace_audio_step(2304,512)==1.0);
    CHECK(pace_audio_step(2305,512)==1.02);
    CHECK(pace_batch(&p,1)==1);
    CHECK(pace_runs_frame(&p));

    for (int i = 0; i < 5; i++) if (pace_runs_frame(&p)) frames++;
    CHECK(frames == 5);
    pace_toggle_pause(&p);    // press: pause, frame counter stops
    CHECK(p.paused);
    for (int i = 0; i < 5; i++) if (pace_runs_frame(&p)) frames++;
    CHECK(frames == 5);
    CHECK(!pace_batch(&p,4));
    pace_toggle_pause(&p);    // second press: resume
    for (int i = 0; i < 5; i++) if (pace_runs_frame(&p)) frames++;
    CHECK(frames == 10);

    pace_toggle_pause(&p);                         // keyboard P path
    CHECK(!pace_runs_frame(&p));
    CHECK(p.paused);

    // The overlay must never overwrite the user's pause switch.
    for (int initial = 0; initial <= 1; ++initial) {
        p = (Pacing){.paused=initial};
        for (int cycle=0; cycle<3; ++cycle) {
            p.guide_open=1;
            CHECK(!pace_runs_frame(&p) && !pace_batch(&p,4));
            CHECK(!pace_batch(&p,1));
            p.guide_open=0;
            CHECK(p.paused==initial && pace_runs_frame(&p)==!initial);
            CHECK(pace_batch(&p,4)==(initial?0:4));
        }
        p.guide_open=1;
        pace_toggle_pause(&p);
        CHECK(p.paused==!initial && !pace_runs_frame(&p) && !pace_batch(&p,4));
        p.guide_open=0;
        CHECK(pace_runs_frame(&p)==initial);
    }
    return g_failures != 0;
}
