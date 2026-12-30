// HD7 integration test. The game supplies the questions, draws the text,
// moves its cursor and records each answer. Observe the actual result at
// the three call sites instead of treating a closed menu as success.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/wram.h"
#include "core/hooks.h"
#include "ui/ui.h"
extern const char *ui_owner;
extern int g_ppu_skip_render;
extern void run_frame(void);
static int result, site, samples, answers, seen[256];
static const char *checkpoint;
static int save_for_display;

static int observe(void) {
    result=ram8(RAM_CHOICE_RESULT);
    site=cpu.pc;
    return 0;
}
static void frame(void) {
    int16_t sound[4096];
    g_joy[0]=0;
    run_frame();
    while(apu_take_samples(sound,2048)>0) {}
    ui_end_frame();
}
static void click(int x,int y) {
    ui_mouse_move(x,y);
    ui_mouse_click(x,y,UI_CLICK_LEFT);
}
static void restore(const char *path) {
    assert(state_load(path));
    ui_map_reset();
    ui_pointer_leave();
    ui_begin_targets(NULL);
}
static void next_prompt(void) {
    ui_begin_targets(NULL);
    // Skip drawing during transitions. Render every tested prompt.
    g_ppu_skip_render=1;
    for(int f=0;f<1200;f++) {
        frame();
        if(!strcmp(ui_owner,"text choice")) {
            g_ppu_skip_render=0;
            for(int k=0;k<6;k++)frame();
            assert(state_save(checkpoint));
            return;
        }
        if(!strcmp(ui_owner,"text window: wait for OK / back")) {
            click(120,72);
            ui_begin_targets(NULL);
        }
    }
    fprintf(stderr,"Timed out at %s\n",ui_owner);
    abort();
}
static void verify_at(int x,int y,int expected) {
    ui_mouse_move(x,y);
    if(ui_hovered_target()!=expected) {
        fprintf(stderr,"At %d,%d got %d, expected %d. Name cursor=%u\n",
                x,y,ui_hovered_target(),expected,ram8(0x443));
        abort();
    }
    samples++;
}
static void test_choice(int pc,int n,int last) {
    next_prompt();
    assert(ram8(RAM_CHOICE_COUNT)==n);
    if(save_for_display)assert(state_save(getenv("DISPLAY_STATE")));
    if(n==3)seen[ram8(0xf937)]=1;
    for(int step=1;step<=n;step++) {
        int k=(last+step)%n;
        restore(checkpoint);
        frame();
        int x=n==3?80:pc==0xED86?(k?96:60):(k?120:76);
        int y=n==3?160+16*k:191;
        if(n==3) {
            for(int col=0;col<3;col++) {
                int px=(int[]){30,80,215}[col];
                for(int row=151;row<=200;row++)
                    verify_at(px,row,row<152 || row>=200?-1:(row-152)/16);
            }
        } else {
            verify_at(x,183,-1);
            verify_at(x,184,k);
            verify_at(x,199,k);
            verify_at(x,200,-1);
        }
        verify_at(x,y,k);
        for(int j=0;j<5;j++)frame();
        assert(ram8(RAM_CHOICE_INDEX)==k);
        result=-1;
        click(x,y);
        for(int j=0;j<30 && result<0;j++)frame();
        if(result!=k || site!=pc) {
            fprintf(stderr,"At %04X got answer %d at %04X, expected %d\n",pc,result,site,k);
            abort();
        }
        answers++;
    }
}
int __wrap_headless_run(const Options *o) {
    checkpoint=getenv("CHECKPOINT");
    assert(o->load_state && checkpoint && o->no_sram && o->no_mods);
    hook_register(HOOK_KEY(4,0xED86,1,0),observe,"name answer");
    hook_register(HOOK_KEY(4,0xEFA7,1,0),observe,"sex answer");
    hook_register(HOOK_KEY(4,0xF2C2,1,0),observe,"tarot answer");
    int unique=0, runs=0;
    for(int attempt=0;attempt<24 && (attempt<8 || unique<22);attempt++) {
        int len=1+attempt%8;
        runs++;
        restore(o->load_state);
        g_ppu_skip_render=1;
        // Vary name-entry timing on replays to see other questions.
        if(attempt>=8)for(int i=0;i<attempt*7;i++)frame();
        for(int j=0;j<len;j++) {
            for(int i=0;i<20;i++)frame();
            assert(!strcmp(ui_owner,"name entry"));
            click(52+16*(j%4),92);
        }
        for(int i=0;i<22;i++)frame();
        if(len<8)click(188,140); // END. An eight-letter name finishes automatically.
        test_choice(0xED86,2,0);
        test_choice(0xEFA7,2,len%2);
        for(int q=0;q<6;q++) {
            save_for_display=attempt==4 && q==0 && getenv("DISPLAY_STATE");
            test_choice(0xF2C2,3,(q+len)%3);
            save_for_display=0;
        }
        unique=0;
        for(int j=0;j<256;j++)unique+=seen[j];
        printf("PASS length %d, built-in alignment, both setup prompts and all three answers on six questions.\n",
               len);
        fflush(stdout);
    }
    assert(answers==runs*(4+6*3));
    printf("PASS %d recorded choices, %d pointer samples, %d distinct tarot question IDs.\n",answers,samples,unique);
    return 0;
}
