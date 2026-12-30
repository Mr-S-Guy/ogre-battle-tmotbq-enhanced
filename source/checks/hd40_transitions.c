// Boundary regression. Discover and reproduce actual field/combat changes,
// not just speed button changes. Randomize load order, audio and display.
#define HD40_AUDIO_BASE
#include "hd39_sound_transitions.c"
static unsigned rng=0x40af5031u;
static int rnd(int n){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng%n;}
typedef struct {int id,index,from,to,dir,rank,keys[48];char path[128];} Cut;
static Cut cuts[56];static int found;
static int init(int id){
    char path[2048];stage=id;
    snprintf(path,sizeof path,"%s/field_%02d.state",getenv("CHECKPOINTS"),stage);
    assert(state_load(path) && ram8(0x15fc)==stage);
    ui_map_reset();wide_capture=1;ui_change_margin(71);
    ui_pointer_cancel();ui_begin_targets(NULL);apu_playback(1,100,100);
    for(int i=0;i<4;i++) tick(0,0);
    observe(0x9087,stage_event);
    prepare_encounter(stage);return pm_scene();
}
static void locate(int id) {
    static int inputs[23000];int entry=-1,leave=-1,n=0,prior=init(id);
    int visible=0;
    for(int i=0;i<23000;i++){
        int key=pulse(i);inputs[i]=key;
        ui_begin_tick(0,1);soften_boss();tick(key,i%45==0);
        int s=pm_scene();
        if(s!=prior){
            if(getenv("TRACE"))printf("at %d from %d to %d page %d screen %d\n",i,prior,s,page,ppu_speed_surface());
            if(s==2 && prior==1 && !visible)entry=i;
            if(prior==2 && s==1 && visible){leave=i;}
        }
        if(s==2 && ppu_speed_surface()==2)visible++;
        prior=s;n++;
        if(leave>=0 && i>=leave+48)break;
    }
    printf("Map %02d field to combat %d, combat to field %d, combat layout %d ticks\n",id,entry,leave,visible);
    assert(entry>=12 && leave>entry && visible>0);
    init(id);
    for(int i=0;i<n;i++){
        if(i==entry-12 || i==leave-12){
            Cut *c=cuts+found++;
            int d=(i==leave-12);c->id=id;c->dir=d;c->index=i;
            c->from=d?2:1;c->to=d?1:2;
            snprintf(c->path,sizeof c->path,"cut%02d-%d.state",id,d);
            memcpy(c->keys,inputs+i,sizeof c->keys);
            assert(state_save(c->path));
        }
        ui_begin_tick(0,1);soften_boss();tick(inputs[i],i%45==0);
    }
}
static unsigned directions[2],mix[4][4],surface[2],checked,draws;
static void replay(Cut *c){
    assert(state_load(c->path));stage=c->id;c->rank++;
    wide_capture=1;ui_change_margin((int[]){0,16,48,71,86,112}[rnd(6)]);
    g_hd_text=rnd(2);ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);
    int pre=0,post=0,seen=0,mut=0;
    int last=0,at=rnd(9),m=rnd(101),fx=rnd(101);
    int intended1=1+rnd(4),intended2=1+rnd(4);
    menu.values[2]=intended1;menu.values[3]=intended2;
    begin_device();
    int prior=pm_scene();
    for(int j=0;j<31;){
        int scene=pm_scene();
        if(scene==c->from && j<11)pre++;
        int hold=scene!=prior || j==0 || (!rnd(9));
        if(hold)hold_menu(m,fx);
        int rate=1;
        if(scene){
            unsigned char old[5];memcpy(old,g_wram+0x1659,5);
            int saved=menu.values[4-scene];
            if(j<at || j>=18){
                pm_rate(&menu,rnd(5));
            }else pm_rate(&menu,scene==1?intended1:intended2);
            assert(menu.values[4-scene]==saved && !memcmp(old,g_wram+0x1659,5));
            rate=menu.values[1+scene];
        }
        if(last && rate!=last)changes++;
        last=rate;prior=scene;
        assert(rate>=1 && rate<=4);
        cycles[rate]++;
        m=rnd(101);fx=rnd(101);
        if(!rnd(7))m=fx=0;
        if(!rnd(4))fx=0;
        pm_set(&menu,0,m);pm_set(&menu,1,fx);
        apu_playback(rate,m,fx);
        unsigned long long t=g_cyc;
        for(int k=0;k<rate;k++,j++){
            int a=pm_scene();
            ui_begin_tick(k,rate);g_joy[0]=c->keys[j];
            soften_boss();g_ppu_skip_render=k+1<rate;
            if(!g_ppu_skip_render)draws++;
            run_frame();ui_end_frame();page=guide_page(-1)&GUIDE_PAGE_MASK;
            assert(!cpu.stp);int b=pm_scene();
            if(a==c->from && b==c->to){
                assert(j==12);seen++;
                if(ppu_speed_surface()==c->to)surface[c->dir]++;
            }
            if(b==c->to && j>12)post++;
        }
        int n=apu_take_samples(block,2048);
        int expected=(int)(((g_cyc-t)*32000+10738636*rate)/(21477272*rate));
        int diff=abs(n-expected);assert(n>=0 && n<2048 && diff<=3);
        if(diff>worst)worst=diff;
        if(!m && !fx) {assert(!absmax(block,n));muted+=n;mut++;}
        if(n)deliver(n);
        frames_out+=n;blocks++;
    }
    if(!pre || !post || seen!=1)fprintf(stderr,"Failed map %d dir %d before %d after %d count %d\n",c->id,c->dir,pre,post,seen);
    assert(pre && post && seen==1);
    mix[intended1-1][intended2-1]++;directions[c->dir]++;checked++;
}
int __wrap_headless_run(const Options *o) {
    assert(o->no_mods && o->no_sram && getenv("CHECKPOINTS"));
    setbuf(stdout,NULL);menu.open=1;
    assert(!SDL_InitSubSystem(SDL_INIT_AUDIO));
    spec=(SDL_AudioSpec){.freq=32000,.format=AUDIO_S16SYS,.channels=2,.samples=512};
    output_init(&spec,1);SDL_AudioSpec got;
    device=SDL_OpenAudioDevice(NULL,0,&spec,&got,0);
    assert(device && spec.callback && got.samples==512);
    menu_audio_init(&preview);assert(preview.length==12000);
    int limit=getenv("LIMIT")?atoi(getenv("LIMIT")):28;
    int reps=getenv("REPS")?atoi(getenv("REPS")):50000;
    for(int id=1;id<=limit;id++)locate(id);
    assert(found==2*limit);
    for(int i=0;i<reps;i++){
        int d=rnd(2);
        replay(cuts+2*rnd(limit)+d);
        replay(cuts+2*rnd(limit)+1-d);
        if((i+1)%1000==0)printf("CHECK %d boundaries, %u rate changes\n",checked,changes);
    }
    OutputStats stats=output_stats(device);
    printf("Verified %d entries %d exits, %u draws, %u batches, %u speed changes, %u paused blocks, %llu active + %llu menu sample frames, clock error <=%d, %u pulls, %u underruns, %u missing\n",directions[0],directions[1],draws,blocks,changes,menu_blocks,frames_out,menu_out,worst,pulls,stats.underruns,stats.missing);
    assert(!stats.underruns && !stats.missing);
    for(int i=0;i<found;i++)printf("Map %d, direction %d, %d replays\n",cuts[i].id,cuts[i].dir,cuts[i].rank);
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)printf("Requested %dx field and %dx combat %d times\n",i+1,j+1,mix[i][j]);
    SDL_CloseAudioDevice(device);puts("PASS transitions");return 0;
}
