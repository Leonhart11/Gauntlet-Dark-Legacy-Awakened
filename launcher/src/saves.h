/* The saved heroes (Save files page): what is in the game's save folder, backups of it and of the settings, and putting one back (saves.c). */
#pragma once
#include "app.h"
#include "../../port/host/achieve.h"     /* how many achievements there are */

enum { SV_OK, SV_DAMAGED, SV_NEWER };                        /* can't be read; written by a newer version of the game */
typedef struct {
    int num, state;                                          /* the number in its file's name */
    char name[9]; int cls, color, level, gold;               /* of the class played last: each class has its own */
    int levels[16], stars[16];                               /* each class; prestige stars */
    char others[400];                                        /* "Warrior 12, Wizard 3 (1 star)": the other classes with progress */
    long long time;                                          /* the file's date: when the game saved it */
    unsigned sum;                                            /* of the file's contents */
    int end;                                                 /* it has Garm's Seals and rewards of its own (.gdlend) ... */
    int known, seals, medals;                                /* ... which could be read: the Seals, and how many achievements of SV_MEDALS */
} SaveHero;
#define SV_MEDALS ACHIEVEMENTS
#define SV_NSETS 7                                           /* the settings files a backup holds (saves.c) */
enum { SV_REPLACED = 1, SV_DELETED, SV_IMPORTED };           /* what a restore replaced; a deleted hero; brought in from another folder */
#define SV_ALL (-1)
#define SV_SETTINGS (-2)
typedef struct {
    char id[64]; int kept, when[6]; SaveHero *h; int n;      /* kept: not made by "Back up", but SV_REPLACED, SV_DELETED or SV_IMPORTED */
    unsigned has, set[SV_NSETS];                             /* which settings files it holds, a bit each (none: from before they were kept), and their sums */
} SaveBackup;

void saves_init(const char *launcher_ini);                   /* the launcher's own settings file */

/* looks at the folders again; force: also reads files that seem unchanged. Returns a number that is another one whenever something changed */
int saves_look(const char *install, int force);
const SaveHero *saves_heroes(int *n);                        /* by number */
const SaveBackup *saves_backups(int *n);                     /* newest first */
int saves_game_running(void);                                /* as of the last look */
const char *saves_class(int cls), *saves_color(int color);
/* where a backup's hero would go: its own number, or a free one when another hero has that by now. *now: what is there, or NULL.
 * Returns the number; -1 when this very save is there already */
int saves_target(const SaveHero *b, const SaveHero **now);
/* how many of a backup's settings files differ from the ones now; what: which settings, as "controls, graphics and launcher" */
int saves_settings_differ(const SaveBackup *b, char *what, int cap);
/* num SV_ALL: every hero, and the settings of the game and the launcher. msg: what happened, for the player */
int saves_backup(const char *install, int num, char *msg, int cap);
/* moves a hero's files, the control settings too, to a new "... deleted" backup. rev: what saves_look returned when the player saw the hero */
int saves_delete(const char *install, int num, int rev, char *msg, int cap);
/* another name for a hero, by the game's rules (src/code/game/select.c pc_ren_done, memcard.c pc_dir_rename): up to 6 of A to Z, 0 to 9 and _.
 * saves_name_bad: why it can't be that one, "" when there is nothing to do (no name, or the same), NULL when it can. rev: as with saves_delete */
const char *saves_name_bad(int num, const char *name);
int saves_rename(const char *install, int num, int rev, const char *name, char *msg, int cap);
/* a whole backup to the Recycle Bin. It stays when that isn't possible */
int saves_trash(const char *install, const char *id, char *msg, int cap);
/* one hero of a backup, only its settings with SV_SETTINGS, or everything with SV_ALL. rev: what saves_look returned when the player saw what it replaces.
 * add: the hero gets a free number and replaces nothing. When something fails, all is put back as it was */
int saves_restore(const char *install, const char *id, int hero, int add, int rev, char *msg, int cap);
/* backups from the folder the player picked (one backup, a folder of them, or another copy of the game) into the list of backups. Heroes and
 * settings in use stay as they are: saves_restore comes after. id: the entry to show, 64 bytes, "" when there is none */
int saves_import(const char *install, const char *picked, char *id, char *msg, int cap);
