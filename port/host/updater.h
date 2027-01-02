/* The game's own updates (updater.c): looks for a newer release on GitHub, holds its notes, and lets the setup's update script put it in.
 * Shown on the title screen and in Options > Updates (options.c), nowhere else. */
#ifndef PORT_UPDATER_H
#define PORT_UPDATER_H
#ifdef __cplusplus
extern "C" {
#endif

enum { UP_NONE, UP_CHECKING, UP_NEWEST, UP_UNKNOWN, UP_NEW, UP_INSTALLING, UP_READY };   /* UNKNOWN: GitHub was not reached */
enum { UPN_VERSION, UPN_HEAD, UPN_SUB, UPN_PARA, UPN_BULLET };   /* a paragraph of the notes; as in notes_text.h */

void updater_title(void);              /* each frame of the title screen: looks once by itself, unless the launcher's setting says no */
int updater_state(void);
const char* updater_version(void);     /* the version on offer, or the one that waits for the restart */
const char* updater_error(void);       /* why the last install failed, "" */
const char* updater_cannot(void);      /* why this copy can't put an update in by itself, NULL when it can */
int updater_percent(void);             /* of the install */
int updater_can_cancel(void);          /* not while files are being replaced */
void updater_check(void);
void updater_install(void);            /* the version on offer, no other */
void updater_cancel(void);
int updater_restart(void);             /* ends the game; the script sets the new one up and starts it. 0: that failed */
int updater_betas(void);               /* the launcher's "Get beta versions" */
void updater_betas_set(int on);
int updater_at_start(void);            /* the launcher's "Look for updates at start" */
void updater_at_start_set(int on);
const char* updater_launcher_ini(void);   /* the launcher's settings file, "" for a copy without one */
const char* updater_when(void);        /* when it last looked: "just now", "at 9:05 PM" */
int updater_compare(const char* a, const char* b);   /* two versions: -1 a is the older one, 1 the newer one, 0 the same or not known */
int updater_checking(void);            /* it uses plat_http_get, which does one request at a time */
int updater_notes(int i, int* kind, int* level, const char** text);   /* paragraph i in plain ASCII; 0: there is no such one */

#ifdef __cplusplus
}
#endif
#endif
