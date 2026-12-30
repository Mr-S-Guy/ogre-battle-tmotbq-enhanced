// Disposable --user directory only. Linux headless, wrap headless_run,
// rename and fwrite. No reader or writer is stubbed out.
#include <assert.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "core/snes.h"
#include "platform/platform.h"
#include "platform/savestate.h"
#include "platform/paths.h"

static int step,partial,crash,fail,done;
int __real_rename(const char*,const char*);
int __wrap_rename(const char *a,const char *b) {
    if(fail==2){errno=EIO;return -1;}
    int r=__real_rename(a,b);
    if(!r && crash && --step==0)_Exit(72);
    return r;
}
size_t __real_fwrite(const void*,size_t,size_t,FILE*);
size_t __wrap_fwrite(const void *p,size_t n,size_t k,FILE *f){
    if(fail==1 || (crash && !step)){
        size_t q=n*k;
        size_t cut=partial==0?0:partial==1?1024:partial==2?q-1:partial==3?q:((unsigned)partial*977u)%q;
        assert(__real_fwrite(p,1,cut,f)==cut);
        assert(!fflush(f));
        if(crash)_Exit(72);
        return cut/n;
    }
    return __real_fwrite(p,n,k,f);
}
static void killed(int slot,int where,int cut){
    pid_t p=fork();assert(p>=0);
    if(!p) {
        crash=1;step=where;partial=cut;
        if(slot==2)sram_init(0);
        else if(slot)history_save();
        else sram_save();
        _Exit(73);
    }
    int s;assert(waitpid(p,&s,0)==p && WIFEXITED(s) && WEXITSTATUS(s)==72);
    done++;
}
static void image(unsigned id){
    for(size_t i=0;i<sizeof g_sram;i++)g_sram[i]=(id+i*97+(id>>(i%13)))&255;
}
static void verify(unsigned id){
    unsigned char expected[sizeof g_sram];
    image(id);memcpy(expected,g_sram,sizeof expected);
    memset(g_sram,0,sizeof g_sram);sram_init(0);
    assert(!memcmp(expected,g_sram,sizeof expected));
}
static void slots(int top){
    for(int j=0;j<5;j++){
        assert(history_load(j) && g_frame_count==top-j);
    }
}
// The existing sparse-layout test covers failed rename rollback. Also
// kill the process at each successful rename and reboot independently.
static void sparse(void) {
    int before=done;
    for(int mask=0;mask<32;mask++) {
        int count=0,moves=1,values[5];
        for(int i=0;i<5;i++)if(mask&(1<<i)){
            if(i!=count+1)moves++;
            values[count++]=100-i;
        }
        for(int at=0;at<=moves;at++) {
            for(int i=0;i<5;i++){
                char path[1250];snprintf(path,sizeof path,"%s/ogre.state.%d",paths_user(),i);
                if(!i)paths_user_file(path,sizeof path,"ogre.state");
                if(mask&(1<<i)) {g_frame_count=100-i;assert(state_save(path));}
                else remove(path);
            }
            g_frame_count=200;
            killed(1,at,1);
            sram_init(0);
            int committed=at==moves;
            for(int i=0;i<5;i++) {
                if(i>=count+committed){assert(!history_load(i));continue;}
                int value=i==0 && committed?200:values[i-committed];
                assert(history_load(i) && g_frame_count==value);
            }
            g_frame_count=250;assert(history_save() && history_load(0) && g_frame_count==250);
        }
    }
    printf("PASS %d shutdowns covering all 32 sparse histories and subsequent saves\n",done-before);
}
static void bad_disk(void) {
    char path[1250];paths_user_file(path,sizeof path,"ogre.srm");
    unsigned char data[8193],got[8194];
    for(int i=0;i<8193;i++)data[i]=i*97;
    int sizes[]={0,1,1024,8191,8193};
    for(int j=0;j<5;j++){
        int n=sizes[j];FILE *f=fopen(path,"wb");assert(f && fwrite(data,1,n,f)==n && !fclose(f));
        memset(g_sram,0xee,sizeof g_sram);sram_init(0);
        for(int k=0;k<8192;k++)assert(g_sram[k]==0xee);
        assert(!sram_save());
        f=fopen(path,"rb");assert(f && fread(got,1,sizeof got,f)==n && !memcmp(data,got,n) && !fclose(f));
    }
    assert(!remove(path));sram_init(0);assert(sram_save());
    printf("PASS preserved five invalid lengths and wrote to a clean directory after restart\n");
}
int __wrap_headless_run(const Options *o){
    assert(!o->no_sram && getenv("HD40_TEMP") && !strcmp(paths_user(),getenv("HD40_TEMP")));
    int n=atoi(getenv("COUNT")?getenv("COUNT"):"5000");assert(n>=10 && !(n%2));
    int top=0;
    for(int i=0;i<5;i++){g_frame_count=++top;assert(history_save());}
    for(int i=0;i<n;i++){
        g_frame_count=top+1;
        int at=i%7;
        killed(1,at,i/7);
        if(at==6)top++;
        sram_init(0);slots(top);
        g_frame_count=++top;assert(history_save());slots(top);
    }
    printf("PASS history %d shutdowns, five ordered loads before and after every subsequent save\n",done);fflush(stdout);
    int last=1;image(last);assert(sram_save());
    for(int i=0;i<n;i++){
        image(++last);int commit=(i%5==4);
        killed(0,commit,i-i/5);verify(last-!commit);
        image(++last);assert(sram_save());verify(last);
    }
    printf("PASS SRAM %d shutdowns, verified complete old or new image, save and cold reread\n",n);
    for(fail=1;fail<=2;fail++){
        image(last+1);partial=1;assert(!sram_save());verify(last);
        assert(!history_save());slots(top);
    }
    fail=0;
    printf("PASS %d total writer interruptions plus short writes and failed replaces\n",done);
    // Re-enter recovery after termination during each of its five moves.
    for(int i=1;i<=5;i++){
        g_frame_count=top+1;killed(1,5,0);killed(2,i,0);sram_init(0);slots(top);
    }
    printf("PASS interruption of recovery at each move (%d total forced exits)\n",done);
    sparse();bad_disk();
    printf("PASS all %d forced exits\n",done);
    return 0;
}
