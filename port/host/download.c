/* The optional downloads in the game's menus (see download.h). Everything here runs on the game's own thread. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "launcher/src/hdpack.h"
#include "arcade.h"
#include "download.h"
#include "updater.h"
#include "gfx.h"
#include "hdart.h"
#include "host.h"
#include "net_game.h"
#include "online.h"
#include "settings.h"

#define ONLINE_RATE 500000            /* bytes a second beside an online match */

static int s_want[DL_SETS], s_now = -1, s_stop, s_begun[DL_SETS];
static const char* s_error[DL_SETS];
static char s_room[60];
static volatile LONG s_slow;

/* on the download's thread, after every piece */
void hd_pace(int bytes) {
    if (s_slow) Sleep((DWORD)(bytes / (ONLINE_RATE / 1000)));
}

/* where the files go, as the launcher has it: the player's own folder while it is there, else the one beside the program.
 * install: the program's folder. 0: a name too long */
static int folders(char* folder, char* install, int size) {
    wchar_t w[MAX_PATH + 16];
    int i, n;
    for (i = 3; i >= 0; i -= 3) {
        char* out = i ? install : folder;
        if (!hdart_place(i, w, MAX_PATH)) {
            if (i) return 0;
            out[0] = 0;
            break;
        }
        if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, size, NULL, NULL)) return 0;
        n = (int)strlen(out);
        if (n > 1 && out[n - 1] == '\\' && out[n - 2] != ':') out[n - 1] = 0;
#ifndef _WIN32
        for (n = 0; out[n]; n++) if (out[n] == '\\') out[n] = '/';
#endif
        if (i == 0 && GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES) out[0] = 0;   /* its drive is gone */
    }
    if (!folder[0]) hd_default(install, folder, size);
    return 1;
}

static int there(int set) { return set == DL_ART ? hdart_there() : arcade_there(1) && arcade_there(2); }

/* files that were not there are looked for again. 1: something new */
static int look(int set) {
    int a, b;
    if (set == DL_ART) {
        if (hdart_there() || !hdart_look_again()) return 0;
        gfx_art_came();
        return 1;
    }
    a = arcade_there(1);
    b = arcade_there(2);
    arcade_look_again();
    return arcade_there(1) != a || arcade_there(2) != b;
}

int download_size(int set) { return (int)((hd_size(set) + 500000) / 1000000); }
int download_busy(void) { return s_now >= 0 || s_want[0] || s_want[1]; }

int download_state(int set, int* percent) {
    long long done, total;
    int phase;
    *percent = 0;
    if (s_now != set) return s_want[set] ? DL_QUEUED : DL_IDLE;
    phase = hd_phase();
    if (s_stop || phase == HD_STOPPING) return DL_STOPPING;
    if (phase == HD_WAITING) return DL_RESTART;
    if (phase != HD_DOWNLOADING) return DL_INSTALLING;
    hd_progress(&done, &total);
    if (total > 0) *percent = (int)(done * 100 / total);
    if (*percent > 100) *percent = 100;
    return DL_LOADING;
}

void download_start(int set) {
    if (s_want[set] || there(set)) return;
    s_error[set] = NULL;
    s_want[set] = 1;
    host_log("download: %s wanted\n", set == DL_ART ? "the HQ interface" : "the scenes");
}

void download_cancel(int set) {
    if (s_now != set) {
        s_want[set] = 0;
        return;
    }
    if (hd_phase() != HD_DOWNLOADING && hd_phase() != HD_WAITING) return;   /* the files are being put in: a moment */
    s_stop = 1;
    hd_cancel();
}

