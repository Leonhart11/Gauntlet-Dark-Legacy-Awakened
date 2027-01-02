/* The optional downloads in the game's own menus: the HQ interface art and the scenes (the arcade and the friend's room), for a
 * player who doesn't have their files. "Download (83 MB)" stands in the place of the setting's value (options.c).
 *   download.c      what the menus ask, and what happens when the files are there
 *   download_win.c, port/unix/unix_download.c
 *                   the download itself on a thread of its own: launcher/src/hdpack.c, the same code, addresses, checksums
 *                   and folders as the launcher's HQ Extras page. A lock keeps the two programs apart.
 * Play goes on meanwhile. In an online match it takes only a part of the line. */
#ifndef PORT_DOWNLOAD_H
#define PORT_DOWNLOAD_H
#ifdef __cplusplus
extern "C" {
#endif

enum { DL_ART, DL_SCENES, DL_SETS };     /* as HD_ART, HD_SCENES in hdpack.h */
enum {
    DL_IDLE,
    DL_QUEUED,        /* the other one comes first */
    DL_LOADING,
    DL_INSTALLING,
    DL_RESTART,       /* the launcher has it and puts it in when the game is closed */
    DL_STOPPING
};
int download_state(int set, int* percent);
int download_busy(void);              /* a download runs or waits */
int download_size(int set);           /* in MB */
void download_start(int set);
void download_cancel(int set);
const char* download_help(int set);   /* a line for the menu: what it is, how it goes, or why the last try failed */
void download_look(void);             /* a page with these settings is open: files that the launcher or the player put there are found */
void download_frame(void);            /* every frame */

#ifdef __cplusplus
}
#endif
#endif
