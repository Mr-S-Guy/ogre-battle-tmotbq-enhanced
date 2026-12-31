// Profile ownership and local, opt-in sharing of start and crash diagnostics.
// All paths here use the same resolved user directory as SRAM and save states.
// Lock handles live until process exit. A leftover filename never means busy.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <fcntl.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <process.h>
#define HDPID _getpid
#define HDOPEN _open
#define HDCLOSE _close
#define HDWRITE _write
#define HDBIN _O_BINARY
#define HDPERM (_S_IREAD|_S_IWRITE)
static HANDLE owner=INVALID_HANDLE_VALUE;
#else
#include <unistd.h>
#include <sys/file.h>
#define HDPID getpid
#define HDOPEN open
#define HDCLOSE close
#define HDWRITE write
#define HDBIN 0
#define HDPERM 0600
static int owner=-1;
#endif
static int profile_path(char *p,size_t cap,const char *leaf) {
    int len=snprintf(p,cap,"%s/%s",paths_user(),leaf);
    return len>0 && (size_t)len<cap;
}
static int ordinary_or_absent(const char *p) {
#ifdef _WIN32
    DWORD a=GetFileAttributesA(p);
    if (a==INVALID_FILE_ATTRIBUTES) return GetLastError()==ERROR_FILE_NOT_FOUND;
    if(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_READONLY))return 0;
    HANDLE file=CreateFileA(p,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                            NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(file==INVALID_HANDLE_VALUE)return 0;
    BY_HANDLE_FILE_INFORMATION info;
    int ok=GetFileInformationByHandle(file,&info) && info.nNumberOfLinks==1 &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
    CloseHandle(file);
    return ok;
#else
    struct stat st;
    if(lstat(p,&st)<0) return errno==ENOENT;
    return S_ISREG(st.st_mode) && st.st_nlink==1;
#endif
}
int hd49_optional_ok(const char *path) {return ordinary_or_absent(path);}
// Check the directory itself before opening even the lock file. A normal
// directory test follows a redirected profile and would test its target.
static int profile_directory(void) {
    char path[1100];
    size_t n=strlen(paths_user());
    if(!n || n>=sizeof path)return 0;
    memcpy(path,paths_user(),n+1);
#ifdef _WIN32
    for(size_t i=0;i<n;i++)if(path[i]=='\\')path[i]='/';
#endif
    // Treat an explicit trailing "/." like a trailing separator.
    while(n>1){
        if(path[n-1]=='/'){
#ifdef _WIN32
            if(n==3 && path[1]==':')break;
#endif
            path[--n]=0;
        } else if(path[n-1]=='.' && path[n-2]=='/')path[--n]=0;
        else break;
    }
#ifdef _WIN32
    DWORD a=GetFileAttributesA(path);
    return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY) && !(a&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat st;
    return !lstat(path,&st) && S_ISDIR(st.st_mode);
#endif
}
static int own_profile(void) {
    char p[1280];profile_path(p,sizeof p,".hd49.lock");
#ifdef _WIN32
    if (owner!=INVALID_HANDLE_VALUE) return 1;
    // Querying attributes on a sharing-denied file is not proof of ownership.
    DWORD a=GetFileAttributesA(p);
    if(a!=INVALID_FILE_ATTRIBUTES && (a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return -1;
    owner=CreateFileA(p,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (owner!=INVALID_HANDLE_VALUE) return 1;
    return GetLastError()==ERROR_SHARING_VIOLATION?0:-1;
#else
    if(owner>=0) return 1;
    if(!ordinary_or_absent(p))return -1;
    int fd=open(p,O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) return -1;
    if(flock(fd,LOCK_EX|LOCK_NB)<0) {
        int busy=errno==EWOULDBLOCK || errno==EAGAIN;
        close(fd);return busy?0:-1;
    }
    owner=fd;return 1;
#endif
}
static int replace_output(const char *src,const char *dst) {
#ifdef _WIN32
    return MoveFileExA(src,dst,MOVEFILE_REPLACE_EXISTING)!=0;
#else
    return rename(src,dst)==0;
#endif
}
// Exercise the same create, write, replace, read and deletion operations that
// a real save needs. Never open an existing file for truncation during a probe.
static int save_probe(void) {
    char files[2][1280];int made=0,ok=0;
    static const char test[]="HD49 write check";
    for(int k=0;k<2;k++){
        int fd=-1;
        for(int n=0;n<8;n++) {
            snprintf(files[k],sizeof files[k],"%s/.check-%ld-%d-%d",paths_user(),(long)HDPID(),k,n);
            fd=HDOPEN(files[k],O_CREAT|O_EXCL|O_WRONLY|HDBIN,HDPERM);
            if(fd>=0 || errno!=EEXIST)break;
        }
        if(fd<0)goto cleanup;
        made++;
        int wrote=!k || HDWRITE(fd,test,sizeof test)==sizeof test;
        if(HDCLOSE(fd)!=0 || !wrote)goto cleanup;
    }
    if(!replace_output(files[1],files[0]))goto cleanup;
    made=1;
    FILE *fin=fopen(files[0],"rb");
    if(fin){
        char content[sizeof test];
        ok=fread(content,1,sizeof content,fin)==sizeof test && !memcmp(test,content,sizeof test);
        if(fclose(fin)!=0) ok=0;
    }
cleanup:
    while(made)if(remove(files[--made])!=0)ok=0;
    return ok;
}
int hd49_open_profile(int safe,int no_sram,int *first,char *reason,size_t size) {
    if(!hd49_paths_ok()){
        snprintf(reason,size,"The installation or profile path is empty or too long. Use a shorter folder name.");
        return 0;
    }
    if(fs_mkdir_p(paths_user()) || !profile_directory()){
        snprintf(reason,size,"The save folder must be a regular folder with writable storage. Choose a folder directly instead of a link or junction.");
        return 0;
    }
    int lock=own_profile();
    if(lock==0) {
        snprintf(reason,size,"This save folder is in use. Close the other game or installer first.");
        return 0;
    }
    if(lock<0 || !save_probe()) {
        snprintf(reason,size,"Cannot create and replace files in the save folder. Move the entire installation, including user, to a writable folder. Check free space and permissions.");
        return 0;
    }
    const char *required[]={"ogre.srm","ogre.srm.names","ogre.srm.mods","ogre.srm.pending",
        "hd-settings.ini","ogre.state","ogre.state.1","ogre.state.2","ogre.state.3","ogre.state.4"};
    char path[1280];
    for(unsigned i=no_sram?4:0;i<sizeof required/sizeof *required;i++){
        if(i==4 && safe)continue;
        profile_path(path,sizeof path,required[i]);
        if(ordinary_or_absent(path)){
            FILE *f=fopen(path,"r+b");
            if(f) {fclose(f); continue;}
            if(errno==ENOENT)continue;
        }
        snprintf(reason,size,"Cannot update %s. Close other programs using it, check permissions and back up the user folder before making repairs.",required[i]);
        return 0;
    }
    profile_path(path,sizeof path,"hd-launch.ok");
    *first=!fs_exists(path);
    return 1;
}

// No dump of memory, paths, names, keyboard input, or save contents. The
// game writes breadcrumbs at startup and on events, never per frame.
static volatile sig_atomic_t log_fd=-1,last_frame=0;
// Diagnostics are best-effort. Never retry on failure in a signal handler.
static void log_write(int fd,const char *text,unsigned len) {
    int written=(int)HDWRITE(fd,text,len);
    (void)written;
}
static int launch_pending;
void hd49_checkpoint(uint32_t frame) {last_frame=(sig_atomic_t)(frame&0x7fffffff);}
static int previously_interrupted(const char *path) {
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    char head[48]={0},end[32]={0};
    // Both versions can use an existing profile. Recognize interrupted sessions from either.
    int ours=fgets(head,sizeof head,f) &&
        (!strncmp(head,"Ogre Battle HD49",sizeof "Ogre Battle HD49"-1) ||
         !strncmp(head,"Ogre Battle HD50",sizeof "Ogre Battle HD50"-1));
    if(!fseek(f,-(long)(sizeof end-1),SEEK_END))
        end[fread(end,1,sizeof end-1,f)]=0;
    fclose(f);
    return ours && !strstr(end,"\nEND ");
}
static void mark_launch(void) {
    if(!launch_pending)return;
    char path[1280]; profile_path(path,sizeof path,"hd-launch.ok");
    int f=HDOPEN(path,O_WRONLY|O_CREAT|O_EXCL|HDBIN,HDPERM);
    if(f>=0){const char ok[]="HD49\n"; log_write(f,ok,sizeof ok-1); HDCLOSE(f);}
    launch_pending=0;
}
void hd49_note(const char *message) {
    if(!message)return;
    if(!strcmp(message,"Hardware check passed"))mark_launch();
    if(log_fd<0)return;
    char line[380];
    int len=snprintf(line,sizeof line,"frame=%u %.320s\n",(unsigned)last_frame,message);
    if(len>0 && (size_t)len<sizeof line) log_write(log_fd,line,(unsigned)len);
}
static char *put_number(char *d,unsigned x,unsigned base) {
    char rev[16];int n=0;
    do{rev[n++]="0123456789ABCDEF"[x%base];x/=base;}while(x);
    while(n)*d++=rev[--n];
    return d;
}
static void fault_record(unsigned code,unsigned base) {
    // No allocation, stdio, locks or formatter inside a fatal handler.
    if(log_fd<0)return;
    char buf[80]="FATAL frame=";
    char *p=put_number(buf+12,(unsigned)last_frame,10);
    *p++=' ';*p++='#';
    if(base==16){*p++='0';*p++='x';}
    p=put_number(p,code,base);*p++='\n';
#ifdef _WIN32
    DWORD done;
    WriteFile((HANDLE)_get_osfhandle(log_fd),buf,(DWORD)(p-buf),&done,NULL);
#else
    log_write(log_fd,buf,(unsigned)(p-buf));
#endif
}
#ifdef _WIN32
static LONG WINAPI report_exception(EXCEPTION_POINTERS *e) {
    fault_record(e->ExceptionRecord->ExceptionCode,16);
    return EXCEPTION_CONTINUE_SEARCH;
}
#else
static void report_signal(int sig) {
    fault_record((unsigned)sig,10);
    _exit(128+sig);
}
#endif
void hd49_log_start(int safe,int reset,int first,int mods) {
    launch_pending=first;
    char path[1280],prev[1280]; profile_path(path,sizeof path,"hd-session.log");
    profile_path(prev,sizeof prev,"hd-crash.log");
    if(!ordinary_or_absent(path))return;
    int interrupted=previously_interrupted(path);
    if(interrupted && (!ordinary_or_absent(prev) || !replace_output(path,prev)))return;
    int fd=HDOPEN(path,O_CREAT|O_TRUNC|O_WRONLY|HDBIN,HDPERM);
    if(fd<0)return;
    log_fd=fd;
    SDL_version runtime;SDL_GetVersion(&runtime);
    time_t now=time(NULL);struct tm *utc=gmtime(&now);char when[40]="unknown";
    if(utc)strftime(when,sizeof when,"%Y-%m-%d %H:%M:%S UTC",utc);
    char head[300];int n=snprintf(head,sizeof head,
        "Ogre Battle HD50d / 1.0.2\n%s\nplatform=%s bits=%u SDL=%u.%u.%u\nsafe=%d reset=%d first=%d mods_enabled=%d\n",
        when,SDL_GetPlatform(),(unsigned)(sizeof(void*)*8),runtime.major,runtime.minor,runtime.patch,safe,reset,first,mods);
    if(n>0 && (size_t)n<sizeof head)log_write(fd,head,(unsigned)n);
    if(interrupted)hd49_note("Last session ended unexpectedly. See hd-crash.log.");
#ifdef _WIN32
    SetUnhandledExceptionFilter(report_exception);
#else
    struct sigaction sa;
    memset(&sa,0,sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler=report_signal;
    sa.sa_flags=SA_RESETHAND;
    const int signals[]={SIGSEGV,SIGABRT,SIGILL,SIGFPE,SIGBUS};
    for(unsigned i=0;i<sizeof signals/sizeof signals[0];i++)sigaction(signals[i],&sa,NULL);
#endif
}
void hd49_log_end(int rc) {
    if(log_fd<0)return;
    char tail[80];
    int n=snprintf(tail,sizeof tail,"END status=%d frame=%u\n",rc,(unsigned)last_frame);
    int fd=log_fd;log_fd=-1;
    if(n>0 && (size_t)n<sizeof tail)log_write(fd,tail,(unsigned)n);
    HDCLOSE(fd);
}
