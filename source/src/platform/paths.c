#include "paths.h"
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "res/fsutil.h"

static int overlong;
static char install[1024], pack[1100], user[1100];

// Drop a trailing slash left by SDL_GetBasePath().
static void set_dir(char *dst, size_t n, const char *src) {
    if (!*src || strlen(src)>980 || strlen(src)>=n) overlong=1;
    snprintf(dst, n, "%s", src);
    size_t l = strlen(dst);
    while (l > 1 && (dst[l - 1] == '/' || dst[l - 1] == '\\')) dst[--l] = 0;
}

void paths_init(const char *data_override, const char *user_override) {
    overlong=0;
    if (data_override) set_dir(install, sizeof install, data_override);
    else {
#ifdef __APPLE__
        // Build on Mac creates adjacent command-line programs. Use the
        // same executable location as the installer, even outside a bundle.
        char folder[1100];
        if(fs_exe_dir(folder,sizeof folder)!=0) { overlong=1; folder[0]=0; }
        set_dir(install,sizeof install,folder);
#else
        char *base = SDL_GetBasePath();
        if (!base) overlong=1;
        set_dir(install, sizeof install, base ? base : ".");
        if (base) SDL_free(base);
#endif
    }
    snprintf(pack, sizeof pack, "%s/data/base", install);
    if (user_override) set_dir(user, sizeof user, user_override);
    else snprintf(user, sizeof user, "%s/user", install);
    if (strlen(user)>980) overlong=1;
}

const char *paths_install(void) { return install; }
const char *paths_pack(void) { return pack; }
const char *paths_user(void) { return user; }

void paths_user_file(char *out, size_t n, const char *name) {
    fs_mkdir_p(user);
    snprintf(out, n, "%s/%s", user, name);
}

int hd49_paths_ok(void) { return !overlong; }
#include "profile_guard.h"
