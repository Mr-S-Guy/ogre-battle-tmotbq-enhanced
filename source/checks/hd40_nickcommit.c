// Interrupt real native saves during multi-file commit.
#include <unistd.h>
#include <sys/wait.h>
#define __wrap_headless_run hd40_previous
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include "platform/paths.h"
#include "res/modsave.h"
static int armed;
static const char *target;
int __real_rename(const char*,const char*);
int __wrap_rename(const char*a,const char*b) {
    int r=__real_rename(a,b);
    if(!r && armed && !strcmp(strrchr(b,'/')+1,target))_Exit(71);
    return r;
}
int __wrap_headless_run(const Options *o){
    assert(!o->no_sram && o->no_mods && getenv("CHECKPOINTS") && getenv("HD40_TEMP") && !strcmp(paths_user(),getenv("HD40_TEMP")));
    setbuf(stdout,NULL);
    int tests=0;
    for(int i=0;i<12;i++){
        int slot=i%3;
        char path[2048];snprintf(path,sizeof path,"%s/save_%02d.state",getenv("CHECKPOINTS"),i+1);
        restore(path);
        for(int p=0;p<25;p++)tick(0,0);
        int id=1;while(id<100 && !names_allowed(id))id++;assert(id<100);
        char nick[9];snprintf(nick,sizeof nick,"QA%02d",i);
        assert(names_set(id,nick));
        slot_race(GUIDE_SAVE,slot);
        int did=0;
        for(int j=0;j<300;j++){
            tick(0,0);
            if(g_slot_writing)did++;
            else if(did)break;
        }
        assert(did && !g_slot_writing);
        modsave_put(slot,"audit.number",i+1);
        target=(const char*[]){"ogre.srm","ogre.srm.names","ogre.srm.mods","ogre.srm.pending"}[i/3];
        unsigned char prev[sizeof g_sram];
        char fpath[1240];paths_user_file(fpath,sizeof fpath,"ogre.srm");
        FILE *f=fopen(fpath,"rb");
        if(f){assert(fread(prev,1,sizeof prev,f)==sizeof prev);fclose(f);}
        pid_t pid=fork();assert(pid>=0);
        if(!pid){armed=1;sram_save();_Exit(70);}
        int result;assert(waitpid(pid,&result,0)==pid && WIFEXITED(result) && WEXITSTATUS(result)==71);
        unsigned char expect[sizeof g_sram];memcpy(expect,g_sram,sizeof g_sram);
        memset(g_sram,0,sizeof g_sram);sram_init(0);
        if(i<9){
            assert(!memcmp(expect,g_sram,sizeof expect));
            names_load_slot(slot);
            for(int j=0;j<4;j++){
                uint8_t b=0;
                if(!names_try(id*NICK_STRIDE+j,&b) || b!=nick[j]) {
                    printf("FAIL after %s commit: slot %d nickname %s missing, base save correct\n",target,slot+1,nick);abort();
                }
            }
            int m=0;assert(modsave_get(slot,"audit.number",&m) && m==i+1);
        }else assert(!memcmp(prev,g_sram,sizeof prev));
        assert(sram_save());
        printf("PASS interruption after %s slot %d\n",target,slot+1);tests++;
    }
    printf("PASS %d interruptions spanning native data, nickname and mod sidecars\n",tests);return 0;
}
