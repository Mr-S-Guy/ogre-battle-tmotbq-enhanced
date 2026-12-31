// Offline Linux test. Built only by checks/hd38_campaign.sh, never by the game.
// All CPU/APU ticks execute. Render occasional frames to keep the run affordable.
// Inputs after the mouse-only tutorial use original map targets and gamepad bits.
// The assists in prepare_encounter, soften_boss and stage_event are for coverage.
// No assignment to the current stage, completed stages or ending number.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/snes.h"
#include "core/hooks.h"
#include "core/wide.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "game/title_screen.h"
#include "game/name_session.h"
#include "game/names.h"
#include "game/guide_page.h"
#include "ui/ui.h"

extern void run_frame(void);
static int frame, page;
static unsigned long long audio_frames;
enum { CONFIRM=0x80, CANCEL=0x8000, START=0x1000, FINAL=24 };
static const unsigned order[]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,25,26,27,28,24};
static const int scenes[]={0xB97C,0xBA7D,0xBB1E,0xBBBF,0xBBEB,0xBC12,0xBC48,0xBC7E,0xBC9C,0xBCCD,0xBCFF,0xBD24};

static void tick(int keys, int render) {
    int16_t samples[4096];
    int got;
    g_ppu_skip_render=!render;
    g_joy[0]=keys;
    run_frame();
    assert(!cpu.stp);
    while ((got=apu_take_samples(samples,2048))>0) audio_frames+=got;
    ui_end_frame();
    frame++;
#ifdef HD40_DESKTOP
    desktop_preparation(frame);
#endif
    page=guide_page(-1)&GUIDE_PAGE_MASK;
}

static void click(int x, int y, int right) {
    ui_mouse_move(x,y);
    if(right!=2) ui_mouse_click(x,y,right ? UI_CLICK_RIGHT : UI_CLICK_LEFT);
}

static unsigned completed(void) {
    unsigned z=0;
    for(int i=0;i<29;i++) if(ram8(0x1723+i)) z|=1u<<i;
    return z;
}

static void snapshot(const char *tag,int n) {
    char path[64];
    snprintf(path,sizeof path,"%s_%02d.state",tag,n);
    assert(state_save(path));
}

static void observe(int pc,int (*fn)(void)) {
    for(int k=0;k<4;k++){
        unsigned key=HOOK_KEY(5,pc,k&1,k>>1);
        if(!hook_find(key)) hook_register(key,fn,"campaign test observation");
    }
}

static void tutorial(const Options *o) {
    int saves=0, battle=0, questions=0, prior=-1;
    while(frame<84000){
        for(int c=0;c<o->nclicks;c++) if(o->clicks[c].f==frame)
            click(o->clicks[c].x,o->clicks[c].y,o->clicks[c].r);
        tick(0,frame%120==0 || frame==81999 || frame==83999);
        if(frame==1200) snapshot("opening",0);
        if(frame==3330) snapshot("title",0);
        if(frame==4100) snapshot("name",0);
        if(frame==5506) snapshot("question",0);
        if(frame==9150) snapshot("tarot",0);
        if(frame==12212) snapshot("widget",0);
        if(page==GUIDE_QUESTION && page!=prior) questions++;
        if(page==GUIDE_COMBAT && !battle) { battle=1; snapshot("combat",0); }
        if(frame==13000) { assert(page==GUIDE_PLAY && ui_map_active()); snapshot("field",0); }
        if(page==GUIDE_SAVE && !saves) { saves++; snapshot("save",0); }
        assert(page!=GUIDE_LOAD);
        prior=page;
        if(frame==82100) snapshot("world",0);
    }
    assert(questions==6 && battle && saves && completed()==1 && ram8(0x15fc)==1);
    assert(state_save("entry1.state"));
    printf("PASS tutorial and first save by mouse, %d frames, %d question entries\n",frame,questions);
}

