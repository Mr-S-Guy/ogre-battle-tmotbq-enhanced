// Headless animation-dispatch checks only. Linked instead of the headless loop.
// Include the implementation to inspect the game's private OAM and VRAM snapshots.
#include "video/ppu.c"
#include "probe.h"
#include <assert.h>
#include "platform/platform.h"
#include "platform/savestate.h"
#include "game/names.h"
#include "hook.h"
void run_frame(void);

static int fr, scan_mode, card_mode, card, card_id, card_started, card_code, card_effect;
static int card_done, card_shows, card_kind, card_handler, card_setup;
static const int expected_card[]={
    0x63,0xa0,0xa2,0xb8,0xb2,0xb3,0xb6,0xb9,0xb5,0xba,0xb4,
    0xbb,0xa4,0xbc,0x4c,0xa3,0xbd,0xbe,0xb1,0xb7,0xc0,0xbf
};

static int card_hook(void){
    unsigned pc=cpu.pc;
    if (scan_mode) {
        if (pc==0x8ab1 || pc==0xcdb5)
            printf("Frame %d  %s  side=%s  class=%u  slot=%u  save after %d frames\n",
                   fr,pc==0xcdb5?"card":"cast",g_wram[0xf934]?"P":"E",
                   g_wram[0xf938],g_wram[0xf939],fr-1);
        return 0;
    }
    if (!card_mode) return 0;
    if (pc==0xcdb5) {card_started++;card_id=cpu.a&255;}
    if (!card_started || card_done) return 0;
    if (pc==0x8ab1) card_done=1;
    if (pc==0xcfa3) card_setup++;
    if (pc==0x93c5) card_effect=cpu.x+1;
    if (pc==0xaaab) {
        card_shows++;
        card_code=g_wram[0xf93a];
        if (card_effect) card_kind=g_wram[0x1cf2]&127;
    }
    if (pc==0xaac2) card_handler=cpu.x+1;
    return 0;
}

static int alternate_hook(void){
    return (scan_mode || card_mode) ? card_hook() : qa_dispatch();
}

static void install(void){
    unsigned pc[]={0x8ab1,0x8aff,0x8b4e,0x9256,0x93b3,0x93c5,0xaaab,0xaac2,0xbd19,
                   0xcdb5,0xcfa3};
    for(size_t i=0;i<sizeof(pc)/sizeof(pc[0]);i++)
        hook_register(HOOK_KEY(3,pc[i],1,0),alternate_hook,"qa_animation");
}

static void load(const char *file){
    if(!state_load(file)){fprintf(stderr,"Cannot load %s\n",file);exit(2);}
    names_start(NULL);ui_map_reset();ui_pointer_cancel();ui_begin_targets("map cursor");
    ui_change_margin(128);
}

static void tick(int buttons){
    int16_t pcm[4096];
    ui_begin_tick(0,1);g_ppu_skip_render=1;g_joy[0]=buttons;
    run_frame();ui_end_frame();
    while(apu_take_samples(pcm,2048)){}
}

static int prepare(const char *mode){
    const char *file=getenv("QA_SEED");
    int frames=atoi(getenv("QA_FRAMES"));
    int inject=getenv("QA_DECK")!=NULL;
    scan_mode=1;
    load(file);
    if(inject)memset(g_wram+0xdbe,8,15);
    for(fr=1;fr<=frames;fr++)tick(inject && fr%16==2 ? 128 : 0);
    if(strcmp(mode,"scan")){
        if(strcmp(mode,"P") && strcmp(mode,"E") && strcmp(mode,"Px") &&
           strcmp(mode,"Es") && strcmp(mode,"C"))return 2;
        char out[16];snprintf(out,sizeof out,"%s.state",mode);
        if(!state_save(out)){fprintf(stderr,"Cannot save %s\n",out);return 2;}
    }
    return 0;
}

static unsigned target_mask(void){
    if(!cast.targets[0] || cast.targets[1])return 0;
    int original=cast.targets[0]-'0';
    unsigned mask=0;
    for(int i=0;i<10 && g_wram[0xf977+i]!=255;i++)
        if(g_wram[0xf982+i]<128 && !((g_wram[0xf982+i]^g_wram[0xf982+original])&1))
            mask|=1u<<i;
    return mask;
}

int __wrap_headless_run(const Options *o){
    (void)o;
    char file[1024],label[64];unsigned code;int slot,limit;
    setbuf(stdout,NULL);wide_capture=1;install();
    if(getenv("QA_PREPARE"))return prepare(getenv("QA_PREPARE"));
    FILE *obj=fopen(getenv("OBJ")?getenv("OBJ"):"objects.tsv","w");
    if(!obj)return 2;
    int fail=0;
    while(scanf("%1023s %63s %x %d %d",file,label,&code,&slot,&limit)==5){
        load(file);qa_reset(code,slot);
        card_mode=label[0]=='C';
        card_started=card_done=card_shows=card_effect=card_handler=card_setup=0;
        card_id=card_kind=card_code=-1;
        if(card_mode){
            card=atoi(label+1);
            if(card<0 || card>=22)return 2;
            g_wram[0xdbe]=card;
        }
        int visible=0,edge=0;
        unsigned mask=0;
        for(fr=1;fr<=limit;fr++){
            int tap=card_mode && fr>=17 && fr<=81 && fr%16==1;
            tick(tap?128:0);
            if(card_mode?card_done:cast.ended)break;
            if(!card_mode && fr==1)mask=target_mask();
            int seen=inspect_combat_objs(obj,label,fr);
            if(seen>1)edge++;
            if(seen)visible++;
        }
        int ok=visible>0;
        if(card_mode){
            ok=ok && card_started==1 && card_id==card && card_setup && card_shows &&
               card_done && card_code==expected_card[card] && (card_effect>0)==(card!=5);
        }else{
            ok=ok && cast.started && cast.ended && cast.show && cast.actual==(int)code &&
               !!cast.side==(label[0]=='P') &&
               (slot<0 || (cast.targets[0]=='0'+slot && !cast.targets[1]));
        }
        if(!ok)fail++;
        printf("%s\t%02x\t%s\t%03x\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n",
            label,card_mode?card_code:cast.actual,card_mode?"-":cast.targets,mask,
            card_mode?card_effect:cast.effect,card_mode?card_kind:cast.kind,
            card_mode?card_handler:cast.handler,fr-1,visible,edge,ok?"ok":"FAIL");
        fflush(obj);
    }
    fclose(obj);
    return fail?1:0;
}
