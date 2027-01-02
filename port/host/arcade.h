/* The arcade mode: the game's picture on the tube of a cabinet in a small, dim arcade, with clay hands that do what
 * every player does (two cabinets with more than four). Settings: [Arcade] in graphics.ini (settings.h).
 *   arcade.c      looks at the heroes in the game and hands them on; nothing extra is sent online: a hero of another PC
 *                 has its stick and buttons in PlayerControl too
 *   arcade_gl.c   what everybody does (coming, coin, playing, panic, slamming, leaving) and the drawing, with its own shaders
 *   arcade_snd.c  the cabinet's sound, the buttons and the room
 * There are two scenes: the arcade, and a friend's room at Christmas (arcade_home.h) with a television and wired controllers.
 * The arcade's pictures and recordings are in arcade.pak, a private add-on: never in the repository or a release. The
 * friend's room's are in home.pak, made without any photo or picture of the game. Both belong in "Scenes" in the HQ art's
 * folder ("HQ Assets\Scenes"); beside the program, their place until 1.0.1, still works. A file of another version or a
 * damaged one is passed over for a good one in another place. Without its file a scene is not in the menu. */
#ifndef PORT_ARCADE_H
#define PORT_ARCADE_H
#ifdef __cplusplus
extern "C" {
#endif

enum { ARC_MAGIC, ARC_FIGHT, ARC_TURBO, ARC_START, ARC_BUTTONS };
typedef struct ArcHero {
    int here, down;          /* in the game (online also while their hero is between two levels); fallen or dead */
    int cls, colour;         /* the hero (0 warrior ... 15 hyena, 16 Sumner), the player color 0-7 */
    float low;               /* 0 healthy to 1 nearly dead */
    float x, y;              /* the stick: right and up, 0 to 1 */
    unsigned held;           /* 1 << ARC_... */
} ArcHero;

/* arcade_gl.c */
int arcade_there(int scene);                         /* 1 the arcade, 2 the friend's room: its file is there (arcade_gl.c, pak_open) */
int arcade_wrong(int scene);                              /* ... not, but one of another version, or a damaged one */
void arcade_look_again(void);                        /* files that were not there may have come (download.c) */
int arcade_on(void);                                 /* the mode is on and can be drawn */
void arcade_rect(int win_w, int win_h, int* x, int* y, int* w, int* h);   /* the tube in the window (the first cabinet's) */
int arcade_mouse(int win_w, int win_h, int mx, int my, float* u, float* v);   /* 0-1 on the picture; 1: on a tube */
void arcade_draw(unsigned target, int win_w, int win_h, unsigned picture, const ArcHero heroes[8], double now);   /* picture: a texture, bottom row first */
void arcade_five(int a, int b);                       /* these two players have done something together: a high five */
void arcade_cheer(int i, int big);                   /* this player has a new level: hands in the air; big: 10, 20, 30 ... */
int arcade_wide(void);                               /* the picture is 16:9: a wide television, with Widescreen on. The cabinet's is always 4:3 */
unsigned arcade_picture(int* w, int* h);             /* the frame buffer to put the finished picture in, and its size */
unsigned arcade_picture_texture(void);

/* arcade.c */
void arcade_show(unsigned target, int win_w, int win_h);   /* once a frame, after the picture is in arcade_picture() */

/* arcade_snd.c */
enum { ARC_S_DOWN, ARC_S_UP, ARC_S_STICK, ARC_S_THUMP, ARC_S_COIN, ARC_S_SLAM, ARC_S_STEP, ARC_S_FLICK, ARC_S_CREDIT, ARC_S_SLAP, ARC_S_CLAP, ARC_S_PICK };
enum { ARC_R_ROOM, ARC_R_COIN, ARC_R_CLAP, ARC_RECS };   /* recordings of arcade.pak */
void arcade_recording(int which, const short* data, int frames, int channels);   /* data stays there for good */
void arcade_sound(int what, float pan, float loud);  /* any thread */
void arcade_mix(short* out, int frames, int rate);   /* the sound thread: adds to the finished stereo sound, and changes it */
void arcade_sound_set(int scene, int cabinet, int noise, int buttons);   /* scene 0 off, 1 the arcade, 2 the friend's room; cabinet 0 or 1; the others 0-100 */

#ifdef __cplusplus
}
#endif
#endif
