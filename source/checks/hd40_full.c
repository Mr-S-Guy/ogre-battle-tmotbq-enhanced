// Regular campaign. CPU and sound run every tick. No loads or copied input states.
// hd38_campaign.c supplies the tutorial, assisted encounters, overworld input,
// battle monitors, optional gates, and 12 sets of ending prerequisites.
#define HD40_ROUTE
static int hd40_choose(int n);
#define SDL_MAIN_HANDLED
#define __wrap_headless_run hd38_previous
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "core/hdtext.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/pause_menu.h"

static unsigned seed,rng;
static unsigned pick(unsigned n) {rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng%n;}
// Choose a real unlocked map. Keep the tutorial and last stage fixed.
// No editing stage keys, locks, completion flags or destinations here.
static int hd40_choose(int n) {
    if(!n || n==27 || seed%10==0)return order[n];
    unsigned cleared=completed();
    int options[27],k=0;
    for(int i=1;i<27;i++){
        int id=order[i];
        if(!(cleared&(1u<<id)) && ram8(0x17000+id)==1)options[k++]=id;
    }
    assert(k);
    return options[pick(k)];
}
static char expected[100][9];
static unsigned orig[100],names,locks,reads,restores,swaps,duplicates;
static int prior,music,effects,rate=1,visits[3],clocks[3][5],changes,crossings,muted,draws,outro;
static int moved,map_stage=-1;
static unsigned long long samples_out;
static PauseMenu options;
static unsigned long long ratecycles[5];
static int consecutive_empty,empty_peak,empty_blocks,peakerr,offcadence;
static int signed_delta;