// Strengthen the opening squad, place it at enemy HQ, and provide the four
// optional gate discoveries. Stage selection and victory still use the game.
static void prepare_encounter(int stage) {
    int gate=stage==10 ? 0 : stage==11 ? 1 : stage==15 ? 3 : stage==17 ? 4 : -1;
    if(gate>=0) g_wram[0x1741+gate]=1;
    for(int i=0;i<144;i++){
        if(i==48) ui_change_margin(0);
        if(i==96) ui_change_margin(71);
        ui_pan_x=i<72 ? -120 : 120;
        ui_pan_y=i<72 ? 84 : -84;
        tick(0,i%4==0);
    }
    ui_pan_x=ui_pan_y=0;
    for(int i=0;i<5;i++){
        int id=ram8(0xe81+i);
        if(id>=100) continue;
        g_wram[0xf24c+id]=g_wram[0xf2ec+id]=g_wram[0xf38c+id]=250;
        ram8_set(0x99a+2*id,231); ram8_set(0x99b+2*id,3);
        ram8_set(0xada+2*id,231); ram8_set(0xadb+2*id,3);
    }
    for(int i=0;i<2;i++){
        int id=ram8(0xefe + i);
        if(id<100||id>=160) continue;
        ram8_set(0x99a+2*id,1); ram8_set(0x99b+2*id,0);
    }
    memcpy(g_wram+0x18af,g_wram+0x18af+20,2);
    memcpy(g_wram+0x18d9,g_wram+0x18d9+20,2);
}

static void soften_boss(void) {
    // Cap living opponents' health without reviving defeated characters.
    for(int z=100;z<105;z++) if(ram16(0x99a+z*2)>1){
        ram8_set(0x99a+z*2,1);
        ram8_set(0x99b+z*2,0);
    }
}

static int stage, last_battle, wins, finale, credits, story, seen_battle, seen_save;
static int stage_event(void) {
    switch(cpu.pc) {
    case 0xA4D5: wins++; break;
    case 0xC776: finale=frame; break;
    case 0xC132: if(finale) story=cpu.x; break;
    case 0xC832: credits=frame; break;
    case 0x9087:
        if(ram8(0xca)==7) {
            last_battle=frame;
            // Only stage 4. Repeated hits did not remove its last opponents.
            if(stage==4) {
                g_wram[0x95e]|=1;
                g_wram[0x95f]|=1;
            }
        }
        break;
    }
    return 0;
}

static int pulse(int i) {
    if(i%20) return 0;
    switch(page){
    case GUIDE_OPEN_BAR: case GUIDE_RESULTS: case GUIDE_PLAY: case GUIDE_WORLD:
    case GUIDE_WAIT: case GUIDE_COMBAT: return 0;
    case GUIDE_BAR: case GUIDE_PLAN: case GUIDE_DECK: case GUIDE_TACTICS:
    case GUIDE_WORLD_MENU: case GUIDE_SAVE_MENU: return CANCEL;
    default: return CONFIRM;
    }
}

static void await_map(int target,int limit) {
    int stable=0;
    for(int i=0;i<limit;i++){
        if(target==GUIDE_WORLD && ram8(0x15fc)==stage) soften_boss();
        tick(pulse(i),i%40==0);
        if(ram8(0x15fc)==stage){
            if(page==GUIDE_COMBAT && !seen_battle) { seen_battle=1; snapshot("combat",stage); }
            if(page==GUIDE_SAVE && !seen_save) { seen_save=1; snapshot("save",stage); }
            assert(page!=GUIDE_LOAD);
        }
        if(page==target && (target==GUIDE_PLAY ? ui_map_active() : ui_world_active)) stable++;
        else stable=0;
        if(stable>=18) return;
    }
    fprintf(stderr,"stage %d timed out waiting for %d, page %d, frame %d\n",stage,target,page,frame);
    abort();
}

