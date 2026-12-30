// The native save and load loops can suspend for several frames.
// Pause after each possible point, make a real manual state, finish
// the operation and reload the state after the native menu has closed.
// The wrapped observers delegate to the installed game hooks unchanged.
#define __wrap_headless_run older_route
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "platform/paths.h"
static const int pcs[]={0x8146,0x81d2,0x8202,0x827a};
static HookFn prev[4][4];
static unsigned observations,edits,locks,cycles,replays[2],bad[2];
static int busy,finished;
static char labels[100][9];
static int observer(void) {
    int n=0;
    while(n<4 && cpu.pc!=pcs[n])n++;
    int flags=cpu.fm+2*cpu.fx;
    assert(n<4 && flags<4 && prev[n][flags]);
    if(!(n&1))busy=n/2+1;
    else {busy=0;finished++;}
    return prev[n][flags]();
}
static void attach(void) {
    for(int n=0;n<4;n++)for(int f=0;f<4;f++){
        unsigned key=HOOK_KEY(0,pcs[n],f&1,f>>1);
        prev[n][f]=hook_wrap(key,observer);assert(prev[n][f]);
    }
}
static int inspect_nick(int id,const char *s){
    uint8_t b;
    if(!s[0])return !names_try(id*NICK_STRIDE,&b);
    for(size_t i=0;i<=strlen(s);i++)
        if(!names_try(id*NICK_STRIDE+i,&b) || b!=s[i]) return 0;
    return 1;
}
static void stop_at(int goal,int limit) {
    for(int i=0;i<limit;i++){
        if(goal==GUIDE_TITLE_BOTH && i>=140 && i<800 && i%25==0) click(128,100,0);
        if(goal==GUIDE_WORLD && page==GUIDE_WORLD_MENU)click(128,100,1);
        tick(0,(i%40)==0);
        if(page==goal)return;
    }
    fprintf(stderr,"Waiting for %d, instead reached %d.\n",goal,page);abort();
}
static int labels_match(void) {
    int mismatches=0;
    for(int id=0;id<100;id++)if(!inspect_nick(id,labels[id]))mismatches++;
    return mismatches==0;
}
static void select_slot(int screen,int slot){
    int y=130+34*slot, mode=screen==GUIDE_LOAD;
    ui_mouse_move(100,y);
    for(int i=0;i<40;i++) tick(0,0);
    assert(page==screen && ram8(0x7a2)==slot);
    click(100,y,0);
    int count=0;
    finished=0;
    for(int i=0;i<1800;i++){
        if(page==GUIDE_WORLD_MENU) click(128,100,1);
        tick(0,(i%40)==0);
        if(busy){
            assert(busy==mode+1);assert(count<STATE_SLOTS);assert(history_save());
            count++;
        }
        if(page==GUIDE_WORLD)break;
    }
    assert(page==GUIDE_WORLD && finished==1 && count>0);
    unsigned progress=completed();
    uint8_t sram[sizeof g_sram];memcpy(sram,g_sram,sizeof sram);
    // Preserve the uninterrupted path as a control; never alter a
    // callback's result to make the resumed copy pass.
    if(!mode) names_load_slot(slot);
    assert(labels_match() && state_save("control.state"));
    for(int j=0;j<count;j++){
        assert(history_load(j));
        title_reset_input();ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
        finished=0;
        // Give the slot loop enough time to finish. Player inputs stay idle.
        for(int i=0;i<300 && !finished;i++)tick(0,0);
        assert(finished==1 && !busy);
        for(int i=0;i<30;i++)tick(0,0);
        assert(completed()==progress && !memcmp(sram,g_sram,sizeof sram));
        if(!mode)names_load_slot(slot);
        replays[mode]++;
        if(!labels_match())bad[mode]++;
    }
    restore("control.state");
    assert(labels_match());
}
static void all(const char *fixtures,const char *base){
    char input[1300];
    int seq=0;
    for(int st=0;st<29;st++){
        if(st==24)continue; // no regular save window at the finale
        snprintf(input,sizeof input,"%s/save_%02d.state",fixtures,st);
        for(int slot=0;slot<3;slot++){
            names_start(base);
            restore(input);
            unsigned progress=completed();
            assert(progress&(1u<<st));
            memset(labels,0,sizeof labels);
            int named=0;
            for(int id=0;id<100;id++){
                if(!ram8(0x7ba+id))continue;
                if(!names_allowed(id)){
                    assert(!names_set(id,"FIX") && !rename_begin(id));
                    locks++;
                    continue;
                }
                if((id+slot)%7==0)strcpy(labels[id],"SAME");
                else snprintf(labels[id],9,"P%02d-%d%02d",st,slot,id);
                assert(names_set(id,labels[id]));
                named++;edits++;
            }
            assert(named>0);
            select_slot(GUIDE_SAVE,slot);
            assert(completed()==progress);
            names_flush(base);
            names_start(base);
            assert(!names_read_only());
            request_soft_reset();
            stop_at(GUIDE_TITLE_BOTH,2000);
            click(163,125,0);
            stop_at(GUIDE_LOAD,1600);
            select_slot(GUIDE_LOAD,slot);
            assert(completed()==progress);
            for(int id=0;id<100;id++){
                if(!inspect_nick(id,labels[id])) {
                    fprintf(stderr,"Stage %d slot %d, expected id %d to retain %s, eligible=%d\n",st,slot,id,labels[id],names_allowed(id));
                    abort();
                }
                observations++;
            }
            cycles++;
        }
        seq++;
        if(getenv("TRACE")) fprintf(stderr,"Stage %d. Replays %u and %u, mismatches %u and %u.\n",st,replays[0],replays[1],bad[0],bad[1]);
        if(getenv("ONE"))break;
    }
    printf("PASS %d post-battle screens, %u save, reopen and Continue checks, %u nickname edits, %u protected character checks, %u slots inspected.\n",seq,cycles,edits,locks,observations);
}
int __wrap_headless_run(const Options *o){
    setbuf(stdout,NULL);
    assert(o->no_sram && o->no_mods && getenv("FIXTURES"));
    char base[1240];
    paths_user_file(base,sizeof base,"test.srm");
    attach();
    all(getenv("FIXTURES"),base);
    printf("%s %u saves and %u Continue interruptions, missing nickname sets %u and %u.\n",bad[0]||bad[1]?"FAIL":"PASS",replays[0],replays[1],bad[0],bad[1]);
    return bad[0]||bad[1];
}