static unsigned int stages_with_audio;
static int gain_changes;
static int low,high;
static void verify_names(void) {
    for(int i=1;i<100;i++)if(orig[i] && orig[i]==ram16(0xc7e + 2*i) && names_allowed(i)){
        for(int k=0;k<=8;k++){
            uint8_t ch=0;int yes=names_try(i*16+k,&ch);
            assert(yes==!!expected[i][0]);
            if(!yes)break;
            assert(ch==expected[i][k]);
            if(!ch)break;
        }
        reads++;
    }
}
static void assign(void) {
    const char allowed[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-=!?&+%,.:";
    verify_names();
    for(int id=0;id<100;id++){
        if(!ram8(0x7ba+id))continue;
        if(!names_allowed(id)){assert(!names_set(id,"NEW"));locks++;continue;}
        char *a=expected[id];
        orig[id]=ram16(0xc7e + id*2);
        unsigned n=1+pick(8);
        for(int j=0;j<(int)n;j++)a[j]=(j>0 && j+1<n && !pick(7))?' ':allowed[pick(sizeof allowed-1)];
        a[n]=0;
        if((id==2 || id==3) && !(moved%4)){strcpy(a,"TWINS");duplicates++;}
        else if(moved && !pick(11)){*a=0;restores++;}
        else if(!pick(18))strcpy(a,"M!W5%9?&");
        // Avoid matching a native spelling when verifying the alias.
        if(*a){
            int same=1;
            for(int j=0;j<=8;j++) {
                int c=g_rom[0x88000+(orig[id]&32767)+j];
                if(c<32||c>126)c=0;
                if(c!=a[j]){same=0;break;}
                if(!c)break;
            }
            if(same)strcpy(a,"QZ/9%!?!");
        }
        assert(names_set(id,a));
        if(*a)names++;
    }
    verify_names();
}
// Keep all leaders, large creatures, status bytes, and empty positions intact.
// Swap eligible ordinary members of equal size, as a formation fixture.
static void mix(void) {
    int slots[100],n=0;
    for(int i=0;i<125;i++) {
        int id=ram8(0xe81+i);
        if(id<100 && names_allowed(id) && !(ram8(0x8fa+id)&0xc1)) {
            assert(n<100);slots[n++]=i;
        }
    }
    assert(n>12);
    for(int i=n-1;i>0;i--){
        int j=pick(i+1);
        if(i!=j) {
            uint8_t *a=g_wram+0xe81+slots[i],*b=g_wram+0xe81+slots[j];
            int t=*a;*a=*b;*b=t;swaps++;
        }
    }
    moved++;
    printf("ARMY %d ",stage);
    for(int i=0;i<125;i++)printf("%02x",ram8(0xe81+i));
    printf(" ");
    for(int i=1;i<100;i++)if(orig[i])printf("%d/%d/%s|",i,ram8(0x7ba+i),expected[i]);
    puts("");
    verify_names();
}
// Check the first audio read of every emulated tick, even if it is short.
// A single tick can service a pending video event before another sample is due.
static unsigned long long elapsed_cycles;
static int first_pull;
typedef struct {int frame,stage,scene,rate,got; unsigned long long elapsed;} Trace;
static Trace history[9];
static int checking=-1;
static void inspect_interval(int k) {
    history[frame%9]=(Trace){frame,stage,prior,rate,k,elapsed_cycles};
    if(!k) {assert(checking<0 && frame>=4);checking=frame;}
    if(checking>=0 && frame==checking+4) {
        double ideal=0;int total=0;
        for(int i=frame-8;i<=frame;i++){
            Trace v=history[i%9];assert(v.frame==i);
            double due=v.elapsed*32000.0/(21477272.0*v.rate);
            printf("INTERVAL %d stage %d scene %d rate %d cycles %llu due %.6f got %d\n",
                i,v.stage,v.scene,v.rate,v.elapsed,due,v.got);
            ideal+=due;total+=v.got;
        }
        printf("WINDOW %d nine ticks %.5f due, %d produced\n",checking,ideal,total);
        assert(total>0 && total-ideal<3 && ideal-total<3);
        checking=-1;
    }
}
extern int __real_apu_take_samples(int16_t*,int);
int __wrap_apu_take_samples(int16_t *out,int n) {
    int k=__real_apu_take_samples(out,n);
    if(first_pull) {
        first_pull=0;
        inspect_interval(k);
        if(!k)assert(signed_delta<=2);
    }
    if(k>0) {
        if(stage>0)stages_with_audio|=1u<<stage;
        if (frame>0) {
            int deviation=k-signed_delta;
            if(deviation<0)deviation=-deviation;
            if(deviation>peakerr)peakerr=deviation;
            if(deviation>3)offcadence++;
            if(k<low || !low)low=k;
            if(k>high)high=k;
        }
        samples_out+=k;
        if(!music&&!effects) {
            muted+=k;
            for(int i=0;i<k*2;i++)assert(out[i]==0);
        }
    }
    return k;
}
extern void __real_run_frame(void);
static int next_rate,next_gain;
void __wrap_run_frame(void){
    int scene=pm_scene();
    if(frame>=84000 && page==GUIDE_PLAY && ui_map_active() && stage==ram8(0x15fc) && stage!=map_stage) {
        map_stage=stage;
        assign();mix();
        if(stage!=FINAL || !(seed&1))ui_change_margin((int[]){0,16,22,48,71,92,116}[pick(7)]);
        g_hd_text^=1;
    }
    int old=rate;
    if(frame>=84000 && scene && (frame>=next_rate || scene!=prior)) {
        int saved=options.values[4-scene];
        uint8_t bytes[5];memcpy(bytes,g_wram+0x1659,5);
        if(pick(2))pm_rate(&options,0);
        else pm_rate(&options,1+(options.values[1+scene]+pick(3))%4);
        assert(options.values[4-scene]==saved && !memcmp(bytes,g_wram+0x1659,5));
        next_rate=frame+1+pick(15+seed%83);
    }
    rate=frame>=84000 && scene ? options.values[scene+1] : 1;
    if(scene!=prior) {
        visits[scene]++;
        if(scene==2 || prior==2)crossings++;
        prior=scene;
    }
    if(rate!=old)changes++;
    if(frame>=next_gain) {
        int mode=pick(9);
        pm_set(&options,0,mode<2?0:mode==2?100:pick(101));
        pm_set(&options,1,mode==0||mode==3?0:mode==2?100:pick(101));
        if(music!=options.values[0] || effects!=options.values[1])gain_changes++;
        music=options.values[0]; effects=options.values[1];
        next_gain=frame+8+pick(140);
    }
    if(game_in_ending()) {assert(!scene && rate==1);outro++;}
    clocks[scene][rate]++;
    apu_playback(rate,music,effects);
    if(!g_ppu_skip_render)draws++;
    static unsigned long long prev_audio;
    if(frame>1 && samples_out==prev_audio) {
        if(++consecutive_empty>empty_peak)empty_peak=consecutive_empty;
        empty_blocks++;
    } else consecutive_empty=0;
    prev_audio=samples_out;
    unsigned long long t=g_cyc;
    __real_run_frame();
    assert(g_cyc>=t);
    ratecycles[rate]+=g_cyc-t;
    elapsed_cycles=g_cyc-t;first_pull=1;
    signed_delta=((g_cyc-t)*32000+10738636*rate)/(21477272*rate);
}
static void play_all(const Options *o) {
    assert(o->no_sram && o->no_mods && !o->load_state && getenv("CASE"));
    setbuf(stdout,NULL);seed=atoi(getenv("CASE"));rng=(40001+seed)*2654435761u;
    options.open=1; // change the actual settings in memory without writing every tick
    options.values[2]=1+seed%4;options.values[3]=1+seed/4%4;g_hd_text=seed&1;
    goal=seed%5==0 ? -1 : (seed-seed/5-1)%12;
    printf("START %u goal %d\n",seed,goal);
    tutorial(o);
    if(goal>=0)observe(0xB932,branch_event);
    campaign(0);campaign(1);
    assert(wins==28 && completed()==0x1fffffff && outro>11000 && page==GUIDE_RESULTS);
    int end=ram8(0x1668);
    assert(goal<0 || (end==goal && selected && story==scenes[end]));
    assert(moved==28 && changes>300 && muted>0 && crossings>=50 && reads>500 && names>300 && locks>50);
    for(int s=1;s<=2;s++)for(int i=1;i<=4;i++)assert(clocks[s][i]>0);
    assert(audio_frames==samples_out && stages_with_audio==0x1ffffffe);
    double exact=0;
    for(int i=1;i<=4;i++)exact+=(double)ratecycles[i]*32000.0/(21477272*i);
    printf("SOUND %d %d %d %d %d %d %d %.2f\n",low,high,peakerr,offcadence,empty_blocks,empty_peak,gain_changes,samples_out-exact);
    assert(checking<0 && empty_peak<=1 && peakerr<=2 && !offcadence);
    
    printf("DONE %u %d %d %d %d %d %d %d %llu %d %d %d %u %u %u %u %u %u",seed,goal,end,frame,credits,outro,draws,wins+1,audio_frames,changes,crossings,muted,names,locks,reads,restores,swaps,duplicates);
    for(int s=1;s<=2;s++)for(int i=1;i<=4;i++)printf(" %d",clocks[s][i]);
    puts("");
}
int __wrap_headless_run(const Options *o){play_all(o);return 0;}
