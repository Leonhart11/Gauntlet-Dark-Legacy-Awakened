/* Two small symbols beside a player's name in online matches: the system they play on, and keyboard and mouse or controller.
 * online.c tells the PCs of each other's (NET_K_GEAR); this draws them. */
#ifndef PORT_BADGES_H
#define PORT_BADGES_H
#ifdef __cplusplus
extern "C" {
#endif

/* online_gear(): the system times 4, and the input. 0: not known, or a version from before 1.0.0 */
enum { GEAR_KEYS = 1, GEAR_PAD = 2 };
enum { GEAR_WINDOWS = 1, GEAR_DECK, GEAR_LINUX, GEAR_MAC };

int badges_width(float size);       /* how much room the two take */
/* x: their left edge, y: their top, on the 2D screen; alpha 0 to 1. Nothing for a player whose gear is not known */
void badges_draw(int slot, float x, float y, float size, float alpha);
void badges_panels(void);           /* net_game.c: in play, at the bottom of the status panels */

#ifdef __cplusplus
}
#endif
#endif