static const char* reason(int why) {
    switch (why) {
    case HD_E_FOLDER: return "The game's folder can't be written to";
    case HD_E_ROOM:
        return s_room;
    case HD_E_FULL: return "The drive may be full. Nothing was changed";
    case HD_E_SERVER: return "The Internet Archive is busy. Try again later";
    case HD_E_BROKE_OFF: return "The connection broke off. Select to go on from there";
    case HD_E_OFFLINE: return "The Internet Archive can't be reached. Try again later";
    case HD_E_WRONG: return "The download was damaged. Nothing was changed";
    case HD_E_FILES: return "The files can't be put in place. Nothing was changed";
    case HD_E_STOPPED: return "The download was stopped in the launcher";
    }
    return "The download didn't work. Nothing was changed";
}

static void launch(int set) {
    char folder[1024], install[1024];
    if (!folders(folder, install, sizeof folder)) {
        s_want[set] = 0;
        s_error[set] = reason(HD_E_FOLDER);
        return;
    }
    /* a scene that is there may be on the screen: its file stays */
    hd_leave(set == DL_SCENES ? (arcade_there(1) ? 1 : 0) | (arcade_there(2) ? 2 : 0) : 0);
    s_stop = 0;
    if (!hd_download(folder, install, set)) return;   /* the next frame tries again */
    s_now = set;
    host_log("download: into %s\n", folder);
}

static void finished(int set) {
    int why = hd_error(), bad;
    const char* name = set == DL_ART ? "HQ Interface" : "Scenes";
    host_log("download: over (%d): %s\n", why, hd_note(set, &bad));
    s_want[set] = 0;
    s_now = -1;
    s_stop = 0;
    if (why == HD_E_CANCELLED) return;
    if (why == HD_E_NONE) {
        look(set);
        if (there(set)) {
            if (set == DL_ART) {   /* that is what it was downloaded for */
                g_gfx.sharp_text = 1;
                gfx_settings_apply();
                net_note(8.0, "The HQ Interface is ready");
            } else {
                net_note(8.0, "The scenes are ready: Settings, Graphics, Scene");
            }
            return;
        }
        s_error[set] = "The files don't fit this version of the game";
    } else {
        if (why == HD_E_ROOM) snprintf(s_room, sizeof s_room, "Not enough room on the drive. %d MB are needed", set == DL_ART ? 180 : 240);
        s_error[set] = reason(why);
    }
    net_note(8.0, "%s: the download didn't work. See Settings, Graphics", name);
}

const char* download_help(int set) {
    int percent, state = download_state(set, &percent);
    switch (state) {
    case DL_QUEUED: return "Starts when the other download is done";
    case DL_LOADING: return "You can keep playing. Select to stop the download";
    case DL_INSTALLING: return "Checking the files and putting them in place";
    case DL_RESTART: return "The launcher puts it in when you close the game";
    case DL_STOPPING: return "Stopping the download";
    }
    if (s_error[set]) return s_error[set];
    if (s_begun[set]) return "Goes on where it stopped. You can keep playing";
    return set == DL_ART ? "Sharp letters and pictures. You can keep playing" : "Arcade and Friend's Room. You can keep playing";
}

void download_look(void) {
    static double at;
    char folder[1024], install[1024];
    double now = host_seconds();
    int i;
    if (s_now >= 0 || (at > 0 && now - at < 2)) return;
    at = now;
    if (there(0) && there(1)) return;
    if (!folders(folder, install, sizeof folder)) return;
    if (hd_locked(folder)) return;   /* the launcher is at it, and the files come one by one */
    for (i = 0; i < DL_SETS; i++) {
        if (there(i)) continue;
        s_begun[i] = hd_begun(folder, i);
        if (look(i)) host_log("download: new files found\n");
    }
}

void download_frame(void) {
    int i;
    InterlockedExchange(&s_slow, net_on() ? 1 : 0);
    if (s_now >= 0) {
        hd_poll();
        if (hd_phase() == HD_IDLE) finished(s_now);
        return;
    }
    if (updater_checking()) return;     /* one request at a time: it takes a few seconds (updater.c) */
    for (i = 0; i < DL_SETS && s_now < 0; i++)
        if (s_want[i]) launch(i);
}
