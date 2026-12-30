// Portable, isolated engine endurance test. No live saves, local data only.
// Compile with checks/hd40_endurance.sh. The ordinary game never links this file.
#define SDL_MAIN_HANDLED
#define HD40_DESKTOP 1
#ifdef NDEBUG
#error "Test assertions must be enabled"
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <direct.h>
#else
#include <sys/stat.h>
#include <dirent.h>
#include <sys/resource.h>
#include <signal.h>
#endif
#include <SDL.h>
#include <time.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned requested_seconds;
static FILE *diary;
static char run_folder[100];
static int finished,working,was_interactive;
static double started_at,setup_at,last_setup;
static void desktop_progress(const char *,double,unsigned long long,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned long long,unsigned,unsigned,unsigned);
static void desktop_preparation(int);
static void desktop_prepare_start(void);
static void desktop_prepare_end(void);
static double stamp(void);
static int desktop_stop(void);
#include "hd40_soak.c"
extern int hd40_game_entry(int,char **);
#ifdef _WIN32
static volatile LONG stop_flag;
static BOOL WINAPI signal_handler(DWORD what) {
    if(what==CTRL_C_EVENT || what==CTRL_BREAK_EVENT){
        InterlockedExchange(&stop_flag,1);return TRUE;
    }
    return FALSE;
}
static int desktop_stop(void){return InterlockedCompareExchange(&stop_flag,0,0)!=0;}
static double stamp(void){
    ULONGLONG units=0;
    if(!QueryUnbiasedInterruptTime(&units)){fputs("Clock read failed.\n",stderr);exit(1);}
    return units*1e-7;
}
static void metrics(unsigned long *kb,unsigned long *handles) {
    PROCESS_MEMORY_COUNTERS a={0};
    DWORD n=0;
    if(GetProcessMemoryInfo(GetCurrentProcess(),&a,sizeof a))*kb=(unsigned long)(a.WorkingSetSize/1024);
    if(GetProcessHandleCount(GetCurrentProcess(),&n))*handles=n;
}
static int make_dir(const char *path){return _mkdir(path);}
#else
static volatile sig_atomic_t stop_flag;
static void signal_handler(int sig){(void)sig;stop_flag=1;}
static int desktop_stop(void){return stop_flag;}
static double stamp(void){
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))exit(1);
    return t.tv_sec+t.tv_nsec/1e9;
}
static void metrics(unsigned long *kb,unsigned long *handles){
    unsigned long pages,size;
    FILE *f=fopen("/proc/self/statm","r");
    if(f){if(fscanf(f,"%lu%lu",&size,&pages)==2)*kb=pages*sysconf(_SC_PAGESIZE)/1024;fclose(f);}
    DIR *d=opendir("/proc/self/fd");
    if(d){int n=0;while(readdir(d))n++;closedir(d);*handles=n-3;}
}
static int make_dir(const char *path){return mkdir(path,0700);}
#endif
static void line(const char *fmt,...){
    char msg[1100];va_list ap;va_start(ap,fmt);
    vsnprintf(msg,sizeof msg,fmt,ap);va_end(ap);
    fprintf(stderr,"%s\n",msg);
    if(diary){
        time_t t=time(NULL);char when[50]="";
        strftime(when,sizeof when,"%Y-%m-%d %H:%M:%S",localtime(&t));
        if(fprintf(diary,"%s  %s\n",when,msg)<0 || fflush(diary)){
            fputs("Cannot write progress log. Check available disk space.\n",stderr);
            diary=NULL;exit(1);
        }
    }
}
static void desktop_preparation(int tick_no){
    if(desktop_stop()){line("STOPPED during preparation. No pass recorded.");exit(2);}
    if(tick_no%600)return;
    double t=stamp();
    if(t-last_setup>=10){
        last_setup=t;
        line("Preparing maps   %u/29 cleared   %d simulation ticks   %.0f s",wins+(tick_no>=84000),tick_no,t-setup_at);
    }
}
static void desktop_prepare_start(void){
    setup_at=last_setup=stamp();
    line("Preparing 29 maps from your installed game. Allow several minutes.");
    line("This automated setup uses assisted encounters. The timed test starts afterward.");
}
static void desktop_prepare_end(void){
    line("Preparation complete   29/29 maps   %.0f s",stamp()-setup_at);
    line("Testing map, combat, save and world screens at 1x through 4x.");
    line("A progress line is saved every minute. Stop with Ctrl+C.");
}
static void desktop_progress(const char *event,double elapsed,unsigned long long ticks_count,
    unsigned draws,unsigned field,unsigned fight,unsigned menus_count,unsigned loads_count,
    unsigned rate_changes,unsigned long long samples_out,unsigned read_count,unsigned runs,unsigned lost){
    unsigned long kb=0,handles=0;metrics(&kb,&handles);
    unsigned t=(unsigned)elapsed;
    double pct=100.*elapsed/requested_seconds;
    line("%s  %02u:%02u:%02u  %5.1f%%  |  ticks %llu  loads %u  speed changes %u  |  underruns %u  missing %u  |  %.1f MB  handles %lu",
         event,t/3600,t/60%60,t%60,pct>100?100:pct,ticks_count,loads_count,rate_changes,runs,lost,kb/1024.,handles);
    printf("%s elapsed=%.3f ticks=%llu draws=%u map=%u combat=%u panels=%u loads=%u changes=%u stereo_frames=%llu pulls=%u underruns=%u missing=%u memory_kb=%lu handles=%lu\n",
          event,elapsed,ticks_count,draws,field,fight,menus_count,loads_count,rate_changes,samples_out,read_count,runs,lost,kb,handles);
    fflush(stdout);
}
static void clean(void){
#ifdef _WIN32
    SetThreadExecutionState(ES_CONTINUOUS);
#endif
    if(working){
        // Only names generated in the newly created test directory.
        const char *tags[]={"opening","title","name","question","tarot","widget","combat","field","save","world","story","credits","roll","final"};
        for(unsigned k=0;k<sizeof tags/sizeof *tags;k++)for(int i=0;i<29;i++){
            char file[64];snprintf(file,sizeof file,"%s_%02d.state",tags[k],i);
            remove(file);
        }
        remove("entry1.state");
    }
    if(diary){
        if(!finished)fputs("Test interrupted before completion. No pass recorded.\n",diary);
        fclose(diary);diary=NULL;
    }
}
static int result(int rc){
    if(was_interactive){
        fprintf(stderr,"\nPress Enter to close. ");char answer[64];if(!fgets(answer,sizeof answer,stdin)){}
    }
    return rc;
}
static int enter_install(const char *root) {
#ifdef _WIN32
    // SDL returns UTF-8. Do not pass a non-ASCII install path to the
    // narrow CRT. All subsequent paths are relative to this directory.
    wchar_t folder[2048];
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,root,-1,folder,2048))return -1;
    return SetCurrentDirectoryW(folder)?0:-1;