static void complete_stage(void) {
    int saved_story=0, before=wins;
    unsigned flags=completed();
    int start=frame;
    assert(!(flags&(1u<<stage)));
    seen_battle=seen_save=0;
    if(stage!=1){
        await_map(GUIDE_WORLD,400);
        // The map must list an available stage. Pick it with the actual mouse target.
        assert(ram8(0x17000+stage)==1);
        int x=ram8(0x446+stage*2)-2, y=ram8(0x4a7+stage*2)-4;
        ui_mouse_move(x,y);
        for(int i=0;i<24;i++) tick(0,1);
        click(x,y,0);
    }
    await_map(GUIDE_PLAY,6000);
    assert(ram8(0x15fc)==stage);
    snapshot("field",stage);
    prepare_encounter(stage);
    if(stage!=FINAL) {
        await_map(GUIDE_WORLD,29000);
        assert(seen_save);
        snapshot("world",stage);
    } else {
        for(int j=0;j<59000;j++){
            if(!finale) soften_boss();
            tick(pulse(j),j%60==0);
            if(page==GUIDE_COMBAT && !seen_battle) { seen_battle=1; snapshot("combat",stage); }
            if(finale && !saved_story) { snapshot("story",stage); saved_story=1; }
            if(credits && frame-credits==220) snapshot("credits",stage);
            if(credits && frame-credits==11000) snapshot("roll",stage);
            if(credits && page==GUIDE_RESULTS) break;
        }
        int end=ram8(0x1668);
        assert(finale && credits && end<12 && scenes[end]==story && page==GUIDE_RESULTS);
        assert(completed()==0x1fffffff);
        printf("PASS finale %d scene %04X, credits %d, results %d\n",end,story,credits,frame);
        snapshot("final",stage);
    }
    assert(completed()==(flags|(1u<<stage)) && wins==before+1 && last_battle>start && seen_battle);
    printf("PASS stage %02d complete, flags %08X, %d frames\n",stage,completed(),frame-start);
}

static void campaign(int resume) {
    wide_capture=1;
    ui_change_margin(71);
    observe(0xA4D5,stage_event);
    observe(0xC776,stage_event);
    observe(0xC132,stage_event);
    observe(0xC832,stage_event);
    observe(0x9087,stage_event);
    for(int n=resume?3:0;n<(resume?28:3);n++){
#ifdef HD40_ROUTE
        stage=hd40_choose(n);
#else
        stage=order[n];
#endif
        complete_stage();
    }
    printf("PASS %d stages, %d ticks, %llu audio sample frames\n",wins,frame,audio_frames);
}

// Independent branches in fresh processes from one common state that the
// game produced on entering the finale. Entries match tests/run_ending_check.py.
static int goal, selected;
static int branch_event(void) {
    if(cpu.pc==0xB932){
        assert(!selected);
        selected=frame;
        // Remove requirements already met by this particular party.
        for(int k=0;k<100;k++){
            int cls=ram8(0x7ba+k);
            if(cls==99 || cls==103 || cls==125) g_wram[0x7ba+k]=1;
        }
        // There are 100 roster slots but only 63 item/quantity pairs.
        // The stage number follows the final pair at 0x15fc.
        for(int k=0;k<63;k++){
            int id=ram8(0x157e + 2*k);
            if((id>=186 && id<200) || id==7) g_wram[0x157e + 2*k]=1;
        }
        int total=goal==0 ? 15 : goal<=2 ? 3 : 0;
        for(int k=0;k<total;k++){
            g_wram[0x157e + 2*k]=k==total-1 ? 7 : 186+k;
            g_wram[0x157f+2*k]=1;
        }
        if(goal==0||goal==3) g_wram[0x7ba+90]=103;
        if(goal==0||goal==4||goal==7) g_wram[0x7ba+92]=99;
        if(goal==9) g_wram[0x7ba+94]=125;
        g_wram[0xc1a]=goal>=8 ? 0 : 60;
        g_wram[0x157c]=goal<7 ? 65 : goal==7 ? 64 : goal==8 ? 50 : 49;
        g_wram[0xf42c]=goal==11 ? 49 : 50;
        g_wram[0xf620]=goal==2 || goal==4 || (goal>=6 && goal<=9);
    }
    if(cpu.pc==0xC132 && selected && !story){
        story=cpu.x;
        assert(story==scenes[goal] && ram8(0x1668)==goal);
    }
    if(cpu.pc==0xC832) credits=frame;
    return 0;
}

