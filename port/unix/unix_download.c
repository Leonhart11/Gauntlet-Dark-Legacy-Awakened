/* Linux and Mac: the launcher's downloader (launcher/src/hdpack.c) in the game, for port/host/download.c. */
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wmisleading-indentation"
#pragma clang diagnostic ignored "-Wparentheses"
#pragma clang diagnostic ignored "-Wformat-truncation"
#define HD_IN_GAME
#define DL_AGENT "GauntletDL"
#define LAUNCHER_LINUX
#include "../../launcher/src/app.h"
#include "../../launcher/src/plat_dl.h"

static void *t_run(void *fn) {
#ifdef __linux__
    setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 10);     /* the game comes first */
#endif
    ((void (*)(void))fn)();
    return NULL;
}
int plat_thread(void (*fn)(void)) {
    pthread_t t;
    if (pthread_create(&t, NULL, t_run, (void *)fn)) return 0;
    pthread_detach(t);
    return 1;
}
void plat_wake(void) {}
#define STB_IMAGE_IMPLEMENTATION      /* only its unzipping is used */
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../../launcher/src/hdpack.c"
