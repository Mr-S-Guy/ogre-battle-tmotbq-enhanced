// GNU/Linux only. Use hd49_backups.sh with a private disposable profile.
#define __wrap_headless_run old_campaign
#include "hd38_campaign.c"
#undef __wrap_headless_run
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "platform/paths.h"
#include "res/fsutil.h"
#include "res/modsave.h"

static int kill_at,cut,writing;
int __real_mkdir(const char *,mode_t);
int __wrap_mkdir(const char *p,mode_t m) {
    int rc=__real_mkdir(p,m);
    if (!rc && strstr(p,"/backups/.writing-")) writing=1;
    return rc;
}
int __real_rename(const char *,const char *);
int __wrap_rename(const char *a,const char *b) {
    int final=strstr(a,"/backups/.writing-")!=NULL;
    if (final && cut==5) { errno=EIO;return -1; }
    int rc=__real_rename(a,b);
    if (final) {
        writing=0;
        if(!rc && kill_at==5)_Exit(75);
    }
    return rc;
}
size_t __real_fwrite(const void *,size_t,size_t,FILE *);
size_t __wrap_fwrite(const void *s,size_t n,size_t k,FILE *stream) {
    if (writing && cut && cut!=5 && --cut==0) {
        writing=0;
        return __real_fwrite(s,n,k/2,stream);
    }
    if (writing && kill_at && kill_at!=5 && --kill_at==0) {
        __real_fwrite(s,n,k/2,stream);fflush(stream);_Exit(75);
    }
    return __real_fwrite(s,n,k,stream);
}
static char profile[1024],install[1024];
static int latest(void) {
    char **names;
    int n=0,id=0,count=0;
    assert(!fs_list_dir("backups",&names,&n));
    for(int i=0;i<n;i++) {
        if(strncmp(names[i],"Campaign-",9))continue;
        count++;id=atoi(names[i]+9);
    }
    fs_list_free(names,n);
    assert(count==(id>5?5:id));
    return id;
}
static void copy(const char *from,const char *to) {
    uint8_t *src=NULL;size_t n=0;
    assert(!fs_read_file(from,&src,&n));
    FILE *f=fopen(to,"wb");assert(f);
    assert(fwrite(src,1,n,f)==n && !fclose(f));free(src);
}
static void same(const char *first,const char *second) {
    uint8_t *a=NULL,*b=NULL;size_t m,n;
    assert(!fs_read_file(first,&a,&m) && !fs_read_file(second,&b,&n));
    assert(m==n && !memcmp(a,b,m));free(a);free(b);
}
static void backup_path(char out[200],int i,const char *name) {
    snprintf(out,200,"backups/Campaign-%08d/%s",i,name);
}
static const char *files[]={"ogre.srm","ogre.srm.names","ogre.srm.mods"};
static void check_latest(int id) {
    assert(latest()==id && !sram_backup_failed() && !sram_blocked());
    char p[200];
    backup_path(p,id,"backup.txt");assert(fs_exists(p));
    for(int k=0;k<3;k++){
        backup_path(p,id,files[k]);same(files[k],p);
    }
}
static void reload(void) {
    memset(g_sram,0,sizeof g_sram);sram_init(0);
    assert(!sram_blocked());
}
static void restore_copy(int id,int slot,int unit,int key,const char *name) {
    char recovered[1200],from[200],target[1280];
    snprintf(recovered,sizeof recovered,"%s/test-restore-%d",profile,id);
    assert(!mkdir(recovered,0700));
    for(int i=0;i<3;i++){
        backup_path(from,id,files[i]);
        snprintf(target,sizeof target,"%s/%s",recovered,files[i]);
        copy(from,target);
    }
    paths_init(install,recovered);reload();
    assert(!sram_backup_failed());
    names_load_slot(slot);
    for(int k=0;name[k];k++){
        uint8_t b;assert(names_try(unit*NICK_STRIDE+k,&b) && b==name[k]);
    }
    int m=0;assert(modsave_get(slot,"test.id",&m) && m==key);
    paths_init(install,profile);reload();
}
static int real_save(int s,int key,const char *name,int expected) {
    char q[1300];
    snprintf(q,sizeof q,"%s/save_01.state",getenv("CHECKPOINTS"));restore(q);
    for(int i=0;i<25;i++)tick(0,0);
    int unit=1;
    while (unit<100 && !names_allowed(unit)) unit++;
    assert(unit<100 && names_set(unit,name));
    slot_race(GUIDE_SAVE,s);
    int seen=0;
    for(int i=0;i<400;i++){
        tick(0,0);
        if(g_slot_writing) { seen++;assert(!sram_save()); }
        else if(seen)break;
    }
    assert(seen && !g_slot_writing && modsave_put(s,"test.id",key));
    assert(sram_save()==expected);return unit;
}
static void change_only_mod(int i) {
    assert(modsave_put(0,"test.change",i));assert(sram_save());
}
static void verify_mod(int i) {
    int n=-1;assert(modsave_get(0,"test.change",&n) && n==i);
}
int __wrap_headless_run(const Options *o) {
    setbuf(stdout,NULL);
    assert(!o->no_sram && o->no_mods && getenv("BACKUP_TEST"));
    assert(!strcmp(paths_user(),getenv("BACKUP_TEST")) && getenv("CHECKPOINTS"));
    assert(!chdir(paths_user()));
    snprintf(profile,sizeof profile,"%s",paths_user());
    snprintf(install,sizeof install,"%s",paths_install());
    memset(g_sram,0,sizeof g_sram);assert(sram_save() && !fs_exists("backups"));
    memset(g_sram,0xff,sizeof g_sram);assert(sram_save() && !fs_exists("backups"));
    for (int i=0;i<3;i++) {
        char text[9];snprintf(text,sizeof text,"TEST%d",i);
        int unit=real_save(i,i+1,text,1);
        check_latest(i+1);restore_copy(i+1,i,unit,i+1,text);check_latest(i+1);
    }
    puts("PASS all three in-game slots. Restored nickname, mod state and campaign from separate copies. Protected in-progress saves.");
    for(int i=0;i<512;i++){
        change_only_mod(i);
        check_latest(i+4);
        assert(sram_save());reload();verify_mod(i);
        check_latest(i+4);
    }
    puts("PASS 512 five-generation rotations. Unchanged saves and restarts created no duplicates.");
    int prev=latest();
    for(int k=1;k<=5;k++) {
        cut=k;writing=0;change_only_mod(k+520);
        cut=writing=0;
        assert(sram_backup_failed() && latest()==prev);
        reload();verify_mod(k+520);check_latest(++prev);
    }
    puts("PASS backup short writes in all four files and failed publish. Primary save committed. Retry succeeded.");
    for(int k=1;k<=5;k++) {
        pid_t c=fork();assert(c>=0);
        if(!c) { kill_at=k;writing=0;change_only_mod(k+530);_Exit(76); }
        int status;assert(waitpid(c,&status,0)==c && WIFEXITED(status) && WEXITSTATUS(status)==75);
        if (k<5) assert(latest()==prev);
        reload();verify_mod(k+530);
        prev=latest();check_latest(prev);
    }
    puts("PASS five process exits during backup, including the post-rename pre-prune window. All restored without partial snapshots.");
    assert(!chmod("backups",0555));change_only_mod(600);
    if (geteuid()!=0) assert(sram_backup_failed() && latest()==prev);
    assert(!chmod("backups",0700));reload();verify_mod(600);check_latest(++prev);
    assert(!rename("backups","originals"));
    assert(!mkdir("untouched",0700) && !symlink("untouched","backups"));
    change_only_mod(601);assert(sram_backup_failed() && !fs_exists("untouched/Campaign-00000001"));
    assert(!unlink("backups") && !rename("originals","backups"));reload();verify_mod(601);check_latest(++prev);
    puts("PASS restricted backup directory and linked directory. No loss of primary saves or external writes.");
    uint8_t before[sizeof g_sram];memcpy(before,g_sram,sizeof before);
    copy("ogre.srm","keep.srm");
    g_sram[2+2*0xaaa+10]^=1;assert(sram_save() && sram_backup_failed() && latest()==prev);
    copy("keep.srm","ogre.srm");reload();assert(!memcmp(g_sram,before,sizeof before));check_latest(prev);
    assert(!truncate("ogre.srm",8191));sram_init(0);assert(sram_blocked() && !sram_save() && latest()==prev);
    copy("keep.srm","ogre.srm");reload();check_latest(prev);
    for(int i=1;i<=2;i++) {
        copy(files[i],"keep-sidecar");
        assert(!truncate(files[i],3));reload();assert(sram_backup_failed() && latest()==prev);
        copy("keep-sidecar",files[i]);reload();check_latest(prev);
    }
    puts("PASS bad slot checksum, wrong-size SRAM and unreadable nicknames and mod sidecars did not displace a backup.");
    copy(files[2],"saved.mods");
    FILE *extra=fopen(files[2],"ab");assert(extra);
    for(int i=0;i<16384;i++)assert(fputc(' ',extra)==' ');
    assert(!fclose(extra));
    copy(files[2],"too-large.mods");
    reload();assert(sram_backup_failed() && sram_save() && sram_backup_failed());
    same(files[2],"too-large.mods");assert(latest()==prev);
    copy("saved.mods",files[2]);reload();check_latest(prev);
    puts("PASS oversized sidecar preserved through startup and ordinary save.");
    const char *staging[]={"ogre.srm.new","ogre.srm.pending.new","ogre.state.tmp","ogre.state.retired",
                           "ogre.state","ogre.state.3","selected.state.new","alternate.state"};
    int guarded=0;
    for(int test=0;test<8;test++)for(int kind=0;kind<3;kind++) {
        const char *label=staging[test];
        if(kind==0)assert(!symlink("keep.srm",label));
        if(kind==1)assert(!symlink("does-not-exist",label));
        if(kind==2)assert(!link("keep.srm",label));
        if(test<2)assert(!sram_save());
        else if(test<6)assert(!history_save());
        else assert(!state_save(test==6?"selected.state":"alternate.state"));
        assert(!unlink(label) && !fs_exists("does-not-exist"));
        same("ogre.srm","keep.srm");
        assert(latest()==prev);guarded++;
    }
    copy("keep.srm","ogre.srm.new");
    assert(sram_save() && !fs_exists("ogre.srm.new"));
    assert(history_save() && history_load(0));
    printf("PASS %d linked or dangling destinations. Recovered stale ordinary .new and verified subsequent saves.\n",guarded);
    // A blocked extension staging file must leave the primary transaction
    // recoverable. Only remove our deliberate collision after a cold retry.
    const char *suffix[]={"ogre.srm.names.new","ogre.srm.mods.new"};
    for(int i=0;i<2;i++){
        assert(!symlink("keep.srm",suffix[i]));
        const char *alias=i?"SECOND":"FIRST";
        int unit=real_save(1,810+i,alias,0);
        assert(fs_exists("ogre.srm.pending"));
        sram_init(0);assert(sram_blocked() && !sram_save() && latest()==prev);
        assert(!unlink(suffix[i]));
        uint8_t *preserved=NULL;size_t n;
        assert(!fs_read_file("keep.srm",&preserved,&n));
        assert(n==sizeof before && !memcmp(preserved,before,n));free(preserved);
        reload();assert(!fs_exists("ogre.srm.pending"));check_latest(++prev);
        restore_copy(prev,1,unit,810+i,alias);check_latest(prev);
    }
    puts("PASS nickname and mod staging links left unrelated files intact. Completed both pending saves after removing the obstruction.");
    assert(!remove(files[1]) && !remove(files[2]));
    assert(!rename("backups","old-version"));reload();assert(latest()==1);
    char p[200];backup_path(p,1,files[0]);same(files[0],p);
    for(int i=1;i<3;i++){backup_path(p,1,files[i]);assert(!fs_exists(p));}
    reload();assert(latest()==1);
    sram_init(1);assert(sram_save() && latest()==1);
    puts("PASS existing plain SRAM copied at startup. Empty profiles and disabled SRAM skipped.");
    return 0;
}
