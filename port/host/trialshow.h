/* What a random level shows of its Seals (trials.c decides, this draws): a row of ten rune stones that light up while it is played, and when it is
 * completed they fly together into the wax seal of a scroll that says what was earned. Also the symbols of its modifiers (modart.h). */
#ifndef PORT_TRIALSHOW_H
#define PORT_TRIALSHOW_H
#include "trials.h"
#define TRIAL_STONES 10
#define TRIAL_END_SECS 5.0f          /* the scroll's whole time, the stones' flight among it */
#define TRIAL_END_READ 2.6f          /* all of it is there: from now on a press goes on */
void trialshow_make(void);                       /* every frame of such a level: draws a part of the pictures, until they are all there */
void trialshow_begin(void);                      /* a level starts: no stone has just been lit */
void trialshow_stones(int lit);                  /* every frame they are to be seen */
void trialshow_mods(TrialMods mods, int counts, int secs, int adds, int seals);   /* `counts` has a small countdown at its corner unless secs is 0, `adds` "+seals" beside it unless that is 0; else the same for the modifiers' small symbols, in one line with the stones, right of them */
void trialshow_mod(int mod, float cx, float cy, float size, float seen);   /* one symbol, its middle there; seen: 0 to 1 */
/* `at` seconds after the end began; lit < 0: without stones. have: what each of the `heroes` has now, with its name when there are several */
void trialshow_end(float at, int lit, int seals, const char have[][32], int heroes);
void trialshow_tokens(float at, TrialMods mods, int heroes);   /* with it: the modifier tokens everybody got */
enum { SPRITE_CROWN, SPRITE_DIGIT, SPRITE_PLUS = SPRITE_DIGIT + 10, SPRITE_WORLD, SPRITES = SPRITE_WORLD + 9 };   /* the digits are for the windows, which show no text; from SPRITE_WORLD on: worldart.h */
void trialshow_world_make(int first, int n);      /* every frame they may be needed: paints the next of these pictures of worldart.h, a millisecond's work */
void trialshow_sprite(int which, float cx, float cy, float size, float seen);
void trialshow_window(int which, float x, float y, float high);   /* the same in a window of Party Cameras: gfx.h gfx_picture */
#endif