static void branch(void) {
    assert(getenv("ENDING"));
    goal=atoi(getenv("ENDING"));
    assert(goal>=0 && goal<12);
    observe(0xB932,branch_event);
    observe(0xC132,branch_event);
    observe(0xC832,branch_event);
    while(frame<49000){
        tick(frame%20==0 ? CONFIRM : 0, frame%90==0);
        if(credits && page==GUIDE_RESULTS) break;
    }
    assert(selected && story && credits && page==GUIDE_RESULTS);
    printf("PASS ending %02d scene %04X credits +%d results +%d\n",goal,story,credits,frame);
}

static int titles;
static int observe_title(void) { titles++; return 0; }

static void restore(const char *src) {
    assert(state_load(src));
    title_reset_input();
    ui_map_reset();
    ui_pointer_cancel();
    ui_begin_targets(NULL);
    titles=0;
}

static void results(const char *src) {
    observe(0xAD4F,observe_title);
    for(int t=0;t<4;t++){
        restore(src);
        uint8_t sram[sizeof g_sram];
        memcpy(sram,g_sram,sizeof sram);
        for(int i=0;i<100;i++){
            if(i==30) ui_mouse_click(128,100,UI_CLICK_RIGHT);
            else if(i==74) ui_mouse_click(128,100,UI_CLICK_MIDDLE);
            tick(i<16 ? CONFIRM : i==46 ? CANCEL : i==81 ? START : 0,i%5==0);
        }
        assert(page==GUIDE_RESULTS && !titles);
        if(!t){
            puts("PASS held confirm on entry, cancel, Start, middle and right click retained results");
            continue;
        }
        if(t==1) click(128,100,0);
        for(int i=0;i<2100;i++){
            if(i>=140 && i<800 && i%25==0) click(128,100,0);
            tick((t==2 && i==0)||(t==3 && i<24) ? CONFIRM : 0, i%20==0);
            if(page==GUIDE_TITLE_BOTH || page==GUIDE_TITLE_NEW) break;
        }
        assert(titles==1 && (page==GUIDE_TITLE_BOTH || page==GUIDE_TITLE_NEW));
        assert(!memcmp(sram,g_sram,sizeof sram));
        printf("PASS %s returned to title exactly once, SRAM identical\n",
               t==1 ? "left click" : t==2 ? "single confirm" : "sustained confirm");
    }
    if(page==GUIDE_TITLE_BOTH) {
        click(163,125,0);
        for(int i=0;i<1600;i++){
            tick(0,i%16==0);
            if(page==GUIDE_LOAD || page==GUIDE_SAVE) break;
        }
        assert(page==GUIDE_LOAD && ram8(0xca)!=2);
        puts("PASS Continue shows LOAD GAME");
        click(100,130,0);
        for(int i=0;i<1800;i++){
            if(page==GUIDE_WORLD_MENU) click(128,100,1);
            tick(i%40==30 ? CONFIRM : 0,i%20==0);
            if(page==GUIDE_WORLD) break;
        }
        assert(page==GUIDE_WORLD && completed()==0x1effffff);
        printf("PASS Continue resumed world map from slot 1, flags %08X\n",completed());
    }
}

// Clicking an unselected slot moves the highlight and confirms it on a
// later poll. Loading a state in that interval must cancel the old click.
static void slot_race(int screen, int target) {
    int other=(target+1)%3;
    ui_mouse_move(100,130+34*target);
    for(int i=0;i<25;i++) tick(0,i==24);
    assert(page==screen && ram8(0x7a2)==target);
    assert(state_save("selected.state"));
    ui_mouse_move(100,130+34*other);
    for(int i=0;i<25;i++) tick(0,i==24);
    assert(page==screen && ram8(0x7a2)==other);
    click(100,130+34*target,0);
    for(int i=0;i<8 && ram8(0x7a2)!=target;i++) tick(0,0);
    assert(ram8(0x7a2)==target);
    restore("selected.state");
    uint8_t sram[sizeof g_sram];
    memcpy(sram,g_sram,sizeof sram);
    for(int i=0;i<220;i++) tick(0,i%30==0);
    assert(page==screen && !memcmp(sram,g_sram,sizeof sram));
    ui_mouse_move(100,130+34*other);
    for(int i=0;i<25;i++) tick(0,i==24);
    assert(page==screen && ram8(0x7a2)==other);
    click(100,130+34*target,0);
}

