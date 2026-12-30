// Stage each installation in a new, private directory. Existing user files,
// older installation remnants and previous game packs must never be deleted.
// The empty lock files persist. The OS releases ownership on process exit.
#pragma once
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
typedef HANDLE InstallLock;
#define INVALID_LOCK INVALID_HANDLE_VALUE
static InstallLock setup_lock(const char *path) {
    wchar_t p[1200];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, p, 1200))
        return INVALID_LOCK;
    return CreateFileW(p, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
}
static void setup_unlock(InstallLock lock) {
    if (lock != INVALID_LOCK) CloseHandle(lock);
}
#define PRIVATE_DIR(path) _mkdir(path)
static int occupied(const char *path) {
    DWORD a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES) {
        DWORD code = GetLastError();
        return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND ? 0 : -1;
    }
    return (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT) ? 1 : -1;
}
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
typedef int InstallLock;
#define INVALID_LOCK (-1)
static InstallLock setup_lock(const char *path) {
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return INVALID_LOCK;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || flock(fd, LOCK_EX | LOCK_NB)) {
        close(fd);
        return INVALID_LOCK;
    }
    return fd;
}
static void setup_unlock(InstallLock lock) {
    if (lock != INVALID_LOCK) close(lock);
}
#define PRIVATE_DIR(path) mkdir(path, 0700)
static int occupied(const char *path) {
    struct stat st;
    if (lstat(path, &st)) return errno == ENOENT ? 0 : -1;
    return S_ISDIR(st.st_mode) ? 1 : -1;
}
#endif

typedef struct {
    InstallLock setup, profile;
    char data[960], base[1000], stage[1000];
    int own_stage;
} Setup;

static void setup_close(Setup *t) {
    if (t->own_stage) fs_rmtree(t->stage);
    setup_unlock(t->profile);
    setup_unlock(t->setup);
}

static int setup_begin(Setup *t, const char *dest, char *err, size_t n) {
    char path[1000], user[960], mods[960];
    // Reserve space for the subdirectories used by the resource writers.
    if (!*dest || strlen(dest) > INSTALL_MAX_DEST) {
        snprintf(err, n, "Choose a shorter installation path");
        return -1;
    }
    snprintf(t->data, sizeof t->data, "%s/data", dest);
    snprintf(t->base, sizeof t->base, "%s/base", t->data);
    snprintf(user, sizeof user, "%s/user", dest);
    snprintf(mods, sizeof mods, "%s/mods", dest);
    // Validate every existing installation folder before creating any locks.
    // occupied checks the leaf itself, including symlinks and junctions.
    // Remove trailing separators from a CLI destination before inspecting it.
    size_t len=strlen(dest);
    memcpy(path,dest,len+1);
#ifdef _WIN32
    for(size_t i=0;i<len;i++)if(path[i]=='\\')path[i]='/';
#endif
    while(len>1) {
        if(path[len-1]=='/') {
#ifdef _WIN32
            if(len==3 && path[1]==':')break;
#endif
            path[--len]=0;
        } else if(path[len-1]=='.' && path[len-2]=='/')path[--len]=0;
        else break;
    }
    if (occupied(path)<0 || occupied(t->data)<0 || occupied(t->base)<0 ||
        occupied(user)<0 || occupied(mods)<0) {
        snprintf(err,n,"Choose regular folders for the installation, data, data/base, user and mods. Check links, junctions and permissions");
        return -1;
    }
    if (fs_mkdir_p(t->data) || occupied(t->data)!=1) goto no_write;
    snprintf(path, sizeof path, "%s/.hd49-install.lock", t->data);
    t->setup = setup_lock(path);
    if (t->setup == INVALID_LOCK) {
        snprintf(err, n, "Close other installers and check write access to the data folder");
        return -1;
    }
    if (occupied(t->base) < 0) {
        snprintf(err, n, "The data/base path must be a regular folder. Check its name and permissions");
        return -1;
    }
    if (fs_mkdir_p(user) || occupied(user)!=1) goto no_write;
    snprintf(path, sizeof path, "%s/user/.hd49.lock", dest);
    t->profile = setup_lock(path);
    if (t->profile == INVALID_LOCK) {
        snprintf(err, n, "Close Ogre Battle and check write access to the user folder");
        return -1;
    }
    if (fs_mkdir_p(mods) || occupied(mods)!=1) goto no_write;
    // A prior crash may have left a stage behind. Never assume ownership of it.
    for (int i = 1; i <= 9999; ++i) {
        snprintf(t->stage, sizeof t->stage, "%s/.hd49-stage-%d", t->data, i);
        if (!PRIVATE_DIR(t->stage)) {
            t->own_stage = 1;
            return 0;
        }
        if (errno != EEXIST) break;
    }
no_write:
    snprintf(err, n, "Check free space and move the full game folder to a writable location. Check the data, user and mods folders");
    return -1;
}

static int setup_publish(Setup *t, char *err, size_t n) {
    char backup[1000];
    int had = occupied(t->base);
    if (had < 0) goto busy;
    if (had) {
        // Preserve all previous files, including additions made by players.
        int slot = 1;
        for (; slot <= 9999; ++slot) {
            if (slot == 1) snprintf(backup, sizeof backup, "%s/base.previous", t->data);
            else snprintf(backup, sizeof backup, "%s/base.previous.%d", t->data, slot);
            if (!occupied(backup)) break;
        }
        if (slot > 9999 || rename(t->base, backup)) goto busy;
    }
    if (rename(t->stage, t->base)) {
        if (had && rename(backup, t->base)) {
            snprintf(err, n, "Close the game and rerun setup. The previous pack is in data/%s", backup + strlen(t->data) + 1);
            return -1;
        }
        goto busy;
    }
    t->own_stage = 0;
    return 0;
busy:
    snprintf(err, n, "Cannot replace the game data. Close the game and check the data folder permissions");
    return -1;
}
