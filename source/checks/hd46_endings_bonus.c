// Reproduce the assisted FIRESEAL route until it reaches the bonus finale.
// Use the same HD38 controller and name inputs and two empty boss slots.
#define __wrap_headless_run journey
#include "hd38_journey.c"
#undef __wrap_headless_run
static int reached,checkpoint;
static int at_finale(void) {
    assert(ram8(0x15fc)==29);
    reached=1;
    return 0;
}
void __real_run_frame(void);
void __wrap_run_frame(void) {
    __real_run_frame();
    // Dragon's Haven reaches the selector in the same frame as C776.
    // Keep the prior checkpoint so the normal game executes both routines.
    if(!reached) {
        if(step>=15500 && step%64==0 && ram8(0x15fc)==29) {
            assert(state_save("story_29.state"));
            checkpoint=step;
        }
        return;
    }
    assert(checkpoint && step>checkpoint && step-checkpoint<=64);
    printf("PASS assisted Dragon's Haven reached finale at tick %d\n",step);
    exit(0);
}
int __wrap_headless_run(const Options *o) {
    for(int m=0;m<2;m++)for(int x=0;x<2;x++) {
        unsigned key=HOOK_KEY(5,0xc776,m,x);
        assert(!hook_find(key));
        hook_register(key,at_finale,"native bonus finale");
    }
    journey(o);
    return 2;
}
