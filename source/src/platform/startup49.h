// The runtime only consumes the installation, never a ROM file.
// Launch the sibling setup program on a fresh, ordinary desktop start.
#pragma once
#include "res/fsutil.h"
#include "res/pack.h"
#include "res/rom.h"
#include "res/crc32.h"
#ifdef _WIN32
#include <locale.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "res/player.h"
static int start_setup(const char *file) {
    char path[1120];
#ifdef _WIN32
    snprintf(path,sizeof path,"%s\\ogre-install.exe",paths_install());
    if(!player_sibling(path))return 0;
    WCHAR exe[1200],command[3500],rom[2100];
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,exe,1200))return 0;
    if(file && (strchr(file,'"') || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,file,-1,rom,2100)))return 0;
    if(file)swprintf(command,3500,L"\"%ls\" --setup \"%ls\"",exe,rom);
    else swprintf(command,3500,L"\"%ls\" --setup",exe);
    STARTUPINFOW si={0};PROCESS_INFORMATION proc={0};
    si.cb=sizeof si;
    if(!CreateProcessW(exe,command,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&proc))return 0;
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);return 1;
#else
    snprintf(path,sizeof path,"%s/ogre-install",paths_install());
    if(!player_sibling(path))return 0;
    if(file)execl(path,path,"--setup",file,(char*)NULL);
    else execl(path,path,"--setup",(char*)NULL);return 0;
#endif
}
static int startup_error(int gui,const char *title,const char *details) {
    fprintf(stderr,"%s\n%s\n",title,details);
    hd49_note(title);
    hd49_log_end(1);
    if(gui)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,title,details,NULL);
    return 1;
}
static int standard_pack(char *reason,size_t size) {
    PackManifest m;
    if(pack_read_manifest(paths_pack(),&m,reason,size)!=0)return 0;
    int valid=m.image_size==ROM_SIZE && m.source_crc32==ROM_CRC32;
    if(!valid)snprintf(reason,size,"Wrong base game revision or damaged manifest. The US SNES release is required.");
    pack_manifest_free(&m);
    return valid;
}
