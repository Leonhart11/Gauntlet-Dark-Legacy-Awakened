/* Coop Scaling's numbers on the screen: for some seconds at the right side as a level starts and when the heroes become more or
 * fewer, what enemies' damage and health, gold and experience are multiplied by at that moment. */
#ifndef PORT_VETSHOW_H
#define PORT_VETSHOW_H
#ifdef __cplusplus
extern "C" {
#endif

/* coop.c. heroes: how many Coop Scaling counts, 0 while it is off */
void vetshow_level(int heroes, int tower);   /* a level starts */
void vetshow_count(int heroes);              /* every frame of play */
void vetshow_frame(void);                    /* net_game.c, every frame: draws them */

#ifdef __cplusplus
}
#endif
#endif
