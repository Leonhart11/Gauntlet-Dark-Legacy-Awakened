/* Gauntlet Launcher: what the ui*.c files share: the theme, the drawing and the widgets. Only they include it.
 * ui_: belongs to them together. What only one of them needs is static there. */
#ifndef LAUNCHER_UI_H
#define LAUNCHER_UI_H
#include "app.h"
#include "controls.h"
#include "hdpack.h"
#include "saves.h"
#include "music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void game_set_install(Game *g, const char *folder);

static const Color C_BG = HEX(0x110f12, 255), C_PANEL = HEX(0x18161b, 255), C_LINE = HEX(0x2b2731, 255),
                   C_GOLD = HEX(0xcaa75a, 255), C_PAPER = HEX(0xece4d2, 255), C_DIM = HEX(0xa69e8f, 255),
                   C_TEXT2 = HEX(0xe2dacb, 255), C_OK = HEX(0x8fd14f, 255), C_WARN = HEX(0xd9a23a, 255);
static const Color C_BTN = HEX(0x201e25, 255), C_BTN_HOV = HEX(0x2a2731, 255), C_BTN_LINE = HEX(0x3b3743, 255),
                   C_BTN_LINE_HOV = HEX(0x5a5463, 255), C_BOX_LINE = HEX(0x36323d, 255), C_WELL = HEX(0x0e0d10, 255);
enum {
    P_PLAY,
    P_CONTROLS,
    P_AUDIO,
    P_GRAPHICS,
    P_RULES,
    P_OPTIONS,
    P_EXTRAS,
    P_SETUP,
    P_SAVES,
    P_LOG,
    P_LAUNCHER,
    P_NEWS,
    P_COUNT
};
#define X(v) ((v) * ui_scale)
static const char *const n_text[] = { "Small", "Medium", "Large", "Extra large" };
typedef struct {
    int kind, idx, slot;
    unsigned held;
} UiCapture;
enum {
    GS_SWITCH,
    GS_PICK,
    GS_STEP,
    GS_SLIDE,
    GS_SIZE,
    GS_RES,
    GS_BUTTON
}; /* on/off, buttons side by side, < value >, a bar, the window's size (two keys), the fullscreen resolution (two keys), no
      setting but a button (names[0], gs_hit) */
typedef struct {
    const char *label, *help, *file, *sec, *key;
    int kind, def;    /* file NULL: the launcher's own, gldata\gauntlet.ini */
    int lo, hi, step; /* GS_SLIDE; step 0: 0-255 shown as percent */
    const int *vals;
    const char *const *names;
    int n;           /* GS_PICK, GS_STEP; names NULL: percent */
    const char *own; /* a hero can have their own, by this name (who_geti); file, sec and key are the shared ones */
} GSet;
static const int v0123[] = { 0, 1, 2, 3 };
#define GS_APPLY "Changes apply the next time the game starts."
static const GSet hq_sw = { "HQ Interface",
                            "Sharper letters, symbols, menus, level maps and loading pictures. Off: the original ones",
                            "graphics.ini",
                            "Graphics",
                            "SharpText",
                            GS_SWITCH,
                            1 };
static const char *const n_scene[] = { "Off", "Arcade", "Friend's Room" };
static const char *const n_lines[] = { "Off", "In scenes", "Always" };
enum { SCENE_FOLLOW = 1, SCENE_LINES = 2, SCENE_N = 7 };
static const GSet scene_set[SCENE_N] = { /* the game's Graphics > Scene */
                                         { "Scene", "Play in an old arcade or at home, with everyone's hands", "graphics.ini",
                                           "Graphics", "Arcade", GS_PICK, 0, 0, 0, 0, v0123, n_scene, 3 },
                                         { "Follow host", "Online, change scenes together with the host", "graphics.ini",
                                           "Graphics", "SceneFollowHost", GS_SWITCH, 0 },
                                         { "Scanlines", "The lines of an old screen. Always: without a scene too",
                                           "graphics.ini", "Graphics", "ArcadeScanlines", GS_PICK, 1, 0, 0, 0, v0123, n_lines,
                                           3 },
                                         { "Curved screen", "The bulge of an old screen", "graphics.ini", "Graphics",
                                           "ArcadeCurve", GS_SWITCH, 1 },
                                         { "Speaker sound", "The game sounds as from an old cabinet or TV", "graphics.ini",
                                           "Graphics", "ArcadeSound", GS_SWITCH, 1 },
                                         { "Room sounds", "What you hear around you", "graphics.ini", "Graphics", "ArcadeNoise",
                                           GS_SLIDE, 50, 0, 100, 5 },
                                         { "Button sounds", "Buttons, sticks, high fives and angry fists", "graphics.ini",
                                           "Graphics", "ArcadeButtons", GS_SLIDE, 60, 0, 100, 5 }
};
typedef struct {
    int on, pct, code, done;
    char msg[256], left[64], err[400];
} UiSetup;
typedef struct {
    int on, quiet, pct, again;
    char msg[256], err[300], ver[40];
} UiUpdate;
typedef struct {
    int rev;
    long long at;
    char open[64];
    int del;
    unsigned del_sum;
    char trash[64];
    int show;
    int ren;
    unsigned ren_sum;
    char ren_name[8];
    int ren_all;
} UiSaves;
enum { MP_PREV = 30, MP_PLAY, MP_NEXT, MP_MUTE, MP_VOL };

