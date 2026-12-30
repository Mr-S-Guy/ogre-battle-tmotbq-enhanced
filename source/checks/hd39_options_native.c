// Both native Options panels. Traverse every ordered pair of their 72 legal
// settings using real clicks. Load and cancellation probes run before that walk.
// Test snapshots and all user writes stay inside the script's temporary folder.
#define SDL_MAIN_HANDLED
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/snes.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
extern void run_frame(void);
extern const char *ui_owner;
static unsigned frame;
static int field,fail;
static void tick(int key) {
    int16_t samples[4096];
    ui_begin_tick(0,1);
    g_joy[0]=key;
    g_ppu_skip_render=(frame%90)!=0;
    run_frame();
    ui_end_frame();
    while(apu_take_samples(samples,2048)>0){}
    assert(!cpu.stp);
    frame++;
}
static void wait_ticks(int count){while(count-->0)tick(0);}
static void click(int x,int y,int r) {
    ui_mouse_move(x,y);
    if(r<2)ui_mouse_click(x,y,r?UI_CLICK_RIGHT:UI_CLICK_LEFT);
}
static void load(void) {
    assert(state_load("panel.state"));
    ui_map_reset();
    ui_pointer_cancel();
    ui_begin_targets(NULL);
}
static void open_panel(void) {
    for(int i=0;i<320;i++){
        if(i==7)click(field?198:190,field?108:88,1);
        if(field) {
            if(i>=100 && i<=190 && (i-100)%30==0)click(112+((i-100)/30)*16,119,2);
            if(i==220)click(160,119,0);
        } else{
            if(i==100)click(127,105,2);
            if(i==130)click(127,105,0);
        }
        tick(0);
    }
    assert(!strcmp(ui_owner,field?"map options":"options"));
    assert(!pm_scene());
    assert(state_save("panel.state"));
}
static const int address[5]={0x165d,0x1659,0x165a,0x165b,0x165c};
static const int factor[5]={36,18,9,3,1};
static int value(int code,int row){return (code/factor[row])%(row<3?2:3);}
static int code_now(void) {
    int v=0;
    for(int i=0;i<5;i++){
        int k=ram8(address[i]);
        assert(k<(i<3?2:3));
        v+=factor[i]*k;
    }
    return v;
}
static int highlight(void){return ram8(field?0x474:0xcc);}
static void choose(int row,int v){
    click((row<3?136:128)+16*v,(field?16:56)+24*row+8,0);
}
static void options_cancellation(void){
    int base=code_now(),original=highlight(),total=0,errors=0,back=0,errors_back=0;
    assert(base==4 && !original);
    for(int margin=0;margin<=71;margin+=71) {
        ui_change_margin(margin);
        for(int row=1;row<5;row++)for(int v=0;v<(row<3?2:3);v++){
            if(value(base,row)==v)continue;
            load(); wait_ticks(5);
            choose(row,v);tick(0);
            assert(highlight()==row && code_now()==base);
            load();wait_ticks(55);
            errors+=(code_now()!=base || highlight()!=original);
            total++;
            choose(row,v);wait_ticks(55);
            assert(highlight()==row && code_now()==base+(v-value(base,row))*factor[row]);
            load();wait_ticks(5);
            choose(row,v);tick(0);
            click(24,24,1);wait_ticks(40);
            assert(!strcmp(ui_owner,"widget menu") && code_now()==base);
            click(160,119,2);wait_ticks(6);click(160,119,0);wait_ticks(65);
            assert(!strcmp(ui_owner,"map options"));
            errors_back+=(code_now()!=base || highlight()!=original);
            back++;
            // A failed load must leave the chosen setting in progress.
            load();wait_ticks(6);choose(row,v);tick(0);
            assert(!state_load("intentionally-absent.state"));wait_ticks(55);
            assert(code_now()==base+(v-value(base,row))*factor[row]);
        }
    }
    printf("%s battlefield Options. %d of %d pending changes leaked through a successful load, %d of %d leaked after right click and reopening. All fresh inputs and failed-load controls worked.\n",
        errors||errors_back?"FAIL":"PASS",errors,total,errors_back,back);
    fail+=errors+errors_back;
    load();wait_ticks(6);
}
static void rapid_options(void) {
    int lost=0,scene=0,attempts=0;
    for(int width=0;width<=71;width+=71){
        ui_change_margin(width);
        for(int enable=0;enable<2;enable++) for(int delay=3;delay<=45;delay+=3){
            load();wait_ticks(6);
            if(enable){choose(1,1);wait_ticks(60);}
            choose(1,!enable);
            for(int j=0;j<delay+65;j++){
                if(j==delay)choose(2,1);
                tick(0);
                scene+=pm_scene()!=0 || (guide_page(-1)&GUIDE_PAGE_MASK)!=(field?GUIDE_MAP_OPTION:GUIDE_OPTION);
            }
            assert(ram8(0x1659)==!enable);
            lost+=ram8(0x165a)!=1;
            attempts++;
        }
        if(field){
            // A late click from a closing menu must not reopen it.
            load();wait_ticks(6);
            click(24,24,1);wait_ticks(3);click(160,119,0);wait_ticks(60);
            assert(!strcmp(ui_owner,"widget menu"));
            // A queued change belongs to this state only.
            load();wait_ticks(6);choose(1,1);wait_ticks(8);choose(2,1);
            wait_ticks(12);load();wait_ticks(45);
            assert(code_now()==4);
            // A newer click supersedes a request during the transition.
            choose(1,1);wait_ticks(8);choose(2,1);wait_ticks(9);choose(2,0);wait_ticks(45);
            assert(code_now()==22);
        }
    }
    printf("%s %s Options. %d of %d follow-up effects clicks lost while changing music. %d ticks had the wrong guide or speed context.\n",
        lost||scene?"FAIL":"PASS",field?"battlefield":"world",lost,attempts,scene);
    fail+=lost+scene;
    load();wait_ticks(5);
}
static void music_navigation(void) {
    wait_ticks(6);
    assert(!strcmp(ui_owner,"music mode") && state_save("panel.state"));
    int row=ram8(0x7a2),errors=0,n=0;
    for(int margin=0;margin<=71;margin+=71) {
        ui_change_margin(margin);
        for(int steps=2;steps<=12;steps++)for(int delay=1;delay<steps;delay++){
            load();wait_ticks(4);
            ui_mouse_wheel(-steps);
            wait_ticks(delay);
            assert(ram8(0x7a2)!=row);
            load();wait_ticks(20);
            errors+=ram8(0x7a2)!=row;
            ui_mouse_wheel(-steps);wait_ticks(40);
            if(!errors)assert(ram8(0x7a2)==row+steps);
            n++;
        }
    }
    printf("%s Music Mode list. %d of %d scrolls moved the selection after load. Only navigation was used.\n",
        errors?"FAIL":"PASS",errors,n);
    fail+=errors;
}
// De Bruijn cycle of order 2 over all legal combinations. Include self-pairs.
// Click all five rows for each visit, rotating the first row.
static int visits,pairs[72][72],last=-1;
static void apply(int code) {
    if(last>=0)assert(last==code_now() && !pairs[last][code]++);
    for(int z=0;z<5;z++) {
        int i=(visits+z)%5,target=value(code,i);
        int before=code_now(),expected=before+(target-value(before,i))*factor[i];
        choose(i,target);
        wait_ticks(i==1 && expected!=before?55:field?7:3);
        if(code_now()!=expected || highlight()!=i || pm_scene()){
            fprintf(stderr,"Wrong row or value, field %d, visit %d, code %d->%d, got %d, row %d->%d, scene %d\n",
                    field,visits,before,expected,code_now(),i,highlight(),pm_scene());
            abort();
        }
    }
    assert(code_now()==code);
    PauseMenu m={.open=1};
    pm_init(&m);pm_page(&m,PM_SPEED);
    pm_set(&m,2,1+(visits%4));pm_set(&m,3,1+(visits/4)%4);
    pm_set(&m,0,visits%101);pm_set(&m,1,(97*visits)%101);
    assert(code_now()==code);
    last=code;
    visits++;
}
static void test_pairs(void) {
    for(int a=0;a<72;a++) {
        ui_change_margin(71*(a%2));
        apply(a);
        for(int b=a+1;b<72;b++){apply(a);apply(b);}
    }
    apply(0);
    assert(visits==5185);
    for(int a=0;a<72;a++)for(int b=0;b<72;b++)assert(pairs[a][b]==1);
    printf("PASS %s Options. 72 settings combinations, 5184 ordered transitions, 25925 value clicks, all five settings and active highlights checked on each click. HD slider changes preserved the native values.\n",
           field?"battlefield":"world");
}
int __wrap_headless_run(const Options *opts) {
    setbuf(stdout,NULL);
    assert(opts->no_sram && opts->no_mods && opts->load_state);
    if(getenv("CHECK_MUSIC_LIST"))music_navigation();
    else {
        field=!!getenv("CHECK_FIELD");
        open_panel();
        if(field)options_cancellation();
        rapid_options();
        if(!getenv("FAST"))test_pairs();
    }
    return fail?1:0;
}