static void slot_tests(const char *src) {
    for(int slot=0;slot<3;slot++) {
        restore(src);
        for(int i=0;i<25;i++) tick(0,0);
        unsigned progress=completed();
        assert(page==GUIDE_SAVE);
        slot_race(GUIDE_SAVE,slot);
        for(int i=0;i<700 && page!=GUIDE_WORLD_MENU && page!=GUIDE_WORLD;i++) tick(0,i%25==0);
        assert(page==GUIDE_WORLD_MENU || page==GUIDE_WORLD);
        assert(completed()==progress);
        request_soft_reset();
        for(int i=0;i<2000;i++){
            if(i>=140 && i<800 && i%25==0) click(128,100,0);
            tick(0,i%25==0);
            if(page==GUIDE_TITLE_BOTH) break;
        }
        assert(page==GUIDE_TITLE_BOTH);
        click(163,125,0);
        for(int i=0;i<1600 && page!=GUIDE_LOAD;i++) tick(0,i%16==0);
        assert(page==GUIDE_LOAD);
        slot_race(GUIDE_LOAD,slot);
        for(int i=0;i<1800 && page!=GUIDE_WORLD;i++){
            if(page==GUIDE_WORLD_MENU) click(128,100,1);
            tick(0,i%20==0);
        }
        assert(page==GUIDE_WORLD && completed()==progress);
        printf("PASS slot %d, restored save/load screens rejected stale clicks, fresh clicks restored %08X\n",slot+1,progress);
    }
}

// World menu, Save submenu, vertical slot column, battle command bar.
static void icon_race(int screen, int addr, int target, int x, int y, int back_x, int back_y) {
    assert(page==screen);
    ui_mouse_move(x,y);
    for(int i=0;i<32;i++) tick(0,i==31);
    assert(page==screen && ram8(addr)==target);
    assert(state_save("highlight.state"));
    ui_mouse_move(back_x,back_y);
    for(int i=0;i<32;i++) tick(0,i==31);
    assert(page==screen && ram8(addr)!=target);
    click(x,y,0);
    for(int i=0;i<8 && ram8(addr)!=target;i++) tick(0,0);
    assert(ram8(addr)==target);
    restore("highlight.state");
    uint8_t sram[sizeof g_sram];
    memcpy(sram,g_sram,sizeof sram);
    for(int i=0;i<96;i++) tick(0,i%24==0);
    assert(page==screen && ram8(addr)==target && !memcmp(sram,g_sram,sizeof sram));
    ui_mouse_move(back_x,back_y);
    for(int i=0;i<32;i++) tick(0,i==31);
    assert(page==screen && ram8(addr)!=target);
    click(x,y,0);
    for(int i=0;i<100;i++) tick(0,i%20==0);
    assert(page!=screen);
    printf("PASS screen %d ignored pre-load click and accepted fresh input, reached screen %d\n",screen,page);
}
static void rows(void) {
    for(int i=0;i<25;i++) tick(0,0);
    click(100,100,1);
    for(int i=0;i<60;i++) tick(0,i%20==0);
    icon_race(GUIDE_WORLD_MENU,0x7a2,2,144,100,112,100);
    icon_race(GUIDE_SAVE_MENU,0x7a2,0,120,100,136,100);
    icon_race(GUIDE_SAVE,0xcc,1,120,120,120,103);
}
static void bar(void) {
    for(int i=0;i<1600 && page!=GUIDE_BAR;i++){
        if(page==GUIDE_OPEN_BAR) click(115,100,1);
        tick(0,i%40==0);
    }
    assert(page==GUIDE_BAR);
    int x=ram8(RAM_BATTLE_CMD_X0)+8;
    icon_race(GUIDE_BAR,RAM_BATTLE_CMD_SEL,2,x+32,117,x+48,117);
}

