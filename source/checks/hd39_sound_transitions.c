// Additional offline HD39 audio checks. Run the frontend's actual grouped
// ticks and pause audio on each regular map, from HD38's local checkpoints.
// The combat fixture is the same as the full campaign. Never export audio.
#define SDL_MAIN_HANDLED
#define __wrap_headless_run original_campaign
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "core/hdtext.h"
#include "platform/pad_guide.h"
#include "platform/display_hint.h"
#include "platform/paths.h"
#include "platform/pause_menu.h"
#include "platform/menu_audio.h"
#include "platform/pacing.h"
static int16_t block[4096],continuation[4096];
static unsigned blocks,mute_blocks,menu_blocks,reserves,skipped_reserves;
static unsigned changes,entries,exits,scene_count[3],cycles[5],levels;
static unsigned long long frames_out,menu_out,fx_out,muted;
static int worst=0,lowest=10000,highest=0;
static uint8_t mem[sizeof g_wram];
static PauseMenu menu;
static MenuAudio preview;
static Pacing pacing;
// Feed actual stereo blocks to the production callback on a paused device
// and pull at a deterministic 32 kHz cadence. Here we run with no simulated
// stalls or reserve, to isolate the effect of ordinary clock variation.
// The separate sink test covers recovery, scrolling and delayed rendering.
#include "platform/audio_output.h"
static SDL_AudioDeviceID device;
static SDL_AudioSpec spec;
static double scheduled;
static unsigned ready,pulls,low_mark=16384,high_mark;
static void begin_device(void) {
    output_clear(device);
    ready=0;scheduled=0;
}
static void deliver(int count) {
    unsigned queued=output_depth(device)/4;
    double step=ready?pace_audio_step(queued,spec.samples):1;
    if(ready && queued>=3584)step=1.5;
    assert(!output_queue(device,block,4*count));
    if(queued+count>high_mark)high_mark=queued+count;
    if(queued+count>=2048)ready=1;
    if(!ready)return;
    scheduled+=step*32000./60.0988;
    while(scheduled>=512) {
        int16_t heard[1024];
        spec.callback(NULL,(Uint8*)heard,sizeof heard);
        scheduled-=512;pulls++;
    }
    unsigned left=output_depth(device)/4;
    if(left<low_mark)low_mark=left;
}
static int absmax(int16_t *p,int n) {
    int v=0;
    for(int i=0;i<n*2;i++)if(abs(p[i])>v)v=abs(p[i]);
    return v;
}
static void hold_menu(int m,int fx) {
    unsigned long long t=g_cyc;
    memcpy(mem,g_wram,sizeof mem);
    int opening=guide_opening;
    guide_opening=0;
    pacing.guide_open=1;
    assert(pace_batch(&pacing,4)==0);
    for(int i=0;i<4;i++) {
        // Compare a reserve against the next paused block.
        // Do not consume or mutate the live driver when making a reserve.
        int gain=i==0 ? m : i==1 ? 0 : i==2 ? 100 : 50;
        int v=i==0 ? fx : i==1 ? 0 : i==2 ? 25 : 100;
        pm_set(&menu,0,gain);pm_set(&menu,1,v);levels++;
        menu.preview_fx=i==2;
        apu_playback(1,gain,v);
        int k=apu_reserve(continuation,1066);
        assert(k==0 || k==1066);
        MenuAudio copy=preview;
        if(menu.preview_fx)copy.pending=1;
        if(!v) {copy.pending=0;copy.cursor=copy.length;}
        if(k)menu_mix_cue(&copy,v,continuation,k);
        int n=menu_audio_block(&preview,&menu,block);
        assert(n==532 || n==533);
        if(k) {
            assert(memcmp(block,continuation,n*4)==0);
            reserves++;
        } else skipped_reserves++;
        if(i==1){assert(!absmax(block,n));muted+=n;}
        deliver(n);menu_out+=n;menu_blocks++;
        if(i>=2)fx_out+=absmax(block,n)>0;
    }
    preview.pending=0;preview.cursor=preview.length;
    assert(g_cyc==t && !memcmp(mem,g_wram,sizeof mem));
    guide_opening=opening;pacing.guide_open=0;
    pm_set(&menu,0,m);pm_set(&menu,1,fx);
}
#ifndef HD40_AUDIO_BASE
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && getenv("CHECKPOINTS"));
    setbuf(stdout,NULL);
    assert(!SDL_InitSubSystem(SDL_INIT_AUDIO));
    spec=(SDL_AudioSpec){.freq=32000,.format=AUDIO_S16SYS,.channels=2,.samples=512};
    output_init(&spec,1);
    SDL_AudioSpec got;
    device=SDL_OpenAudioDevice(NULL,0,&spec,&got,0);
    assert(device && spec.callback && got.samples==512);
    menu_audio_init(&preview);assert(preview.length==12000);
    int start=getenv("HD39_AUDIO_FIRST")?atoi(getenv("HD39_AUDIO_FIRST")):1;
    int stop=getenv("HD39_AUDIO_LAST")?atoi(getenv("HD39_AUDIO_LAST")):28;
    assert(start>0 && start<=stop && stop<=28);
    int duty=getenv("HD39_AUDIO_DUTY")?atoi(getenv("HD39_AUDIO_DUTY")):0;
    menu.open=1;
    for(stage=start;stage<=stop;stage++){
        char path[2048];
        snprintf(path,sizeof path,"%s/field_%02d.state",getenv("CHECKPOINTS"),stage);
        assert(state_load(path) && ram8(0x15fc)==stage);
        ui_map_reset();
        wide_capture=1;ui_change_margin(71);
        ui_pointer_cancel();ui_begin_targets(NULL);
        for(int i=0;i<4;i++) tick(0,0);
        observe(0x9087,stage_event);
        apu_playback(1,100,100);
        prepare_encounter(stage);begin_device();
        int previous=-1,last_rate=0,fight=0,done=0,at=blocks;
        int start_moves=changes,start_menu=menu_blocks;
        menu.values[2]=1+(stage%4);menu.values[3]=1+((stage/4)%4);
        int mask=0;
        for(int i=0;i<8500;i++) {
            int scene=pm_scene();
            if(scene) {
                int saved=menu.values[4-scene];
                pm_rate(&menu,(i&1)?0:(1+(menu.values[scene+1]+1+stage%2)%4));
                assert(menu.values[4-scene]==saved);
            }
            int t=(i+stage*7)%101;
            int m=t<8?0:t,fx=t<6?0:100-t;
            if(i%8==0)m=fx=100;
            if(i%11==0)m=fx=0;
            pm_set(&menu,0,m);pm_set(&menu,1,fx);levels++;
            if(scene!=previous) {
                if(getenv("HD39_AUDIO_TRACE"))printf("Transition %d %d %d->%d surface %d page %d registers %02x %02x %02x map %d world %d\n",
                    stage,i,previous,scene,ppu_speed_surface(),page,ram8(0xca),ram8(0xcb),ram8(0xcc),ui_map_active(),ui_world_active);
                if(scene==2)entries++;
                if(previous==2)exits++;
                if(previous!=-1)hold_menu(m,fx);
            }
            if(!(i%107) || duty)hold_menu(m,fx);
            int rate=pace_batch(&pacing,scene?menu.values[scene+1]:1);
            cycles[rate]++;scene_count[scene]++;
            if(last_rate && rate!=last_rate)changes++;
            last_rate=rate;previous=scene;mask|=1<<scene;
            apu_playback(rate,m,fx);
            int keys=pulse(i*2);
            unsigned long long time=g_cyc;
            for(int sub=0;sub<rate;sub++) {
                ui_begin_tick(sub,rate);
                g_joy[0]=keys;
                if(!game_in_ending())soften_boss();
                g_ppu_skip_render=sub+1<rate || i%51;
                run_frame();ui_end_frame();
                page=guide_page(-1)&GUIDE_PAGE_MASK;
                fight|=page==GUIDE_COMBAT;
                assert(!cpu.stp && page!=GUIDE_LOAD);
            }
            int n=apu_take_samples(block,2048);
            assert(n>0 && n<2048 && !apu_take_samples(block,2048));
            unsigned long long delta=g_cyc-time;
            int expected=(int)((delta*32000+10738636*rate)/(21477272*rate));
            int err=abs(n-expected);
            if(err>worst)worst=err;
            if(n<lowest)lowest=n;
            if(n>highest)highest=n;
            assert(err<=3);
            if(!m && !fx) {assert(!absmax(block,n));muted+=n;mute_blocks++;}
            deliver(n);frames_out+=n;blocks++;
            if(fight && (page==GUIDE_SAVE || page==GUIDE_WORLD || game_in_ending())) {
                done=1;break;
            }
        }
        printf("Stage %02d. %u groups, %u rate changes, %u paused blocks. Combat %d, complete %d, scene mask %d, page %d.\n",
            stage,blocks-at,changes-start_moves,menu_blocks-start_menu,fight,done,mask,page);
        assert(done && fight && (mask&6)==6);
    }
    OutputStats stats=output_stats(device);
    printf("CHECK %u nominal 512-frame device pulls, %u..%u buffered frames, %u underruns, %u missing frames.\n",pulls,low_mark,high_mark,stats.underruns,stats.missing);
    assert(!stats.underruns && !stats.missing && pulls);
    SDL_CloseAudioDevice(device);
    printf("PASS %d regular stages from field to combat and back or ending. %u field, %u combat and %u other batches, %u changes, %u entries and %u exits.\n",stop-start+1,scene_count[1],scene_count[2],scene_count[0],changes,entries,exits);
    printf("PASS %llu stereo frames in %u groups at rates 1/2/3/4 (%u/%u/%u/%u). %d..%d frames per group, largest deviation from host clock %d.\n",frames_out,blocks,cycles[1],cycles[2],cycles[3],cycles[4],lowest,highest,worst);
    printf("PASS %u paused blocks, %llu menu frames, %u verified reserve blocks, %u suspended near upload, %u levels, %u muted gameplay blocks, %llu muted frames, %llu audible preview blocks.\n",menu_blocks,menu_out,reserves,skipped_reserves,levels,mute_blocks,muted,fx_out);
    return 0;
}
#endif
