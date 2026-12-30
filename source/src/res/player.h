// Narrow the runtime search path after OS startup. Initial imports still
// require a trusted application folder with the original shipped files.
#pragma once
#ifdef OGRE_PLAYER
#ifdef _WIN32
#include <windows.h>
static inline int player_startup(void) {
    return SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32) != 0;
}
static inline int player_sibling(const char *name) {
    WCHAR path[1400];
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,path,1400)) return 0;
    DWORD attr=GetFileAttributesW(path);
    return attr != INVALID_FILE_ATTRIBUTES &&
        !(attr & (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_DEVICE));
}
#else
#include <sys/stat.h>
static inline int player_startup(void) {
    umask(0077);
    return 1;
}
static inline int player_sibling(const char *name) {
    struct stat st;
    return !lstat(name,&st) && S_ISREG(st.st_mode);
}
#endif
#else
static inline int player_startup(void) { return 1; }
static inline int player_sibling(const char *p) { (void)p;return 1; }
#endif