static void idle(int ticks) {
    for(int i=0;i<ticks;i++) tick(0,i%40==0);
}

// Move the mouse back to the other word while the title cards turn.
static void title_selection(const char *src) {
    for(int want=0;want<2;want++) {
        restore(src);
        request_soft_reset();
        for(int i=0;i<1800;i++) {
            if(i>=130 && i<800 && i%25==0) click(128,100,0);
            tick(0,i%25==0);
            if(page==GUIDE_TITLE_BOTH) break;
        }
        assert(page==GUIDE_TITLE_BOTH);
        int x=want ? 164 : 79, other=want ? 79 : 164;
        ui_mouse_move(other,125);
        idle(110);
        click(x,125,0);
        idle(4);
        ui_mouse_move(other,125);
        for(int i=0;i<1300;i++){
            tick(0,i%32==0);
            if(page==GUIDE_LOAD || page==GUIDE_NEXT) break;
        }
        assert(page==(want ? GUIDE_LOAD : GUIDE_NEXT));
        printf("PASS %s click followed by movement across the opposite option\n",want ? "Continue" : "New Game");
    }
}

static void scroll_selection(void) {
    wide_capture=1;
    ui_change_margin(71);
    idle(30);
    assert(page==GUIDE_WORLD);
    int x=ram8(0x446+4*2)-2, y=ram8(0x4a7+4*2)-4;
    ui_mouse_move(x,y);
    idle(25);
    assert(ram8(0x412)==15);
    assert(state_save("highlight_map.state"));
    for(int right=0;right<2;right++) {
        click(x-40,y-30,right);
        idle(1);
        restore("highlight_map.state");
        idle(900);
        assert(page==GUIDE_WORLD && completed()==15 && ram8(0x15fc)==3);
    }
    click(x,y,0);
    idle(900);
    assert(page==GUIDE_PLAY && ram8(0x15fc)==4);
    puts("PASS world map rejected old left and right clicks, new click entered stage 4");
}

static void widget_selection(void) {
    idle(16);
    assert(page==GUIDE_COMMAND);
    int k=ram16(RAM_WIDGET_FIRST), sel=ram16(RAM_WIDGET_FOCUS);
    assert(sel!=k && k<WIDGET_SLOTS && sel<WIDGET_SLOTS);
    int x=ram8(RAM_WIDGET_X+k)+6, y=ram8(RAM_WIDGET_Y+k)+6;
    int old_x=ram8(RAM_WIDGET_X+sel)+6, old_y=ram8(RAM_WIDGET_Y+sel)+6;
    ui_mouse_move(x,y);
    idle(20);
    assert(ram16(RAM_WIDGET_FOCUS)==k);
    assert(state_save("widget.state"));
    ui_mouse_move(old_x,old_y);
    idle(20);
    assert(ram16(RAM_WIDGET_FOCUS)==sel);
    click(x,y,0);
    idle(1);
    assert(ram16(RAM_WIDGET_FOCUS)==k);
    restore("widget.state");
    idle(96);
    assert(page==GUIDE_MEMBER && ram16(RAM_WIDGET_FOCUS)==k);
    click(x,y,0);
    idle(96);
    assert(page==GUIDE_DETAIL);
    puts("PASS unit command menu rejected an old click and opened the card on a fresh click");
}

