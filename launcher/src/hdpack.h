/* Gauntlet Launcher: the optional downloads, the HQ interface art and the scenes (the Arcade and the Friend's Room of
 * the game's Graphics menu, in "Scenes" in the art's folder). Checks a folder of them and downloads them, on a thread of its own, one at a time.
 * No art is in the launcher or the repository: only the downloads' addresses and checksums (hdpack.c). */
#pragma once

#define HD_DIR "HQ Assets"                /* the folder's name, in the game folder unless the player picks another place */
#define HD_OLD "HD Assets"                /* its name until 1.0.0-beta7: used where it is there and the new one isn't */

enum { HD_ART, HD_SCENES, HD_SETS };         /* the downloads, "set" below */
typedef enum { HD_UNKNOWN, HD_NONE, HD_VALID, HD_PARTIAL, HD_CHANGED, HD_OWN } HdState;   /* OWN: packs, but none of the download's */
enum { HD_THERE, HD_DEFAULT, HD_LOOSE };  /* where: in the folder asked for, in the game folder's own, beside the game's program */
typedef struct {
    HdState state;
    int where, gone;                      /* gone: the folder asked for doesn't exist (or its drive) */
    int ok, changed, missing, extra;      /* files of the download; other packs */
    unsigned lack;                        /* which files are missing: bit 0 the first of the set; scenes: 1 Arcade, 2 Friend's Room */
    long long part;                       /* of the zip, from a download that was interrupted */
} HdInfo;

enum { HD_IDLE, HD_CHECKING, HD_DOWNLOADING, HD_VERIFYING, HD_UNPACKING, HD_WAITING, HD_STOPPING };

/* why a download ended without its files */
enum { HD_E_NONE, HD_E_CANCELLED, HD_E_FOLDER, HD_E_ROOM, HD_E_FULL, HD_E_SERVER, HD_E_BROKE_OFF, HD_E_OFFLINE, HD_E_WRONG, HD_E_FILES, HD_E_STOPPED };

void hd_init(const char *datadir);
void hd_check(const char *folder, const char *install, int again);  /* again: read every file, whatever is remembered */
int hd_download(const char *folder, const char *install, int set);  /* 0: something else is running */
void hd_cancel(void);
void hd_stop(void);                       /* the launcher closes: stops, what is there of a download stays for the next time */
void hd_poll(void);                       /* once a frame: takes a finished result over */
int hd_phase(void);
int hd_which(void);                       /* the set that is being downloaded or read; the check after a download reads both */
int hd_last(void);                        /* the set of the download that runs, else of the last one that ended */
int hd_downloading(void);                 /* a download, from its start to the finished folder; HD_WAITING is part of it: it has come, but the running game uses files it replaces */
void hd_progress(long long *done, long long *total);
long long hd_size(int set);               /* of the download */
int hd_files(void);
int hd_error(void);                       /* HD_E_ of the last download, once hd_poll has taken it over */
int hd_begun(const char *folder, int set);   /* a part of that zip is there: a download goes on from it */
int hd_locked(const char *folder);        /* another program downloads into it right now; not while this one does */
void hd_leave(unsigned files);            /* the game: these files of the next download's set stay as they are, bit 0 the first (it has them open) */
#ifdef HD_IN_GAME
void hd_pace(int bytes);                  /* port/host/download.c: may wait, so that an online match keeps its share of the line */
#endif
const HdInfo *hd_info(int set);
const char *hd_note(int set, int *bad);   /* how the last download ended, once hd_poll has taken it over (hd_phase is HD_IDLE); "" when it was another set's or there was none */
void hd_note_clear(void);
void hd_default(const char *install, char *out, int cap);   /* the folder in the game folder, by its new or old name */
void hd_renamed(char *dir);               /* a folder of the player's own that was renamed from the old name to the new one */
void hd_resolve(const char *picked, char *out, int cap);  /* the art's folder for a folder the player picked */
