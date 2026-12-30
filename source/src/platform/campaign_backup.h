// Include only from savestate.c. Keep complete campaign groups as plain
// folders so a player can restore one with no special tool or game version.
// The game's primary save transaction is independent of these copies.
#pragma once
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define BACK_MKDIR(path) _mkdir(path)
#define BACK_RMDIR(path) _rmdir(path)
#else
#include <unistd.h>
#define BACK_MKDIR(path) mkdir(path,0700)
#define BACK_RMDIR(path) rmdir(path)
#endif

enum { KEEP_CAMPAIGNS = 5 };
typedef struct {
    uint8_t sram[sizeof g_sram],names[NAMES_FILE_MAX],mods[16384];
    size_t nname,nmod;
} BackupImage;
static int backup_failed;
int sram_blocked(void) { return blocked_sram; }
int sram_backup_failed(void) { return backup_failed; }

// No recursive removal and no pruning through a junction or symbolic link.
static int backup_regular(const char *path,int dir) {
#ifdef _WIN32
    DWORD attr=GetFileAttributesA(path);
    if (attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    return !!(attr&FILE_ATTRIBUTE_DIRECTORY)==dir;
#else
    struct stat st;
    return !lstat(path,&st) && (dir?S_ISDIR(st.st_mode):S_ISREG(st.st_mode));
#endif
}
static int backup_read(const char *dir,const char *name,void *data,size_t cap,size_t *length) {
    char path[1280];
    snprintf(path,sizeof path,"%s/%s",dir,name);
    struct stat st;
    if (stat(path,&st)) return length && errno==ENOENT;
    if (!backup_regular(path,0)) return 0;
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    size_t n=fread(data,1,cap,f);
    int ok=(length?n>0:n==cap) && fgetc(f)==EOF && !ferror(f);
    if (length) *length=n;
    return !fclose(f) && ok;
}
static int backup_files(const char *dir,BackupImage *out) {
    memset(out,0,sizeof *out);
    return backup_read(dir,"ogre.srm",out->sram,sizeof out->sram,NULL) &&
           backup_read(dir,"ogre.srm.names",out->names,sizeof out->names,&out->nname) &&
           backup_read(dir,"ogre.srm.mods",out->mods,sizeof out->mods,&out->nmod);
}
// The three native slots start two bytes into the 8 KiB image. A blank
// campaign must not rotate out progress. Never feed a damaged slot back
// into the ring. This test cannot reject a legitimate older save format
// from normal play because it controls only the optional extra copy.
static int backup_slots(const uint8_t *image) {
    int any=0;
    for(int i=0;i<3;i++) {
        const uint8_t *p=image+2+i*0xaaa;
        unsigned n=p[0]+256u*p[1];
        if (!n || n==0xffff) continue;
        if (n<5 || n>0xaaa-2) return -1;
        unsigned sum=0;
        for(unsigned j=2;j<n;j++) sum+=p[j];
        if ((sum&65535u)!=p[n]+256u*p[n+1]) return -1;
        any=1;
    }
    return any;
}
static size_t backup_manifest(char out[192],int id,const BackupImage *a) {
    // A nickname file contains its own trailing CRC, so use a separate
    // change stamp on the full file as in the primary save transaction.
    return (size_t)snprintf(out,192,"HD49 Campaign-%08d\n"
        "ogre.srm %u %08x\nogre.srm.names %u %08x\nogre.srm.mods %u %08x\n",
        id,(unsigned)sizeof a->sram,(unsigned)crc32_buf(a->sram,sizeof a->sram),
        (unsigned)a->nname,(unsigned)change_stamp(2166136261u,a->names,a->nname),
        (unsigned)a->nmod,(unsigned)crc32_buf(a->mods,a->nmod));
}
static int backup_verify(const char *dir,int id,BackupImage *a) {
    char expected[192],seen[192];
    if (!backup_regular(dir,1) || !backup_files(dir,a)) return 0;
    size_t n=backup_manifest(expected,id,a);
    return backup_read(dir,"backup.txt",seen,n,NULL) && !memcmp(expected,seen,n);
}
static int backup_write(const char *dir,const char *name,const void *data,size_t length) {
    if (!length) return 1;
    char path[1280];
    snprintf(path,sizeof path,"%s/%s",dir,name);
    FILE *f=create_save_file(path);
    if (!f) return 0;
    int ok=fwrite(data,1,length,f)==length && !ferror(f);
    return !fclose(f) && ok;
}
// Only used on a new private staging folder or an older verified group.
// Files outside this allowlist and directories containing them are kept.
static void backup_remove(const char *dir) {
    if (!backup_regular(dir,1)) return;
    const char *parts[]={"backup.txt","ogre.srm.names","ogre.srm.mods","ogre.srm"};
    for(int i=0;i<4;i++) {
        char path[1280];
        snprintf(path,sizeof path,"%s/%s",dir,parts[i]);
        if (backup_regular(path,0)) remove(path);
    }
    BACK_RMDIR(dir);
}
static int backup_number(const char *name) {
    if (strlen(name)!=17 || strncmp(name,"Campaign-",9)) return 0;
    int id=0;
    for(int j=9;j<17;j++) {
        if (name[j]<'0' || name[j]>'9') return 0;
        id=id*10+name[j]-'0';
    }
    return id;
}
static int backup_publish(const char *root,int id,BackupImage *a,BackupImage *check) {
    // Exclusive directory creation. An interrupted operation can leave
    // an invisible partial group. Never reuse, show or trust its bytes.
    char dir[1180],target[1180],manifest[192];
    for(;;) {
        if (++id>99999999) return 0;
        snprintf(dir,sizeof dir,"%s/.writing-%08d",root,id);
        if (BACK_MKDIR(dir)==0) break;
        if (errno!=EEXIST) return 0;
    }
    snprintf(target,sizeof target,"%s/Campaign-%08d",root,id);
    size_t n=backup_manifest(manifest,id,a);
    if (backup_write(dir,"ogre.srm",a->sram,sizeof a->sram) &&
        backup_write(dir,"ogre.srm.names",a->names,a->nname) &&
        backup_write(dir,"ogre.srm.mods",a->mods,a->nmod) &&
        backup_write(dir,"backup.txt",manifest,n) &&
        backup_verify(dir,id,check) && !memcmp(a,check,sizeof *a) &&
        !rename(dir,target)) return 1;
    backup_remove(dir);
    return 0;
}
static int backup_roll(void) {
    int occupied=backup_slots(g_sram);
    if (!occupied) return 1;
    if (occupied<0 || names_read_only() || mods_locked) return 0;
    static BackupImage current,other;
    if (!backup_files(paths_user(),&current) || memcmp(current.sram,g_sram,sizeof g_sram)) return 0;
    char root[1150],dir[1180];
    snprintf(root,sizeof root,"%s/backups",paths_user());
    if ((BACK_MKDIR(root) && errno!=EEXIST) || !backup_regular(root,1)) return 0;
    int count=0;
    char **names=NULL;
    if (fs_list_dir(root,&names,&count)) return 0;
    // Lexical order agrees with the fixed-width sequence number.
    int high=0,kept=0,ok=1;
    for (int i=count-1;i>=0;i--) {
        int id=backup_number(names[i]);
        if (!id) continue;
        if (!high) high=id;
        snprintf(dir,sizeof dir,"%s/Campaign-%08d",root,id);
        if (!backup_verify(dir,id,&other)) continue;
        if (!kept && memcmp(&current,&other,sizeof current)) {
            if (!backup_publish(root,high,&current,&other)) {ok=0;break;}
            kept++;
        }
        if (++kept>KEEP_CAMPAIGNS) backup_remove(dir);
    }
    if (ok && !kept) ok=backup_publish(root,high,&current,&other);
    fs_list_free(names,count);
    return ok;
}
static void backup_campaign(void) {
    backup_failed=!backup_roll();
    static int reported;
    if (backup_failed && !reported)
        fprintf(stderr,"Campaign backup unavailable. Check the save and backups folder.\n");
    reported=backup_failed;
}
#undef BACK_MKDIR
#undef BACK_RMDIR
