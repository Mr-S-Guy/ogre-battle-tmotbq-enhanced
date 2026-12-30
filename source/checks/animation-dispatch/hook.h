// QA only. Inject before the native targeting branch. Do not replace generated casts recursively.
#include "hooks.h"
struct cast_log {
  int code,target,started,ended,requested,side,caster,actual,effect,handler,kind,scan,show,damage;
  char targets[11];
};
static struct cast_log cast;
static int qa_dispatch(){
    unsigned a=cpu.pc;
    if(a==0x8ab1){if(cast.started)cast.ended=1;return 0;}
    if(cast.ended)return 0;
    if(a==0x8aff && !cast.started){
        cast.started=1;cast.side=g_wram[0xf934];cast.caster=g_wram[0xf939];
        if(cast.code>=0)cpu.a=(cpu.a&0xff00)|(g_wram[0]=cast.code);
    }
    if(!cast.started)return 0;
    if(a==0x8b4e){
        if(cast.target>=0 && g_wram[0xf9c9]==255 && g_wram[0xf9c8]<10){
            int t=cast.target;
            assert(t<10 && g_wram[0xf982+t]<128 && ((g_wram[0xf982+t]^g_wram[0xf934])&1)==0);
            g_wram[0xf9c8]=t;
        }
        cast.actual=g_wram[0xf93a];
        for(int i=0;i<10&&g_wram[0xf9c8+i]<10;i++)cast.targets[i]='0'+g_wram[0xf9c8+i];
    }
    if(a==0x93b3){cast.scan++;cast.actual=g_wram[0xf93a];}
    if(a==0x93c5)cast.effect=cpu.x+1;
    if(a==0xaaab)cast.show++;
    if(a==0xaac2)cast.handler=cpu.x+1;
    if(a==0x9256){if(cast.effect)cast.kind=g_wram[0x1cf2];}
    if(a==0xbd19)cast.damage++;
    return 0;
}
static void qa_install(){
    unsigned hooks[]={0x8ab1,0x8aff,0x8b4e,0x9256,0x93b3,0x93c5,0xaaab,0xaac2,0xbd19};
    for(int i=0;i<sizeof(hooks)/sizeof(hooks[0]);i++)hook_register(HOOK_KEY(3,hooks[i],1,0),qa_dispatch,"qa_dispatch");
}
static void qa_reset(int code,int target){
    cast=(struct cast_log){.code=code,.target=target,.kind=-1,.actual=-1};
}