static void grid_inputs(const char *src) {
    idle(20);
    assert(name_screen() && !ram8(0x442));
    name_type("ABCDE");
    idle(1);
    restore(src);
    idle(90);
    assert(name_screen() && !ram8(0x442));
    ui_mouse_move(66,74);
    idle(15);
    assert(ram8(0x440)==1 && !ram8(0x4a0));
    assert(state_save("letter.state"));
    ui_mouse_move(50,74);
    idle(15);
    click(66,74,0);
    idle(1);
    assert(ram8(0x440)==1 && !ram8(0x442));
    restore("letter.state");
    idle(90);
    assert(name_screen() && !ram8(0x442));
    puts("PASS restored New Game name grid rejected earlier queued letters and a stale fairy click");
    name_type("ABC");
    idle(1);
    FILE *bad=fopen("invalid.state","wb");
    assert(bad && fputs("incomplete",bad)>=0 && !fclose(bad));
    assert(!state_load("invalid.state"));
    idle(90);
    assert(ram8(0x442)==3 && ram8(0x85a)=='A' && ram8(0x85c)=='B' && ram8(0x85e)=='C');
    name_type("\bD");
    idle(30);
    assert(ram8(0x442)==3 && ram8(0x85e)=='D');
    puts("PASS failed load left input intact, Backspace and replacement worked");
}

static void rename_inputs(void) {
    int id=0;
    while(id<ARMY_SIZE && !names_allowed(id)) id++;
    assert(id<ARMY_SIZE);
    unsigned flags=completed();
    assert(rename_begin(id));
    name_type("TRAE");
    idle(2);
    assert(!state_load("missing.state"));
    idle(90);
    assert(rename_active() && ram8(0x442)==4);
    rename_cancel();
    assert(!rename_return() && completed()==flags);
    assert(rename_begin(id));
    name_type("TESX\bS\n");
    for(int i=0;i<130 && !rename_done();i++) tick(0,i%15==0);
    assert(rename_done() && rename_return() && !rename_active() && completed()==flags);
    for(int i=0;i<4;i++){
        uint8_t letter=0;
        assert(names_try(id*NICK_STRIDE+i,&letter) && letter=="TESS"[i]);
    }
    puts("PASS rename survived a failed load, cancelled, reopened, edited and accepted");
}

// The roster picker already has its own state-load guard. Keep this control
// alongside the other deferred-action cases.
static void picker_selection(void) {
    idle(25);
    click(100,100,1);
    idle(60);
    click(112,100,0);
    idle(450);
    assert(page==GUIDE_EDITOR);
    click(71,117,0);
    idle(250);
    assert(page==GUIDE_PICKER);
    ui_mouse_move(35,50);
    idle(20);
    assert(!ram16(RAM_WIDGET_FOCUS));
    assert(state_save("picker.state"));
    ui_mouse_move(35,115);
    idle(20);
    assert(ram16(RAM_WIDGET_FOCUS)==1);
    click(35,50,0);
    for(int i=0;i<8 && ram16(RAM_WIDGET_FOCUS);i++) tick(0,0);
    assert(!ram16(RAM_WIDGET_FOCUS));
    restore("picker.state");
    idle(96);
    assert(page==GUIDE_PICKER && !ram16(RAM_WIDGET_FOCUS));
    click(35,50,0);
    idle(96);
    assert(page!=GUIDE_PICKER);
    puts("PASS roster picker rejected an old click, fresh click entered unit details");
}

int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    assert(o->no_sram && o->no_mods);
    const char *job=getenv("JOB");
    assert(job);
    if(!strcmp(job,"tutorial")) { assert(!o->load_state); tutorial(o); return 0; }
    assert(o->load_state);
    if(!strcmp(job,"next")) campaign(0);
    else if(!strcmp(job,"resume")) campaign(1);
    else if(!strcmp(job,"results")) results(o->load_state);
    else if(!strcmp(job,"slots")) slot_tests(o->load_state);
    else if(!strcmp(job,"bar")) bar();
    else if(!strcmp(job,"rows")) rows();
    else if(!strcmp(job,"title")) title_selection(o->load_state);
    else if(!strcmp(job,"scroll")) scroll_selection();
    else if(!strcmp(job,"widget")) widget_selection();
    else if(!strcmp(job,"grid")) grid_inputs(o->load_state);
    else if(!strcmp(job,"rename")) rename_inputs();
    else if(!strcmp(job,"picker")) picker_selection();
    else if(!strcmp(job,"branch")) branch();
    else abort();
    return 0;
}