#else
    return chdir(root);
#endif
}
int main(int argc,char **argv){
    SDL_SetMainReady();
    char root[2048]={0},*base=SDL_GetBasePath();
    if(base){snprintf(root,sizeof root,"%s",base);SDL_free(base);}
    int allow_sleep=0;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--allow-sleep"))allow_sleep=1;
        else if(!strcmp(argv[i],"--quick"))requested_seconds=300;
        else if(!strcmp(argv[i],"--hour"))requested_seconds=3600;
        else if(!strcmp(argv[i],"--full"))requested_seconds=86400;
#ifndef _WIN32
        else if(!strcmp(argv[i],"--data") && i+1<argc){snprintf(root,sizeof root,"%s",argv[++i]);}
#endif
        else {fputs("Use --quick, --hour or --full. Optional --allow-sleep.\n",stderr);return 2;}
    }
    (void)allow_sleep; // Only Windows needs the system sleep request.
    was_interactive=!requested_seconds;
    fputs("\n  OGRE BATTLE   /   HD49 ENDURANCE\n  =============================================\n"
          "  One continuous process. No game saves or settings used.\n"
          "  Software video and simulated audio. No sound will play.\n"
          "  Keep the test open. You may minimize this window.\n\n",stderr);
    if(!*root || strlen(root)>980 || enter_install(root) || access("data/base",F_OK)){
        fputs("Place the tester in the game folder beside data.\n",stderr);return result(1);
    }
#ifdef _WIN32
    if(!allow_sleep)fputs("  While running, this test requests that Windows stay awake.\n"
                          "  The display can sleep. Keep laptops on AC power.\n\n",stderr);
#endif
    if(was_interactive){
        fputs("  1   Full run          24 hours\n  2   Short check        5 minutes\n"
              "  3   Extended check     1 hour\n  Q   Quit\n\nSelect a test and press Enter  > ",stderr);
        char option[32];if(!fgets(option,sizeof option,stdin))return 2;
        if(option[0]=='1')requested_seconds=86400;
        else if(option[0]=='2')requested_seconds=300;
        else if(option[0]=='3')requested_seconds=3600;
        else return 2;
    }
    char prefix[40];time_t t=time(NULL);strftime(prefix,sizeof prefix,"HD49-Test-%Y%m%d-%H%M%S",localtime(&t));
    for(int i=0;i<100;i++){
        snprintf(run_folder,sizeof run_folder,"%s-%02d",prefix,i);
        if(!make_dir(run_folder))break;
        if(errno!=EEXIST || i==99){fputs("Use a writable copy of the game folder with 100 MB free.\n",stderr);return result(1);}
    }
    if(chdir(run_folder) || !(diary=fopen("Progress.txt","w")) || !freopen("Engine.log","w",stdout)){
        fputs("Cannot open test output folder. Check write access.\n",stderr);return result(1);
    }
    working=1;atexit(clean);setbuf(stdout,NULL);
    line("HD49 endurance   %u minutes   %s",requested_seconds/60,run_folder);
    line("Logs are in that folder next to the tester. No PASS line means the test did not finish successfully.");
#ifdef _WIN32
    SetConsoleCtrlHandler(signal_handler,TRUE);
    if(!allow_sleep && !SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED))
        line("Windows declined the stay-awake request. Sleep time will not count.");
#else
    signal(SIGINT,signal_handler);signal(SIGTERM,signal_handler);
#endif
    char len[20];snprintf(len,sizeof len,"%u",requested_seconds);
    if(SDL_setenv("CHECKPOINTS",".",1) || SDL_setenv("SOAK",len,1) ||
       SDL_setenv("SDL_AUDIODRIVER","dummy",1) || SDL_setenv("SDL_VIDEODRIVER","dummy",1)) {
        line("FAILED to set isolated test environment.");
        return result(1);
    }
    static char *args[]={"HD49-Endurance","--headless","84000","--no-sram","--no-mods",
                         "--user",".","--data",NULL,
#include "hd40_clicks.inc"
                         NULL};
    args[8]="..";started_at=stamp();
    int rc=hd40_game_entry((int)(sizeof args/sizeof *args)-1,args);
    line("%s   %u-minute test   total time including preparation %.1f seconds",
         rc==0?"PASS":rc==2?"STOPPED":"FAILED",requested_seconds/60,stamp()-started_at);
    finished=1;clean();working=0;SDL_Quit();
    fprintf(stderr,"\nSee %s next to this tester. Keep Progress.txt and Engine.log.\n",run_folder);
    return result(rc);
}
