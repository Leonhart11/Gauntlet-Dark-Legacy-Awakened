/* The Save Files page of the title screen (options.c): backups of the heroes and settings, and putting one back. The work is done by the
 * launcher's own code (launcher/src/saves.c), so both make and read the same backups in save\backups. A restore changes files the game
 * reads only at its start, so it ends with the game starting again. */
#ifndef PORT_SAVEFILES_H
#define PORT_SAVEFILES_H
#ifdef __cplusplus
extern "C" {
#endif

#define SAVEFILES_ALL (-1)

int savefiles_look(void);              /* reads the folders again; the lists below are as of then. Returns how many heroes there are now */
int savefiles_backups(void);           /* newest first */
void savefiles_backup(int i, char* when, int wsize, char* what, int size);     /* "Dec 29 2026, 2:03 PM", "LEON, MERLIN, settings" */
int savefiles_rows(int i);             /* its heroes, then its settings when it has them */
int savefiles_row(int i, int row, char* name, int nsize, char* about, int asize, char* help, int hsize);     /* 1: it can be restored. SAVEFILES_ALL: everything */
/* they return 1 when it went well; msg: what happened, for the player */
int savefiles_make(char* msg, int size);         /* a backup of everything */
int savefiles_import(char* msg, int size);       /* what the player put in save\import (made when it isn't there) */
int savefiles_restore(int i, int row, char* msg, int size);       /* when it went well the game must start again: host_restart */

#ifdef __cplusplus
}
#endif
#endif