extern Color ui_accent, ui_accent2, ui_accent_dark;
extern char ui_root[PATHMAX], ui_data[PATHMAX], ui_cfg[PATHMAX + 32];
extern int ui_page, ui_sel, ui_quit, ui_from;
extern float ui_scale;
extern Image *ui_canvas;
extern float ui_mouse_x, ui_mouse_y;
extern int ui_mouse_down, ui_mouse_click, ui_mouse_press;
extern float ui_wheel;
extern int ui_hot_id, ui_active_id;
extern char ui_status_text[256];
extern float ui_scroll[P_COUNT];
extern float ui_grow;
extern int ui_left_on;
extern int ui_who, ui_picked;
extern UiCapture ui_capture;
extern int ui_b_open, ui_b_fam;
extern int ui_gs_bare;
extern int ui_gs_nudge;
extern UiSetup ui_setup;
extern UiUpdate ui_update;
extern UiSaves ui_saves;

/* ui.c */
void ui_status(const char *fmt, const char *a);
void ui_upper(char *s);
void ui_rect(float x, float y, float w, float h, float r, Color c);
void ui_rect_across(float x, float y, float w, float h, float r, Color a, Color b);
void ui_outline(float x, float y, float w, float h, float r, float t, Color c);
void ui_text_size_load(void);
float ui_text_px(float px);
float ui_text(int f, float px, float sp, float x, float y, Color c, const char *s);
float ui_text_width(int f, float px, float sp, const char *s);
float ui_text_wrap(int f, float px, float lh, float x, float y, float w, Color c, const char *s);
Color ui_alpha(Color c, int a);
int ui_inside(float x, float y, float w, float h);
int ui_button(int id, float x, float y, float w, float h, const char *label, int primary, int enabled);
void ui_eyebrow(float x, float y, const char *s);
void ui_mp_load(void);
int ui_mp_start(void);

/* ui_controls.c */
char *ui_who_file(Game *g, char *out);
int ui_who_geti(Game *g, const char *key, int def);
void ui_ctl_get(Game *g, const char *sec, const CtlAction *a, char v[CTL_SLOTS][24]);
const char *ui_ctl_sec(int pad);
const CtlAction *ui_ctl_row(int pad, int i);
void ui_ctl_assign(Game *g, const char *val);
void ui_centred(int f, float px, float x, float y, float w, Color c, const char *s);
unsigned ui_bind_button(int pad, const char *v);
const char *ui_button_text(int fam, unsigned id);
int ui_pad_fam(void);
int ui_who_player1(Game *g);
void ui_who_look(Game *g);
void ui_bind_close(void);
void ui_controls_page(void);

/* ui_settings.c */
int ui_gs_get(const GSet *s);
float ui_gs_row(int id, float x, float y, float w, const GSet *s, int enabled);
int ui_gs_cols(float w);
float ui_gs_grid(int id, float x, float y, float w, int cols, const GSet *s, int n, const int *en);
float ui_gs_grid_h(float w, int cols, const GSet *s, int n);
float ui_scroll_begin(float top);
void ui_scroll_end(float y);
void ui_scroll_quit(void);
int ui_gs_head(const char *title, const char *text);
float ui_controls_who(int id, float x, float y, float w);
float ui_controls_mouse(float x, float y, float w);
float ui_controls_rumble(float x, float y, float w);
float ui_controls_items(float x, float y, float w, int pad);
void ui_audio_page(void);
void ui_rules_page(void);
void ui_options_page(void);
void ui_graphics_page(void);

/* ui_setup.c */
int ui_setup_have(void);
void ui_setup_open(void);
void ui_read_line(const char *dir, const char *rel, char *out, int cap);
int ui_setup_update(Game *g, char *have, char *want, int cap);
void ui_setup_default_dir(char *out, int cap);
const char *ui_quoted(char *out, int cap, const char *s);
void ui_setup_poll(void);
void ui_path_box(float x, float y, float w, const char *path, const char *none);
void ui_setup_page(void);

/* ui_updates.c */
int ui_update_have(void);
int ui_betas_def(void);
int ui_betas_on(void);
int ui_update_run(const char *script, const char *what, char *err, int cap);
void ui_update_start(int install, int quiet);
int ui_news_on(void);
int ui_news_held(void);
void ui_news_open(void);
void ui_news_key(int key, int vk);
void ui_news_page(void);
void ui_betas_changed(void);
void ui_update_poll(void);

/* ui_extras.c */
void ui_extras_poll(void);
int ui_extras_bad(void);
void ui_extras_page(void);
void ui_left_poll(void);
void ui_left_go(void);
void ui_left_draw(void);

/* ui_saves.c */
void ui_sv_fit(int f, float px, float w, char *s);
const SaveHero *ui_ren_hero(void);
void ui_ren_key(int key, int vk);
void ui_saves_page(void);
void ui_launcher_page(void);
void ui_log_page(void);

#endif
