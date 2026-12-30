// Loss and recovery on real generated checkpoints. Reuse the route's
// polling helpers. None of its victory, event or stat-assist hooks are
// installed. No battle result, defeat flag or stage flag is written here.
#define __wrap_headless_run hd38_other_routes
#include "hd38_campaign.c"
#undef __wrap_headless_run

static unsigned gameovers,encounters,world_returns,title_returns,retries,loads;
static int seen_over,opp,contact,opponents[256],exit_fight;
static uint8_t initial_sram[sizeof g_sram];
static unsigned progress;
static int mouse_mode;
static int observe_assets(void) {
    // Same address calculation as --trace-lz, restricted to the data
    // block identified as game_over_text_tiles in src/res/gfx.c.
    unsigned bank=g_wram[(cpu.d+0x49)&0xffff];
    unsigned src=((bank&127)<<15)|(cpu.x&0x7fff);
    if(src==0x172093){seen_over++;gameovers++;}
    return 0;
}
static int observe_exit(void) {
    if(ram8(0xca)==7)exit_fight++;
    return 0;
}
static void check(int test,const char *desc) {
    if(test)return;
    fprintf(stderr,"FAIL %s. Stage %d, pointer %d, tick %d, page %d, mode %d/%d/%d, Lord HP %d, dead %d, game over %d, progress %x, expected %x.\n",
            desc,stage,mouse_mode,frame,page,ram8(0xca),ram8(0xcb),ram8(0xcc),
            ram16(0x99a),ram8(0x8fa)&1,seen_over,completed(),progress);
    abort();
}
static void advance(int j) {
    int prior=page;
    tick(j,!(frame%25) || j!=0);
    check(!cpu.stp,"processor stopped");
    if(getenv("DEFEAT_TRACE") && (page!=prior || !(frame%500)))
        fprintf(stderr,"tick %d page %d mode %d/%d/%d HP %d status %d game over %d progress %x\n",
                frame,page,ram8(0xca),ram8(0xcb),ram8(0xcc),ram16(0x99a),ram8(0x8fa)&1,seen_over,completed());
}
static void wait_ticks(int n) {while(n--)advance(0);}
static void init(const char *tests,int st,int wide,int mouse) {
    char path[1400];
    snprintf(path,sizeof path,"%s/%s_%02d.state",tests,st?"field":"combat",st);
    restore(path);stage=st;
    frame=0;page=GUIDE_WAIT;seen_over=exit_fight=0;
    mouse_mode=mouse;wide_capture=1;ui_change_margin(wide?71:0);
    progress=completed();memcpy(initial_sram,g_sram,sizeof initial_sram);
    check(!(progress&(1u<<st)) && ram8(0x15fc)==st,"start on uncleared map");
    wait_ticks(10);
    if(st)check(ui_map_active() && page==GUIDE_PLAY && ram8(0xe81)==0,"field input enabled");
    else check(page==GUIDE_COMBAT && ram8(0xe81)==0,"tutorial fight in progress");
}
static void map_again(void) {
    int stable=0;
    for(int i=0;i<2800 && stable<15;i++) {
        if(page==GUIDE_WORLD_MENU && !(i%20)) advance(CANCEL);
        else advance(pulse(i));
        if(page==GUIDE_WORLD && ui_world_active)stable++;
        else stable=0;
    }
    check(stable==15 && !(ram8(0x8fa)&1) && ram16(0x99a)>0,"healthy Lord on world map");
    check(completed()==progress && ram8(0x17000+stage)==1,"same stage still available");
    check(!memcmp(initial_sram,g_sram,sizeof initial_sram),"native saves unchanged by defeat");
    world_returns++;
    int x=ram8(0x446+stage*2)-2,y=ram8(0x4a7+stage*2)-4;
    if(!ui_margin) {
        int base=x;
        for(int i=0;i<100;i++) {
            x=base-(int16_t)ram16(0x80);
            if(x>=48 && x<=202)break;
            ui_mouse_move(x<48?4:250,y);advance(0);
        }
    }
    ui_mouse_move(x,y);wait_ticks(25);
    if(getenv("DEFEAT_TRACE"))fprintf(stderr,"map target %d %d camera %d stage %d label %d hand %d %d\n",x,y,(int16_t)ram16(0x80),stage,ram8(0x412),ram8(0x441),ram8(0x4a1));
    check(ram8(0x412)==11+stage,"world map stage acquired");click(x,y,0);
    stable=0;
    for(int i=0;i<7000 && stable<20;i++){
        advance(pulse(i));
        if(page==GUIDE_PLAY && ui_map_active() && ram8(0x15fc)==stage)stable++;
        else stable=0;
    }
    check(stable==20 && completed()==progress,"restart stage and regain field control");
    click(125,85,1);
    for(int i=0;i<120 && page!=GUIDE_MAP_MENU;i++)advance(0);
    check(page==GUIDE_MAP_MENU,"reopen field command bar after defeat");
    advance(CANCEL);
    for(int i=0;i<180 && page!=GUIDE_PLAY;i++)advance(0);
    check(page==GUIDE_PLAY && ui_map_active(),"close field commands");
    retries++;
}
static void game_over(int empty,int resume_midway) {
    // This is an engineered setup. A solo Lord at the enemy's position,
    // one HP and low stats make a losing battle highly likely. Native
    // damage, game-over handling and Continue are left untouched.
    if(empty)memset(g_sram,0,sizeof g_sram);
    check(history_save(),"pre-loss manual save");
    int before=g_frame_count;
    if(stage) {
        memcpy(g_wram+0x18af,g_wram+0x18c3,2);
        memcpy(g_wram+0x18d9,g_wram+0x18ed,2);
        memset(g_wram+0xe82,255,4);
        g_wram[0xf24c]=g_wram[0xf2ec]=g_wram[0xf38c]=1;
    }
    // Tutorial combat is already initialized. Leave formation and
    // stats exactly alone there, changing just the Lord's current HP.
    g_wram[0x99a]=1;g_wram[0x99b]=0;
    int fallen=0,fight=0,checkpoint=0;
    for(int i=10;i<12000;i++){
        if(page==GUIDE_LOAD)break;
        advance(pulse(i));
        if(page==GUIDE_COMBAT || page==GUIDE_OPEN_BAR)fight=1;
        if(fight && !ram16(0x99a) && (ram8(0x8fa)&1))fallen=1;
        if(seen_over && !checkpoint){
            check(fallen && history_save(),"manual save during Game Over");
            checkpoint=g_frame_count;
        }
    }
    check(fight && fallen && checkpoint && seen_over==1 && page==GUIDE_LOAD,"real lethal hit and Game Over leading to Load");
    encounters++;
    if(resume_midway) {
        check(history_load(0) && g_frame_count==checkpoint,"restore Game Over manual save");loads++;
        title_reset_input();ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);page=GUIDE_WAIT;
        for(int i=0;i<4000 && page!=GUIDE_LOAD;i++)advance(pulse(i));
        check(page==GUIDE_LOAD && (ram8(0x8fa)&1),"reach Continue again");
    }
    wait_ticks(50);
    if(empty) {
        // An empty slot must neither load stale party data nor trap input.
        advance(CONFIRM);wait_ticks(100);
        check(page==GUIDE_LOAD && !ram16(0x99a),"empty slot refused");
        if(mouse_mode){click(100,100,1);advance(0);}else advance(CANCEL);
        for(int i=0;i<2000 && page!=GUIDE_TITLE_NEW;i++){
            if(i>90 && i<700 && !(i%25))click(128,100,0);
            advance(0);
        }
        check(page==GUIDE_TITLE_NEW,"back from empty Load to New Game");
        wait_ticks(40);advance(CONFIRM);
        for(int i=0;i<1700 && page!=GUIDE_NEXT && page!=GUIDE_NEW_NAME;i++)advance(0);
        check(page==GUIDE_NEXT || page==GUIDE_NEW_NAME,"begin a new game after losing");
        title_returns++;
    } else {
        if(mouse_mode){ui_mouse_move(100,130);wait_ticks(25);click(100,130,0);advance(0);}
        else advance(CONFIRM);
        map_again();
    }
    check(history_load(1) && g_frame_count==before,"reload previous manual save");loads++;
    title_reset_input();ui_map_reset();ui_pointer_cancel();ui_begin_targets(NULL);page=GUIDE_WAIT;
    wait_ticks(18);
    check(completed()==progress && !(ram8(0x8fa)&1),"pre-loss history and Lord restored");
    if(stage)check(ui_map_active() && page==GUIDE_PLAY,"pre-loss state playable");
    else {
        for(int f=0;f<1200 && page!=GUIDE_BAR;f++)advance(page==GUIDE_OPEN_BAR?CONFIRM:0);
        check(page==GUIDE_BAR,"tutorial combat resumed from pre-loss state");
        advance(CANCEL);
    }
}
static void bar_command(int key) {advance(key);wait_ticks(15);}
static int retreat(int wait,int dismiss) {
    int reached=0;
    for(int i=0;i<wait;i++) {
        if(page==GUIDE_BAR){reached=1;break;}
        if(page==GUIDE_OPEN_BAR) {
            if(mouse_mode){click(115,100,1);advance(0);}
            else advance(CONFIRM);
            continue;
        }
        if(page==GUIDE_WORLD_MENU || page==GUIDE_WORLD)break;
        advance(pulse(i));
    }
    if(!reached)return 0;
    int x=ram8(RAM_BATTLE_CMD_X0)+8;
    if(mouse_mode) {
        ui_mouse_move(x+32,117);wait_ticks(20);
        check(ram8(RAM_BATTLE_CMD_SEL)==2,"retreat selected by hover");
        click(x+32,117,dismiss);advance(0);
    } else {
        bar_command(0x100);bar_command(0x100);
        check(ram8(RAM_BATTLE_CMD_SEL)==2,"retreat selected by pad");
        advance(dismiss?CANCEL:CONFIRM);
    }
    if(dismiss){
        for(int i=0;i<80 && page==GUIDE_BAR;i++)advance(0);
        check(page!=GUIDE_BAR && !ram8(0xf92a),"cancel retreat without leaving fight");
        return 1;
    }
    int prior=exit_fight;
    opp=ram8(0xf93e);
    for(int i=0;i<1250 && exit_fight==prior;i++)advance(pulse(i));
    check(exit_fight==prior+1 && ram8(0xf928)==1 && !ram8(0xf929) && ram8(0xf92a)==1,
          "native retreat exit");
    check(!seen_over && completed()==progress && !(ram8(0x8fa)&1),"retreat without stage clear or Lord death");
    encounters++;opponents[opp]++;contact++;
    return 1;
}
static void ordinary_loss(int cancel) {
    // No setup writes. Remain at HQ and let the first marching enemy
    // attack. Retreating at headquarters exposes it to capture.
    if(cancel)check(retreat(6200,1),"open and cancel battle command");
    check(retreat(6200,0),"field encounter and retreat");
    map_again();
}
static void simultaneous(void) {
    // Two deployed enemies reach headquarters in one update. Their
    // orders, choice of opponent, knockback and turn order are native.
    for(int k=11;k<=12;k++) {
        check(ram16(0x18af+2*k)!=32767,"deployed enemy");
        memcpy(g_wram+0x18af+2*k,g_wram+0x18af,2);
        memcpy(g_wram+0x18d9+2*k,g_wram+0x18d9,2);
    }
    memset(opponents,0,sizeof opponents);contact=0;
    for(int i=0;i<8;i++) {
        if(!retreat(6500,0))break;
        if(opponents[27] && opponents[28])break;
    }
    check(contact>=2 && opponents[27] && opponents[28],"resolve contact with both arriving enemies");
    for(int i=0;i<3000 && page!=GUIDE_PLAY && page!=GUIDE_OPEN_BAR && page!=GUIDE_WORLD;i++)advance(pulse(i));
    check(page==GUIDE_PLAY || page==GUIDE_OPEN_BAR || page==GUIDE_WORLD,"fresh input after simultaneous contacts");
}
int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    check(o->no_sram && o->no_mods && getenv("FIXTURES"),"isolated game");
    const char *fixtures=getenv("FIXTURES");
    for(int i=0;i<4;i++)hook_register(HOOK_KEY(0,0x9893,i&1,i>>1),observe_assets,"observe Game Over");
    observe(0x9087,observe_exit);
    const char *which=getenv("DEFEAT_PART");
    int cases=0;
    if(getenv("DEFEAT_STAGE")) {
        // Optional sweep through other generated pre-battle checkpoints.
        int k=atoi(getenv("DEFEAT_STAGE"));
        check(k>=0 && k<=28,"stage selector");
        init(fixtures,k,1,k&1);game_over(!k,1);cases++;
        if(k)printf("PASS stage %d defeat, Game Over, Continue, map restart and manual saves.\n",k);
        else puts("PASS tutorial defeat, Game Over, empty Load, Back, New Game and manual recovery to playable combat.");
        return 0;
    }
    if(!which || strstr(which,"passive")) {
        // Wait at HQ with no fixture writes, allow three ordinary fights
        // and verify that the next opponent's command bar is responsive.
        init(fixtures,1,1,1);
        for(int i=0;i<25000 && exit_fight<3;i++)advance(pulse(i));
        check(exit_fight==3 && !seen_over && completed()==progress,"three consecutive fights");
        encounters+=exit_fight;
        check(retreat(6000,1),"cancel after three back-to-back engagements");
        printf("PASS three unmodified encounters and reopening and closing the next battle command bar.\n");
        cases++;
    }
    for(int i=0;i<4;i++) {
        int mouse=i&1,wide=i>>1;
        if(!which || strstr(which,"lord")){
            init(fixtures,1,wide,mouse);game_over(0,1);cases++;
            printf("PASS Lord defeat, Game Over, Continue, map restart, width %d, mouse %d.\n",wide,mouse);
        }
        if(!which || strstr(which,"empty")){
            init(fixtures,1,wide,mouse);game_over(1,1);cases++;
            printf("PASS Lord defeat without SRAM, Back and New Game, width %d, mouse %d.\n",wide,mouse);
        }
        if(!which || strstr(which,"hq")){
            init(fixtures,1,wide,mouse);ordinary_loss(wide);cases++;
            printf("PASS natural HQ attack, %sretreat, loss, map restart, width %d, mouse %d.\n",wide?"cancel, ":"",wide,mouse);
        }
        if(!which || strstr(which,"pair")){
            init(fixtures,1,wide,mouse);simultaneous();cases++;
            printf("PASS two enemies at HQ in one tick, %d completed retreats, width %d, mouse %d.\n",contact,wide,mouse);
        }
        if(getenv("DEFEAT_ONE"))break;
    }
    printf("PASS %d scenarios, %u encounters, %u Game Over screens, %u returns to world, %u stage reentries, %u title restarts, %u manual restores.\n",
           cases,encounters,gameovers,world_returns,retries,title_returns,loads);
    return 0;
}
