// Linux only. Link with installer/install.c, libogre_res.a and -Wl,--wrap=rename.
// This harness only operates in the disposable setup created by hd49_install.py.
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "installer/install.h"
static int injected;
static int during_verify;
int __real_rename(const char *,const char *);
int __wrap_rename(const char *from,const char *to) {
    if (!during_verify && strstr(from,"/.hd49-stage-")) {
        injected++;
        errno=EACCES;
        return -1;
    }
    return __real_rename(from,to);
}
static void event(void *dir,InstallEvent ev,const char *text,int step,int total) {
    (void)text;
    if (during_verify && ev==IEV_STEP && step==total-1) {
        char path[1100];
        snprintf(path,sizeof path,"%s/data/.hd49-stage-2/manifest.ini",(char *)dir);
        assert(!remove(path));
        injected++;
    }
}
int main(int argc,char **argv) {
    assert(argc==4);
    during_verify=!strcmp(argv[3],"verify");
    char err[512];
    assert(install_run(argv[1],argv[2],event,argv[2],err,sizeof err,NULL)<0);
    assert(injected==1);
    assert(strstr(err,during_verify?"verification failed":"Cannot replace"));
    return 0;
}
