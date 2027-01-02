/* code/game/options.c: .text 0x80070A60-0x800745D0 (Xbox OPTIONS.OBJ). */
#include "common.h"
#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
#endif
#include "code/game/options.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_frame.h"
#include "code/game/atree.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/tower.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/shop.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/select.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "game/pbwindow.h"
#include "dolphin/os.h"

/* Xbox struct AUDIO_SLIDER; win[] is left, bar_gray, bar_pink, marker, right */
typedef struct AUDIO_SLIDER {
    s32 vol;
    void *win[5];
} AUDIO_SLIDER;

/* View of .bss 0x80274E00..0x80274EA0: tbuf (0x40; the "Player %d" text
 * buffer), options_stack, music_slider, sfx_slider, then GamePrefs
 * (PREFS). Xbox OPTIONS.OBJ names and order: tbuf 0x40, options_stack 0x10,
 * music_slider 0x18 (Xbox spacing); sfx_slider follows music_slider in both. */
#define OPTG (*(OPTGLOBALS *)tbuf)

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* an object of the .data block, off bytes from audio_options_entries */
#ifdef PC_PTR8
#define OPT_AT(block, off, name) ((u8 *)&(name))
#else
#define OPT_AT(block, off, name) ((block) + (off))
#endif

typedef struct OPTGLOBALS {
    char tbuf[0x40];
    OPTMENU *options_stack[4];
    AUDIO_SLIDER music_slider;
    AUDIO_SLIDER sfx_slider;
    PREFS prefs;       /* 0x80: GamePrefs */
} OPTGLOBALS;

typedef struct CTLBLIT {
    char *name;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    void *win;
} CTLBLIT;

typedef struct CTLLABEL {
    s32 type;
    s32 x;
    s32 y;
} CTLLABEL;



/* ------------------------------------------------------------------ */
/* functions                                                           */
/* ------------------------------------------------------------------ */


s32 OptionsStart(s32);
void do_screenmenu(void);
void do_controlsmenu(OPTMENU *, s32);
void do_audiomenu(OPTMENU *);
void position_audioslider(AUDIO_SLIDER *, s32, s32, s32, s32, s32);
void start_audioslider(AUDIO_SLIDER *);
s32 do_optmenu(OPTMENU *, s32);
void show_optmenu(OPTMENU *);
void end_optmenu(s32, s32);
s32 finish_optmenu(OPTMENU *, s32);
void remove_optmenu(OPTMENU *);
void end_all_optmenus(void);
void start_optmenu(OPTMENU *, s32);
void start_optmenu_nostack(OPTMENU *, s32);
void next_rune_hint(s32);
void next_legend_hint(s32);
void next_boss_hint(s32);
void next_general_hint(s32);

/* ---- .data: option menus (0x8011DD20) ---- */

OPTMENU_ENTRY audio_options_entries[4] GC_ORDERED_DATA(gdloptd, 01) = {
    {"Music Volume", 23, 52, 0, 0x0, 0, 0, 0, 0},
    {"Sfx Volume", 24, 52, 0, 0x0, 0, 0, 0, 0},
    {"Mono", 25, 0, "Stereo", 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
s32 titlemenu_rgb_off[3] GC_ORDERED_DATA(gdloptd, 02) = {180, 50, 10};
s32 titlemenu_rgb_on[3] GC_ORDERED_DATA(gdloptd, 03) = {255, 255, 255};
s32 titlemenu_rgb_hi[3] GC_ORDERED_DATA(gdloptd, 04) = {130, 0, 234};
s32 optmenu_rgb_off[3] GC_ORDERED_DATA(gdloptd, 05) = {92, 26, 3};
s32 optmenu_rgb_on[3] GC_ORDERED_DATA(gdloptd, 06) = {255, 255, 255};
s32 optmenu_rgb_hi[3] GC_ORDERED_DATA(gdloptd, 07) = {130, 0, 234};
s32 optmenu_rgb_text[3] GC_ORDERED_DATA(gdloptd, 08) = {255, 255, 255};
s32 optmenu_rgb_ctls[3] GC_ORDERED_DATA(gdloptd, 09) = {0, 0, 0};
char optmenu_icon[11] GC_ORDERED_DATA(gdloptd, 10) = "ICON_ARROW";
char optmenu_blit[9] GC_ORDERED_DATA(gdloptd, 11) = "SCROLL_A";
char optmenu_burn[11] GC_ORDERED_DATA(gdloptd, 12) = "LOGO_BURN1";
char optplain_blit[9] GC_ORDERED_DATA(gdloptd, 13) = "SCROLL_A";
char yes_no[2][8] GC_ORDERED_DATA(gdloptd, 14) = {"No", "Yes"};
OPTMENU_ENTRY title_menu_entries[3] GC_ORDERED_DATA(gdloptd, 15) = {
    {"Start", 11, 0, 0, 0x0, 0, 0, 0, 0},
    {"Options", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU title_menu GC_ORDERED_DATA(gdloptd, 16) = {2, 1.2f, 0, -256, 304, -1, -1, title_menu_entries, 0, 0, titlemenu_rgb_off, titlemenu_rgb_on, titlemenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, 0, -1, -1, 0, 0, 0, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY title_options_entries[5] GC_ORDERED_DATA(gdloptd, 17) = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU title_options GC_ORDERED_DATA(gdloptd, 18) = {5, 1.2f, "Options", 128, -1, -1, -1, title_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
#ifdef PLATFORM_PC
/* Quit to desktop: a third title menu item, and Back on the title menu, ask first */
#define PC_QUIT_ITEM 0x72
#define PC_QUIT_NO 0x70
#define PC_QUIT_YES 0x71
#define PC_QUIT_ASK 0x6E
static OPTMENU_ENTRY pc_title_menu_entries[5] = {
    {"Start", 11, 0, 0, 0x0, 0, 0, 0, 0},
    {"Online", 0x75 /* PC_ONLINE_ITEM */, 0, 0, 0x0, 0, 0, 0, 0},
    {"Options", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit", PC_QUIT_ITEM, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_quit_entries[3] = {
    {"No", PC_QUIT_NO, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", PC_QUIT_YES, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU pc_quit_menu = {44, 1.2f, "Quit to desktop?", 112, 150, -1, -1, pc_quit_entries, 243, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.9f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
void host_quit(void);
/* the pause menus' Quit Game and Quit Level: "Quit to Desktop" does what Yes does in Quit Game, and then ends the program
   (net_quit_game). In a level nothing is saved, as with Quit Level. It asks once more first, as the title menu's Quit does */
s32 pc_quit_desktop;
static OPTMENU_ENTRY pc_quitlevel_entries[4] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit to Desktop", PC_QUIT_ASK, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_quitgame_entries[4] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit to Desktop", PC_QUIT_ASK, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU pc_sure_menu = {58, 1.2f, "Are You Sure?", -256, -1, -1, -1, pc_quit_entries, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
#endif
OPTMENU_ENTRY tower_menu_entries[6] GC_ORDERED_DATA(gdloptd, 19) = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU tower_menu GC_ORDERED_DATA(gdloptd, 20) = {3, 1.2f, "Tower Menu", 128, -1, -1, -1, tower_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY tower_options_entries[4] GC_ORDERED_DATA(gdloptd, 21) = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU tower_options GC_ORDERED_DATA(gdloptd, 22) = {6, 1.2f, "Settings", 128, -1, -1, -1, tower_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY game_menu_entries[3] GC_ORDERED_DATA(gdloptd, 23) = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU game_menu GC_ORDERED_DATA(gdloptd, 24) = {4, 1.2f, "Game Menu", 128, -1, -1, -1, game_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY game_options_entries[3] GC_ORDERED_DATA(gdloptd, 25) = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU game_options GC_ORDERED_DATA(gdloptd, 26) = {7, 1.2f, "Settings", 128, -1, -1, -1, game_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY gameoption_entries[3] GC_ORDERED_DATA(gdloptd, 27) = {
    {"Difficulty", 18, 0, 0, 0x0, 0, 0, 0, 0},
    {"Multiplayer Mode", 19, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU gameoption_options GC_ORDERED_DATA(gdloptd, 28) = {9, 1.2f, "Game Options", 128, -1, -1, -1, gameoption_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY quitlevel_entries[3] GC_ORDERED_DATA(gdloptd, 29) = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU quitlevel_question GC_ORDERED_DATA(gdloptd, 30) = {20, 1.2f, "Abort Level?", -256, -1, -1, -1, quitlevel_entries, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU audio_options GC_ORDERED_DATA(gdloptd, 31) = {8, 1.2f, "Audio", 128, 108, -1, -1, audio_options_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.8f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY quitgame_entries[3] GC_ORDERED_DATA(gdloptd, 32) = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU quitgame_question GC_ORDERED_DATA(gdloptd, 33) = {19, 1.2f, "Quit Game?", -256, -1, -1, -1, quitgame_entries, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY difficulty_options_entries[4] GC_ORDERED_DATA(gdloptd, 34) = {
    {"Easy", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Medium", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Hard", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU difficulty_options GC_ORDERED_DATA(gdloptd, 35) = {10, 1.2f, "Difficulty", 128, -1, -1, -1, difficulty_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY multiplayer_options_entries[4] GC_ORDERED_DATA(gdloptd, 36) = {
    {"Normal", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Stun Other Players", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Hurt Other Players", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU multiplayer_options GC_ORDERED_DATA(gdloptd, 37) = {11, 1.2f, "Multiplayer Mode", 128, -1, -1, -1, multiplayer_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY compass_options_entries[3] GC_ORDERED_DATA(gdloptd, 38) = {
    {"Hide", 32, 0, 0, 0x0, 0, 0, 0, 0},
    {"Show", 31, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU compass_options GC_ORDERED_DATA(gdloptd, 39) = {12, 1.2f, "Compass", 128, -1, -1, -1, compass_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
char opt_controls_desc[4][16] GC_ORDERED_DATA(gdloptd, 40) = {"Default", "Arcade", "Robotron", "One Handed"};
OPTMENU_ENTRY controls_options_entries[5] GC_ORDERED_DATA(gdloptd, 41) = {
    {"Style ", 33, 0, 0, 0x0, 0, 0, 0, 0},
    {"Rumble Feature ", 34, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Aim ", 35, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Attack ", 36, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU controls_options GC_ORDERED_DATA(gdloptd, 42) = {13, 1.2f, "Controls", 128, -1, -1, -1, controls_options_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY controlstyle_options_entries[2] GC_ORDERED_DATA(gdloptd, 43) = {
    {opt_controls_desc[0], 33, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU controlstyle_options GC_ORDERED_DATA(gdloptd, 44) = {14, 1.2f, "Control Style", -256, 265, -1, -1, controlstyle_options_entries, 502, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -48, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_rumble_entries[3] GC_ORDERED_DATA(gdloptd, 45) = {
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {"On", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_rumble_options GC_ORDERED_DATA(gdloptd, 46) = {15, 1.2f, "Rumble Feature", 128, -1, -1, -1, control_rumble_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_autoaim_entries[3] GC_ORDERED_DATA(gdloptd, 47) = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_autoaim_options GC_ORDERED_DATA(gdloptd, 48) = {16, 1.2f, "Auto Aim", 128, -1, -1, -1, control_autoaim_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY control_autoattack_entries[3] GC_ORDERED_DATA(gdloptd, 49) = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU control_autoattack_options GC_ORDERED_DATA(gdloptd, 50) = {17, 1.2f, "Auto Attack", 128, -1, -1, -1, control_autoattack_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY hint_menu_entries[5] GC_ORDERED_DATA(gdloptd, 51) = {
    {"General Hints", 39, 0, 0, 0x0, 0, 0, 0, 0},
    {"Guardians", 40, 0, 0, 0x0, 0, 0, 0, 0},
    {"Items of Legend", 41, 0, 0, 0x0, 0, 0, 0, 0},
    {"Runestones", 42, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hint_menu GC_ORDERED_DATA(gdloptd, 52) = {22, 1.2f, "How Can I Help You?", 128, -1, -1, -1, hint_menu_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU_ENTRY hint_general_entries[1] GC_ORDERED_DATA(gdloptd, 53) = {
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hint_general_menu GC_ORDERED_DATA(gdloptd, 54) = {23, 0.8f, "", 192, -1, -1, -1, hint_general_entries, 113, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, 0, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
s32 rune_idx_table[13] GC_ORDERED_DATA(gdloptd, 55) = {8, 9, 4, 1, 2, 3, 10, 7, 5, 6, 11, 12, 13};
f32 icon_pyrscale[3] GC_ORDERED_DATA(gdloptd, 56) = {1.0f, 1.0f, 1.0f}; /* Xbox OPTIONS.OBJ: icon_pyrscale sits between optplyr_scale and slider_dxl; GC keeps that .sdata run (options_level .. slider_dxr) in the same order minus this 12-byte array, which stays in .data */
CTLLABEL ctl_label_pos[16] GC_ORDERED_DATA(gdloptd, 57) = {{2, -125, 108}, {2, -142, 128}, {2, -155, 145}, {2, -155, 174}, {2, -152, 200}, {2, -136, 223}, {1, -26, 256}, {1, 30, 256}, {2, -72, 245}, {0, 72, 245}, {0, 127, 110}, {0, 140, 128}, {0, 136, 148}, {0, 156, 168}, {0, 136, 191}, {0, 160, 222}};
CTLBLIT opt_ctlblit[3] GC_ORDERED_DATA(gdloptd, 58) = {{"CONTROLER_1", 96, 104, -1, -1, 0}, {"CONTROLER_2", 352, 104, -1, -1, 0}, {"CONTROLER_3", 128, 232, -1, -1, 0}};
/* ---- .sdata ---- */
s32 OPTMENU_FADE = 40;
s32 OPTMENU_FADE_HOLD = 5;
s32 OPTMENU_FONT = 6;
s32 OPTMENU_MARGIN_X = 64;
s32 OPTMENU_MARGIN_Y = 64;
s32 OPTMENU_MARGIN_TITLE = 58;
s32 OPTMENU_MARGIN_PLAYER = 34;
f32 OPTMENU_SCROLLZ = 63900.0f;
s32 OPTMENU_ICON_TIME = 15;
s32 general_hint_index = -1;
s32 boss_hint_index = -1;
s32 legend_hint_index = -1;
s32 rune_hint_index = -1;
s32 options_level = -1;
s32 OPTMENU_FINISH_FRAMES = 30;
s32 optmenu_choice_twice = 1;
f32 optmenu_icon_z = 1.1f;
f32 msg_scale = 0.667f;
f32 optplyr_scale = 0.667f;
s32 slider_dxl = -52;
s32 slider_dxr = -24;
s32 OPTAUDIO_VOL_WIDTH = 264;
s32 OPTAUDIO_VOL_HEIGHT = 64;
s32 OPTCTL_FONT = -1;
f32 OPTCTL_SCALE = 1.0f;
s32 OPTCTL_DY = 2;

/* ---- .sbss (reverse definition order) ---- */
/* WelcomeFlag (0x80344AF8) is defined in player.c: do_players drives it. */
s32 quit_game;
s32 quit_level;
s32 hints_inited;
s32 titlemenu_changed;
s32 titlemenu_startgame;
s32 OPTMENU_VOL_DY;
s32 sfx_sound_count;
s32 rune_hint_num;
s32 rune_hint_pass;
s32 legend_hint_num;
s32 legend_hint_pass;
s32 boss_hint_num;
s32 boss_hint_pass;
s32 general_hint_num;
s32 hint_submenu;
s32 OPTMSG_SHADOW;
s32 OPTMENU_SHADOW;
s32 control_style;
s32 screen_dy;
s32 screen_dx;
s32 vb_elapsed_menu;
s32 optmenu_abortall;
s32 optmenu_disable;
s32 optmenu_active;

/* ---- .bss ---- */
/* OPTG views tbuf, options_stack and GamePrefs as one block (OPTGLOBALS):
 * GC_ORDERED_BSS keeps that layout on the PC; pc_check_opt_block checks it. */
GC_ORDERED_BSS(gdlopt, 01) char tbuf[0x40];
GC_ORDERED_BSS(gdlopt, 02) OPTMENU *options_stack
#ifdef PC_PTR8
    [4 + 2 * sizeof(AUDIO_SLIDER) / sizeof(void *)];
#else
    [16];
#endif
/* Xbox options_stack is 0x10 (4 menus, the depth start_optmenu allows); 16 keeps the 0x40 symbol that covers music_slider/sfx_slider */
GC_ORDERED_BSS(gdlopt, 03) PREFS GamePrefs;
#ifdef PLATFORM_PC
void OSPanic(const char* file, int line, const char* msg, ...);
__attribute__((constructor)) static void pc_check_opt_block(void) {
    if (!GC_AT_OFFSET(tbuf, 0x40, options_stack) || !GC_AT_OFFSET(tbuf, offsetof(OPTGLOBALS, prefs), &GamePrefs))
        OSPanic("options.c", 0, "options block layout differs from the GameCube");
}
#endif

s32 HintMenu(s32 pidx) {
    if (pidx < 0) {
        hints_inited = 0;
        return 0;
    }
    if (optmenu_active != 0) {
        return 0;
    }
    if (hints_inited == 0) {
        hints_inited = 1;
        next_general_hint(0);
    }
    next_boss_hint(0);
    next_legend_hint(0);
    next_rune_hint(0);
    optmenu_abortall = 0;
    start_optmenu(&hint_menu, pidx);
    return 1;
}


void TitleMenuEnd(void) {
    if (optmenu_active != 0) {
        end_optmenu(-1, 1);
    }
    titlemenu_startgame = 0;
}

s32 TitleMenu(s32 y) {
    s32 ret;

#ifdef PLATFORM_PC
    y -= 17;   /* room for four rows, clear of the word under the logo (awakened.c) */
#endif
    title_menu.y = y;
    ret = 0;
    if (titlemenu_startgame != 0 && optmenu_active == 0) {
        return 2;
    }
    if (optmenu_active == 2) {
        if (titlemenu_changed != 0) {
            titlemenu_changed = 0;
            ret = 1;
        }
    } else if (optmenu_active != 0) {
        ret = 1;
    }
    return ret;
}


void TitleMenuInit(s32 pidx) {
    optmenu_abortall = 0;
#ifdef PLATFORM_PC
    title_menu.entries = pc_title_menu_entries;
    title_menu.nentries = 0;
    title_menu.scale = 0.68f;
    title_menu.iconscale = 0.04f;
#endif
    start_optmenu(&title_menu, pidx);
}


void DeleteOptionBlits(void) {

}

BOOL OptionsDone(void) {
    if (FireScrollActive() != 0) {
        return FALSE;
    }
    if (optmenu_active != 0) {
        return FALSE;
    }
    return TRUE;
}


static inline u32 PackColor(s32 *c) {
    return ((c[0] & 0xFF) << 16) | ((c[1] & 0xFF) << 8) | (c[2] & 0xFF);
}

static inline s32 ClampInt(s32 v, s32 lo, s32 hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline void LoadSprite(CTLBLIT *s) {
    s->win = MBOX_NewBlit(s->name, s->x, s->y);
    MBBlitSetSize(s->win, s->w, s->h);
}

/* Xbox OPTIONS.OBJ update_options_time(): sets vb_elapsed_menu (under
 * AuxLevels bit 8: 2 while pad 0 holds 0x01000000 or presses 0x02000000,
 * else 0; otherwise vb_elapsed_ctl). */
static inline void update_options_time(void) {
    if (AuxLevels & 8) {
        if ((JoyEdges[0] & 0x02000000) || (JoyLevels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = vb_elapsed_ctl;
    }
}

/* Xbox OPTIONS.OBJ hide_optmenu(menu): hides the menu's icon, burn and
 * scroll blits. */
static inline void hide_optmenu(OPTMENU *menu) {
    if (menu->icon != NULL) {
        MBTreeSetFlags(menu->icon, 2, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetHide(menu->burn, 1);
    }
    if (menu->blit != NULL) {
        MBBlitSetHide(menu->blit, 1);
    }
}

/* Xbox OPTIONS.OBJ end_audioslider(slider): removes the blits
 * start_audioslider created, in creation order. */
static inline void end_audioslider(AUDIO_SLIDER *slider) {
    void **p;

    p = &slider->win[1];
    *p = MBRemoveBlit(*p);
    p = &slider->win[2];
    *p = MBRemoveBlit(*p);
    p = &slider->win[0];
    *p = MBRemoveBlit(*p);
    p = &slider->win[4];
    *p = MBRemoveBlit(*p);
    p = &slider->win[3];
    *p = MBRemoveBlit(*p);
}

#ifdef PLATFORM_PC
/* ---- the PC's Graphics pages (graphics.ini, port/host/settings.h), in the Options/Settings menus ----
 * Same menus as the game's own (OPTMENU), so they look and work like Audio: up/down picks a line, left/right
 * (or the L/R hint) changes it, A or a click steps it on. Every change takes effect at once and is saved. */
#include "../../../port/host/settings.h"
#include "../../../port/host/coop.h"
#include "../../../port/host/net_game.h"
#include "../../../port/host/trials.h"
#include "../../../port/host/net.h"
#include "../../../port/host/spectate.h"
#include "../../../port/host/arcade.h"
#include "../../../port/host/download.h"
#include "../../../port/host/hdart.h"
int pc_menulog(void);
void host_log(const char *fmt, ...);

#define PC_GFX_OPEN 0x40     /* "Graphics" in the Options lists */
#define PC_GFX_DISPLAY 0x41
#define PC_GFX_PICTURE 0x42
#define PC_GFX_DEFAULTS 0x43
#define PC_GFX_ARCADE 0x46   /* the cabinet around the picture (port/host/arcade.h) */
#define PC_COOP_OPEN 0x44    /* "Co-op Rules" in the Options lists */
#define PC_COOP_ROW 0x70     /* + row number */
#define PC_GFX_ROW 0x50      /* + row number: a setting line */

static char pc_coop_title[16] = "Coop Rules"; /* the menu font has no hyphen */
#define PC_BIND_OPEN 0x74    /* "Controls": keys and buttons (port/sdk/pad.c) */
#define PC_UP_OPEN 0x2000    /* "Updates" (port/host/updater.h) */
#define PC_SV_OPEN 0x2100    /* "Save Files" (port/host/savefiles.h) */
static OPTMENU_ENTRY pc_title_options_entries[8] = {
    {"Controls", PC_BIND_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Graphics", PC_GFX_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {pc_coop_title, PC_COOP_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {"Save Files", PC_SV_OPEN, 0, 0, 0x0, 0, 0, 0, 0},   /* only here too: a restore starts the game again */
    {"Updates", PC_UP_OPEN, 0, 0, 0x0, 0, 0, 0, 0},   /* only here: not in the middle of a game */
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
/* the pause menus get "Change Input": the player's device is freed and another one takes over (pad.c) */
#define PC_CHANGE_INPUT 0x73
static OPTMENU_ENTRY pc_tower_menu_entries[7] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Change Input", PC_CHANGE_INPUT, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
/* ... and online the match: its players and its end (PC_SESSION_ITEM) */
static OPTMENU_ENTRY pc_tower_menu_online[8] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Online", 0x76, 0, 0, 0x0, 0, 0, 0, 0},
    {"Change Input", PC_CHANGE_INPUT, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
#define PC_SPECTATE_ITEM 0x77   /* port/host/spectate.c; "Back to Play" while they watch */
static OPTMENU_ENTRY pc_game_menu_online[6] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Online", 0x76, 0, 0, 0x0, 0, 0, 0, 0},
    {"Spectate", PC_SPECTATE_ITEM, 0, 0, 0x0, 0, 0, 0, 0},
    {"Change Input", PC_CHANGE_INPUT, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_game_menu_party[5] = {   /* several players on this PC */
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Spectate", PC_SPECTATE_ITEM, 0, 0, 0x0, 0, 0, 0, 0},
    {"Change Input", PC_CHANGE_INPUT, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_game_menu_entries[4] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Change Input", PC_CHANGE_INPUT, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
void pc_pad_change_input(int port);
static OPTMENU_ENTRY pc_tower_options_entries[6] = {
    {"Controls", PC_BIND_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Graphics", PC_GFX_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {pc_coop_title, PC_COOP_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_game_options_entries[6] = {
    {"Controls", PC_BIND_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Graphics", PC_GFX_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {pc_coop_title, PC_COOP_OPEN, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU_ENTRY pc_gfx_entries[5] = {
    {"Display", PC_GFX_DISPLAY, 0, 0, 0x0, 0, 0, 0, 0},
    {"Picture", PC_GFX_PICTURE, 0, 0, 0x0, 0, 0, 0, 0},
    {"Scene", PC_GFX_ARCADE, 0, 0, 0x0, 0, 0, 0, 0},
    {"Reset All", PC_GFX_DEFAULTS, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU pc_gfx_menu = {40, 1.2f, "Graphics", 128, -1, -1, -1, pc_gfx_entries, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optmenu_icon, 0.05f, -16, optmenu_blit, -1, 8, 480, 360, optmenu_burn, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};

/* one setting line: a list of values (vals/names) or a range (lo..hi by step), which is a bar with its percent beside it */
static void pc_help(s32 y, const char *text);   /* what the chosen line does, under the page's lines */
static void pc_on_quad(s32 x, s32 y, s32 w, s32 h, u32 rgb, s32 alpha);
static void pc_on_win_words(s32 x, s32 y, f32 scale, u32 rgb, s32 room, const char *text);
#define PACK_COLOR(c) ((((c)[0] & 0xFF) << 16) | (((c)[1] & 0xFF) << 8) | ((c)[2] & 0xFF))
/* A line whose text has a tab in it is a setting: its name, and its value in a column of its own (show_optmenu) */
typedef struct {
    const char *name;
    s32 *field;
    const s32 *vals;
    const char *const *names;
    s32 n, lo, hi, step;
} PcGfxRow;

static const s32 pc_v01[2] = {0, 1};
static const char *const pc_offon[2] = {"Off", "On"};
static const char *const pc_dmode[2] = {"Windowed", "Fullscreen"};
static const s32 pc_v012[3] = {0, 1, 2};
static const s32 pc_v0123[4] = {0, 1, 2, 3};
static const char *const pc_cursor_n[4] = {"Steel", "Gilded", "Blackened", "Painted"};
static const char *const pc_scalem[3] = {"Fit", "Pixel Perfect", "Stretch"};
static const char *const pc_upf[2] = {"Smooth", "Sharp"};
static const s32 pc_msaa[4] = {0, 2, 4, 8};
static const char *const pc_msaa_n[4] = {"Off", "2x", "4x", "8x"};
static const char *const pc_texf[3] = {"Original", "Smooth", "Smooth Mipmaps"};
static const s32 pc_aniso[5] = {1, 2, 4, 8, 16};
static const char *const pc_aniso_n[5] = {"Off", "2x", "4x", "8x", "16x"};
static const s32 pc_wsize[17][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 960}, {1600, 900}, {2560, 720},
                                    {1600, 1200}, {1920, 1080}, {1920, 1440}, {2560, 1080}, {2560, 1440}, {3840, 1080},
                                    {3440, 1440}, {3840, 1600}, {5120, 1440}, {3840, 2160}};   /* smallest to largest; as gs_sizes in the launcher */
static const s32 pc_fps[9] = {30, 60, 90, 120, 144, 165, 240, -1, 0};   /* real frames (-1 = as the screen, 0 = unlimited) */
static const char *const pc_fps_n[9] = {"30", "60", "90", "120", "144", "165", "240", "Match Monitor", "Unlimited"};
#define PC_WSIZES (s32)(sizeof pc_wsize / sizeof pc_wsize[0])
static s32 pc_wsize_idx;   /* the Window Size line edits this; -1: a size from graphics.ini not in the list */
static s32 pc_monitor_dummy;
double host_seconds(void);
static s32 pc_res_moved, pc_res_w, pc_res_h;   /* fullscreen: the resolution the line was moved to; it is tried when the line rests (pc_res_settle) */
static double pc_res_at;                       /* moved then; or, once it is on trial, tried then */
static const char *pc_res_note;                /* what became of the last one, under the lines */
static s32 pc_rscale_now;   /* the Render Scale bar moves this; the picture follows when it rests (pc_bar_settle) */

#define PC_GFX_DISPLAY_ROWS 9
#define PC_GFX_PICTURE_ROWS 10
#define PC_GFX_ARCADE_ROWS 8     /* the last one only while one of the two scenes is missing */
#define PC_GFX_ARCADE_AT (PC_GFX_DISPLAY_ROWS + PC_GFX_PICTURE_ROWS)
#define PC_GFX_FOLLOW (PC_GFX_ARCADE_AT + 1)
#define PC_GFX_LINES (PC_GFX_ARCADE_AT + 2)
#define PC_GFX_ROWS (PC_GFX_ARCADE_AT + PC_GFX_ARCADE_ROWS)
#define PC_GFX_HQ (PC_GFX_DISPLAY_ROWS + 5)
#define PC_GFX_RES 2
#define PC_GFX_RSCALE PC_GFX_DISPLAY_ROWS
#define PC_GFX_MORE (PC_GFX_ROWS - 1)
static const char *const pc_scene_n[3] = {"Off", "Arcade", "Friend's Room"};
static const char *const pc_lines_n[3] = {"Off", "In Scenes", "Always"};
static PcGfxRow pc_gfx_rows[PC_GFX_ROWS] = {
    {"Display Mode", &g_gfx.display_mode, pc_v01, pc_dmode, 2},
    {"Monitor", &pc_monitor_dummy, 0, 0, 0},     /* filled in from the monitor count */
    {"Resolution", &pc_wsize_idx, 0, 0, 0},      /* in a window: the window's size; else the monitor's resolution */
    {"Widescreen", &g_gfx.widescreen, pc_v01, pc_offon, 2},
    {"Scaling", &g_gfx.scale_mode, pc_v012, pc_scalem, 3},
    {"Frame Rate", &g_gfx.frame_rate, pc_fps, pc_fps_n, 9},
    {"VSync", &g_gfx.vsync, pc_v01, pc_offon, 2},
    {"Show FPS", &g_gfx.show_fps, pc_v01, pc_offon, 2},
    {"UI Scale", &g_gfx.ui_scale, 0, 0, 0, 50, 200, 5},
    {"Render Scale", &pc_rscale_now, 0, 0, 0, 50, 400, 5},
    {"Scaling Filter", &g_gfx.upscale_filter, pc_v01, pc_upf, 2},   /* UpscaleFilter: only used below 100% */
    {"Anti Aliasing", &g_gfx.msaa, pc_msaa, pc_msaa_n, 4},
    {"Textures", &g_gfx.tex_filter, pc_v012, pc_texf, 3},
    {"Anisotropic", &g_gfx.aniso, pc_aniso, pc_aniso_n, 5},
    {"HQ Interface", &g_gfx.sharp_text, pc_v01, pc_offon, 2},
    {"Brightness", &g_gfx.brightness, 0, 0, 0, 50, 150, 5},
    {"Contrast", &g_gfx.contrast, 0, 0, 0, 50, 150, 5},
    {"Saturation", &g_gfx.saturation, 0, 0, 0, 0, 200, 5},
    {"Gamma", &g_gfx.gamma, 0, 0, 0, 50, 200, 5},
    {"Scene", &g_gfx.arcade, pc_v012, pc_scene_n, 3},
    {"Follow Host", &g_gfx.scene_follow, pc_v01, pc_offon, 2},
    {"Scanlines", &g_gfx.arcade_lines, pc_v012, pc_lines_n, 3},
    {"Curved Screen", &g_gfx.arcade_curve, pc_v01, pc_offon, 2},
    {"Speaker Sound", &g_gfx.arcade_sound, pc_v01, pc_offon, 2},
    {"Room Sounds", &g_gfx.arcade_noise, 0, 0, 0, 0, 100, 5},
    {"Button Sounds", &g_gfx.arcade_buttons, 0, 0, 0, 0, 100, 5},
    {"Arcade", &pc_monitor_dummy, 0, 0, 0},      /* or Friend's Room: the missing one */
};
static const char *const pc_gfx_help[PC_GFX_ROWS] = {
    "Play in a window or on the whole screen",
    "Which screen the game opens on",
    "",   /* pc_res_help */
    "Fills wide and ultra-wide screens with more of the level",
    "How the original picture shape fills the screen",
    "How many pictures per second. The original ran at 30",
    "Stops the picture from tearing. Can feel slower",
    "Shows the frame rate in a corner of the picture",
    "Size of the heroes' health and gold panels",
    "Above 100 is sharper but needs a faster PC",
    "How a smaller picture is made larger",
    "Smooths jagged edges",
    "How surfaces look up close and far away",
    "Keeps floors sharp in the distance",
    "Sharp letters and pictures in the menus",
    "Makes everything lighter or darker",
    "Difference between light and dark",
    "How strong the colors are",
    "Makes dark places easier to see",
    "Play in an old arcade or at home, with everyone's hands",
    "Online, change scenes together with the host",
    "The lines of an old screen. Always: without a scene too",
    "The bulge of an old screen",
    "The game sounds as from an old cabinet or TV",
    "What you hear around you",
    "Buttons, sticks, high fives and angry fists",
    "",
};
static char pc_gfx_text[PC_GFX_ROWS][48];
static OPTMENU_ENTRY pc_gfx_display_entries[PC_GFX_DISPLAY_ROWS + 1];
static OPTMENU_ENTRY pc_gfx_picture_entries[PC_GFX_PICTURE_ROWS + 1];
static OPTMENU_ENTRY pc_gfx_arcade_entries[PC_GFX_ARCADE_ROWS + 1];
static OPTMENU pc_gfx_display = {41, 1.2f, "Display", 112, 102, -1, -1, pc_gfx_display_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.62f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static OPTMENU pc_gfx_picture = {42, 1.2f, "Picture", 112, 100, -1, -1, pc_gfx_picture_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.54f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static OPTMENU pc_gfx_arcade = {59, 1.2f, "Scene", 112, 106, -1, -1, pc_gfx_arcade_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.66f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};

/* does the menu font have this letter (some, like '+', are missing) */
s32 pc_font_has(s32 c) {   /* bindview.c too */
    MBFont *f = fonts[OPTMENU_FONT];
    s32 w = 0;
    if (f == NULL || f->cells == NULL || c >= f->count) {
        return 0;
    }
    MBBlitGetSize((MBBlit *)&f->cells[c], &w, 0);
    return w > 0;
}

static void pc_gfx_wsize_sync(void) {
    s32 i;
    pc_wsize_idx = -1;
    for (i = 0; i < PC_WSIZES; i++) {
        if (pc_wsize[i][0] == g_gfx.win_w && pc_wsize[i][1] == g_gfx.win_h) {
            pc_wsize_idx = i;
        }
    }
}

/* ---- the fullscreen resolution (settings.h, gfx_resolution_...). Moving the line sets nothing yet. When it rests a second the
 * monitor is set to it, and A or a click keeps it; otherwise the old one comes back by itself, also when the page is left ---- */
/* what the line shows: the one it was moved to, the one on trial, or the kept one. 0, 0: the monitor's own */
static void pc_res_shown(int *w, int *h) {
    if (pc_res_moved) {
        *w = pc_res_w;
        *h = pc_res_h;
    } else if (gfx_resolution_trying(w, h) <= 0) {
        *w = g_gfx.res_w;
        *h = g_gfx.res_h;
    }
}
static s32 pc_res_index(const int (**list)[2], s32 *n, s32 *own) {
    int w, h, o;
    s32 i;
    *n = gfx_resolutions(list, &o);
    *own = o;
    pc_res_shown(&w, &h);
    for (i = 0; i < *n && w != 0; i++) {
        if ((*list)[i][0] == w && (*list)[i][1] == h) {
            return i;
        }
    }
    return o;   /* also one this monitor doesn't have: the game shows its own then */
}
static void pc_res_text(char *out, s32 size) {
    const int (*list)[2];
    s32 n, own, i = pc_res_index(&list, &n, &own);
    snprintf(out, size, i == own ? "Resolution\t%d x %d Default" : "Resolution\t%d x %d", list[i][0], list[i][1]);
}
static void pc_res_step(s32 dir, s32 wrap) {
    const int (*list)[2];
    int w, h;
    s32 n, own, i;
    if (wrap && !pc_res_moved && gfx_resolution_trying(&w, &h) > 0) {
        if (host_seconds() - pc_res_at > 1.5) {   /* not a press that was meant for the picture before */
            gfx_resolution_keep();
            pc_res_note = "Kept";
            pc_res_at = host_seconds();
        }
        return;
    }
    i = pc_res_index(&list, &n, &own) + dir;
    i = i < 0 ? (wrap ? n - 1 : 0) : i >= n ? (wrap ? 0 : n - 1) : i;
    pc_res_w = i == own ? 0 : list[i][0];
    pc_res_h = i == own ? 0 : list[i][1];
    pc_res_moved = 1;
    pc_res_at = host_seconds();
    pc_res_note = NULL;
}
/* every frame */
static void pc_res_settle(void) {
    int w, h;
    double left = gfx_resolution_trying(&w, &h);
    if (optmenu_active != 41 || g_gfx.display_mode != 1) {
        pc_res_moved = 0;
        pc_res_note = NULL;
        gfx_resolution_back();
        return;
    }
    if (!pc_res_moved || host_seconds() - pc_res_at < 1.0) {
        return;
    }
    pc_res_moved = 0;
    if (left > 0 && w == pc_res_w && h == pc_res_h) {
        return;
    }
    if (pc_res_w == g_gfx.res_w && pc_res_h == g_gfx.res_h) {   /* back at the kept one */
        gfx_resolution_back();
        return;
    }
    if (!gfx_resolution_try(pc_res_w, pc_res_h)) {
        pc_res_note = "This monitor can not show that one";
    }
    pc_res_at = host_seconds();
}
static const char *pc_res_help(void) {
    static char text[80];
    int w, h;
    double left = gfx_resolution_trying(&w, &h);
    if (g_gfx.display_mode != 1) {
        return "How large the window is";
    }
    if (pc_res_moved) {
        return "Wait a moment to see it";
    }
    if (left > 0) {
        snprintf(text, sizeof text, "Select it again to keep it. The old one is back in %d", (int)left + 1);
        return text;
    }
    return pc_res_note != NULL ? pc_res_note : "What the monitor is set to while you play. Lower is faster";
}

/* Render Scale's number: the percent and what that is on this screen */
static void pc_rscale_value(s32 percent, char *out, s32 size) {
    int w, h;
    char much[8];
    snprintf(much, sizeof much, "%d%s", (int)percent, pc_font_has('%') ? "%" : "");
    if (gfx_render_size(percent, &w, &h)) {   /* it stops growing here */
        strcpy(much, "Max");
    }
    snprintf(out, size, pc_font_has('(') && pc_font_has(')') ? "%s (%d x %d)" : "%s  %d x %d", much, w, h);
}

static void pc_row_text(const PcGfxRow *r, char *out) {
    char val[24];
    s32 k, v = *r->field;
    sprintf(val, r->names == NULL && pc_font_has('%') ? "%d%%" : "%d", (int)v);
    for (k = 0; r->names != NULL && k < r->n; k++) {
        if (r->vals[k] == v) {
            sprintf(val, "%s", r->names[k]);
        }
    }
    sprintf(out, "%s\t%s", r->name, val);
}

/* ---- the bars ----
 * Each step shows at once, but Render Scale's picture, the rooms' sounds and graphics.ini only follow when the bar rests:
 * a new frame buffer and a written file for every step of a drag would stutter. */
double host_seconds(void);
static s32 pc_bar_drag;               /* the line whose bar the mouse holds, + 1 */
static s32 pc_bar_moved;              /* a bar moved and is not applied yet... */
static double pc_bar_at;              /* ... since then */

/* ---- the optional downloads (port/host/download.h): their line has "Download (83 MB)" while the files are missing ---- */
static double pc_dl_sure_at;          /* "press again" was asked for then */
static s32 pc_dl_sure(void) { return pc_dl_sure_at > 0 && host_seconds() - pc_dl_sure_at < 4.0; }
/* what this line downloads, or -1: a setting like the others */
static s32 pc_dl_of(s32 row) {
    if (row == PC_GFX_HQ) {
        return hdart_there() ? -1 : DL_ART;
    }
    if (row == PC_GFX_ARCADE_AT) {
        return arcade_there(1) || arcade_there(2) ? -1 : DL_SCENES;
    }
    return row == PC_GFX_MORE && !(arcade_there(1) && arcade_there(2)) ? DL_SCENES : -1;
}
static void pc_dl_value(s32 set, char *out, s32 size) {
    int percent;
    switch (download_state(set, &percent)) {
    case DL_IDLE:
        snprintf(out, size, pc_font_has('(') && pc_font_has(')') ? "Download (%d MB)" : "Download %d MB", download_size(set));
        return;
    case DL_QUEUED:
        snprintf(out, size, "Waiting");
        return;
    case DL_LOADING:
        if (pc_dl_sure()) {
            snprintf(out, size, "Stop?");
        } else {
            snprintf(out, size, pc_font_has('%') ? "Downloading %d%%" : "Downloading %d", percent);
        }
        return;
    case DL_RESTART:
        snprintf(out, size, "After a Restart");
        return;
    case DL_STOPPING:
        snprintf(out, size, "Stopping");
        return;
    }
    snprintf(out, size, "Installing");
}
/* A or a click on such a line: starts it; while it runs, a second one within a few seconds stops it */
static void pc_dl_press(s32 set) {
    int percent, state = download_state(set, &percent);
    AudioCursorH();
    if (state == DL_IDLE) {
        pc_dl_sure_at = 0;
        if (set == DL_SCENES && !arcade_there(g_gfx.arcade)) {   /* it doesn't jump into a scene in the middle of play */
            g_gfx.arcade = 0;
        }
        download_start(set);
    } else if (state == DL_LOADING && !pc_dl_sure()) {
        pc_dl_sure_at = host_seconds();
    } else {
        pc_dl_sure_at = 0;
        download_cancel(set);
    }
}

/* the lines' text and which ones apply now */
static void pc_gfx_labels(void) {
    static s32 built;
    static char mon_names[17][8];
    static const char *mon_ptr[17];
    static s32 mon_vals[17];
    s32 i, nmon = gfx_monitor_count();
    if (!built) {
        for (i = 0; i < PC_GFX_DISPLAY_ROWS; i++) {
            pc_gfx_display_entries[i].desc = pc_gfx_text[i];
            pc_gfx_display_entries[i].arg = PC_GFX_ROW + i;
        }
        for (i = 0; i < PC_GFX_PICTURE_ROWS; i++) {
            pc_gfx_picture_entries[i].desc = pc_gfx_text[PC_GFX_DISPLAY_ROWS + i];
            pc_gfx_picture_entries[i].arg = PC_GFX_ROW + PC_GFX_DISPLAY_ROWS + i;
        }
        for (i = 0; i < PC_GFX_ARCADE_ROWS; i++) {
            pc_gfx_arcade_entries[i].desc = pc_gfx_text[PC_GFX_ARCADE_AT + i];
            pc_gfx_arcade_entries[i].arg = PC_GFX_ROW + PC_GFX_ARCADE_AT + i;
        }
        built = 1;
    }
    if (!pc_bar_moved) {
        pc_rscale_now = g_gfx.render_scale;
    }
    if (nmon > 16) {
        nmon = 16;
    }
    for (i = 0; i <= nmon; i++) {
        mon_vals[i] = i;
        if (i == 0) {
            strcpy(mon_names[0], "Main");
        } else {
            sprintf(mon_names[i], "%d", (int)i);
        }
        mon_ptr[i] = mon_names[i];
    }
    pc_gfx_rows[1].field = &g_gfx.monitor;
    pc_gfx_rows[1].vals = mon_vals;
    pc_gfx_rows[1].names = mon_ptr;
    pc_gfx_rows[1].n = nmon + 1;
    pc_gfx_wsize_sync();
    {   /* only the scenes whose file is there; a chosen one whose file is gone is Off, as on the screen */
        static s32 vals[3];
        static const char *names[3];
        PcGfxRow *r = &pc_gfx_rows[PC_GFX_ARCADE_AT];
        for (r->n = 0, i = 0; i < 3; i++) {
            if (i == 0 || arcade_there(i)) {
                vals[r->n] = i;
                names[r->n++] = pc_scene_n[i];
            }
        }
        r->vals = vals;
        r->names = names;
        if (r->n > 1 && g_gfx.arcade && !arcade_there(g_gfx.arcade)) {
            g_gfx.arcade = 0;
        }
    }
    for (i = 0; i < PC_GFX_ROWS; i++) {
        if (i == PC_GFX_RES && g_gfx.display_mode == 1) {
            pc_res_text(pc_gfx_text[i], sizeof pc_gfx_text[i]);
        } else if (i == PC_GFX_RES) {
            sprintf(pc_gfx_text[i], "%s\t%d x %d", pc_gfx_rows[i].name, (int)g_gfx.win_w, (int)g_gfx.win_h);
        } else if (i == PC_GFX_RSCALE) {
            char value[32];
            pc_rscale_value(pc_rscale_now, value, sizeof value);
            snprintf(pc_gfx_text[i], sizeof pc_gfx_text[i], "%s\t%s", pc_gfx_rows[i].name, value);
        } else {
            pc_row_text(&pc_gfx_rows[i], pc_gfx_text[i]);
        }
        if (pc_dl_of(i) >= 0) {
            char value[24];
            pc_dl_value(pc_dl_of(i), value, sizeof value);
            snprintf(pc_gfx_text[i], sizeof pc_gfx_text[i], "%s\t%s", i == PC_GFX_MORE ? pc_scene_n[arcade_there(1) ? 2 : 1] : pc_gfx_rows[i].name, value);
        }
    }
    /* lines that do nothing with the other settings are greyed and skipped */
    pc_gfx_display_entries[1].sel = nmon > 1 ? 0 : -1;
    {   /* a monitor with only its own resolution (Linux, Mac): nothing to choose */
        const int (*list)[2];
        int own;
        pc_gfx_display_entries[PC_GFX_RES].sel = g_gfx.display_mode == 0 || gfx_resolutions(&list, &own) > 1 ? 0 : -1;
    }
    pc_gfx_display_entries[4].sel = g_gfx.widescreen ? -1 : 0;   /* Scaling: the 4:3 picture only */
    pc_gfx_picture_entries[1].sel = pc_rscale_now < 100 ? 0 : -1;   /* Scaling Filter: only when enlarging */
    pc_gfx_picture_entries[4].sel = g_gfx.tex_filter == 2 ? 0 : -1;
    for (i = PC_GFX_LINES + 1; i < PC_GFX_MORE; i++) {
        pc_gfx_arcade_entries[i - PC_GFX_ARCADE_AT].sel = g_gfx.arcade && arcade_there(g_gfx.arcade) ? 0 : -1;
    }
    pc_gfx_arcade_entries[PC_GFX_FOLLOW - PC_GFX_ARCADE_AT].sel = arcade_there(1) || arcade_there(2) ? 0 : -1;
    /* one scene is there and the other isn't: a line more. With neither, the Scene line itself has the download */
    i = pc_dl_of(PC_GFX_ARCADE_AT) < 0 && pc_dl_of(PC_GFX_MORE) >= 0;
    pc_gfx_arcade_entries[PC_GFX_ARCADE_ROWS - 1].desc = i ? pc_gfx_text[PC_GFX_MORE] : NULL;
    pc_gfx_arcade.nentries = PC_GFX_ARCADE_ROWS - 1 + i;
}

/* one step of a line; wrap: A/click go round, left/right stop at the ends */
static void pc_row_step(const PcGfxRow *r, s32 dir, s32 wrap) {
    s32 *f = r->field;
    if (r->vals == NULL) {   /* a value between two steps (from the file) goes to the next one */
        s32 v = dir > 0 ? r->lo + ((*f - r->lo) / r->step + 1) * r->step : r->lo + ((*f - r->lo + r->step - 1) / r->step - 1) * r->step;
        if (v < r->lo) {
            v = wrap ? r->hi : r->lo;
        }
        if (v > r->hi) {
            v = wrap ? r->lo : r->hi;
        }
        *f = v;
    } else {
        s32 k, at = 0;
        for (k = 0; k < r->n; k++) {
            if (r->vals[k] <= *f && r->vals[k] >= r->vals[at]) {
                at = k;
            }
        }
        for (k = 0; k < r->n; k++) {
            if (r->vals[k] == *f) {
                at = k;
            }
        }
        at += dir;
        if (at < 0) {
            at = wrap ? r->n - 1 : 0;
        }
        if (at >= r->n) {
            at = wrap ? 0 : r->n - 1;
        }
        *f = r->vals[at];
    }
}

/* a bar's new value */
static void pc_bar_put(s32 row, s32 v) {
    if (*pc_gfx_rows[row].field == v) {
        return;
    }
    pc_bar_moved = 1;
    *pc_gfx_rows[row].field = v;
    pc_bar_at = host_seconds();
    pc_gfx_labels();
}

/* every frame: a bar that rests, or whose page is closed, is applied and saved */
static void pc_bar_settle(void) {
    s32 open = optmenu_active == 41 || optmenu_active == 42 || optmenu_active == 59;
    if (!open) {
        pc_bar_drag = 0;
    }
    if (!pc_bar_moved || pc_bar_drag != 0 || (open && host_seconds() - pc_bar_at < 0.3)) {
        return;
    }
    g_gfx.render_scale = pc_rscale_now;
    pc_bar_moved = 0;
    gfx_settings_apply();
    if (pc_menulog()) {
        host_log("graphics: bars: ui %d render %d bright %d contrast %d saturation %d gamma %d room %d buttons %d\n", g_gfx.ui_scale, g_gfx.render_scale,
                 g_gfx.brightness, g_gfx.contrast, g_gfx.saturation, g_gfx.gamma, g_gfx.arcade_noise, g_gfx.arcade_buttons);
    }
}

static void pc_gfx_step(s32 row, s32 dir, s32 wrap) {
    if (pc_dl_of(row) >= 0) {
        if (wrap) {   /* not with Left and Right */
            pc_dl_press(pc_dl_of(row));
            pc_gfx_labels();
            if (pc_menulog()) {
                host_log("graphics: %s\n", pc_gfx_text[row]);
            }
        }
        return;
    }
    if (pc_gfx_rows[row].step > 0) {   /* a bar stops at its ends, also with A */
        PcGfxRow r = pc_gfx_rows[row];
        s32 v = *r.field;
        r.field = &v;
        pc_row_step(&r, dir, 0);
        pc_bar_put(row, v);
        return;
    }
    if (row == PC_GFX_RES && g_gfx.display_mode == 1) {
        pc_res_step(dir, wrap);
        AudioCursorH();
        pc_gfx_labels();
        if (pc_menulog()) {
            host_log("graphics: %s\n", pc_gfx_text[row]);
        }
        return;
    }
    if (row == PC_GFX_RES) {   /* the window size: a pair */
        s32 i = pc_wsize_idx;
        if (i < 0) {   /* not a listed size: the next listed one up or down */
            for (i = 0; i < PC_WSIZES - 1 && pc_wsize[i][0] * pc_wsize[i][1] < g_gfx.win_w * g_gfx.win_h; i++) {
            }
            if (dir < 0 && i > 0) {
                i--;
            }
        } else {
            i += dir;
        }
        if (i < 0) {
            i = wrap ? PC_WSIZES - 1 : 0;
        }
        if (i > PC_WSIZES - 1) {
            i = wrap ? 0 : PC_WSIZES - 1;
        }
        g_gfx.win_w = pc_wsize[i][0];
        g_gfx.win_h = pc_wsize[i][1];
    } else {
        pc_row_step(&pc_gfx_rows[row], dir, wrap);
    }
    if (row == PC_GFX_ARCADE_AT) {
        gfx_scene_chosen();
    }
    AudioCursorH();
    gfx_settings_apply();
    pc_gfx_labels();
    if (pc_menulog()) {
        host_log("graphics: %s\n", pc_gfx_text[row]);
    }
}

/* ---- the Co-op Rules page (coop.ini, port/host/coop.h): six switches and Friendly Fire (the original's Multiplayer Mode) ---- */
#define PC_COOP_ROWS 7
#define PC_COOP_MODE 6       /* the row with three values: what heroes' shots do to other heroes */
static const char *const pc_mpmode_n[3] = {"Off", "Shots Stun", "Shots Hurt"};
static char *pc_mpmode_about[3] = {"Attacks do nothing to other heroes", "Shots stun other heroes", "Shots and close attacks hurt other heroes"};
static const struct {
    const char *name;
    int *field;
    char *about;
} pc_coop_rows[PC_COOP_ROWS] = {
    {"Party Cameras", &g_coop.party_cameras, "Leave the group and get your own window"},
    {"Revive", &g_coop.revive, "Bring fallen heroes back, slower each time"},
    {"Shared Loot", &g_coop.shared_loot, "Gold is split evenly between all heroes"},
    {"Shared XP", &g_coop.shared_xp, "XP is split evenly, lower levels catch up"},
    {"Coop Scaling", &g_coop.veteran, "More heroes, stronger foes, more gold and XP"},
    {"Hero Collision", &g_coop.hero_collision, "Off lets heroes walk through each other"},
    {"Friendly Fire", &g_coop.multiplayer, 0},
};
static char pc_coop_text[PC_COOP_ROWS][48];
static OPTMENU_ENTRY pc_coop_entries[PC_COOP_ROWS + 1];
static OPTMENU pc_coop_menu = {43, 1.2f, pc_coop_title, 112, 102, -1, -1, pc_coop_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.62f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};


static void pc_coop_labels(void) {
    s32 i;
    for (i = 0; i < PC_COOP_ROWS; i++) {
        pc_coop_entries[i].desc = pc_coop_text[i];
        pc_coop_entries[i].arg = PC_COOP_ROW + i;
        sprintf(pc_coop_text[i], "%s\t%s", pc_coop_rows[i].name,
                i == PC_COOP_MODE ? pc_mpmode_n[g_coop.multiplayer] : *pc_coop_rows[i].field ? "On" : "Off");
    }
}

/* ---- the special scroll beside the random portal in the tower (port/host/trials.h): how many modifiers its levels get ---- */
#define PC_TRIAL_ROW 0x70
#define PC_TRIAL_SEALS 0x71
#define PC_TRIAL_TIER 0x78
static char pc_trial_text[3][48];
static OPTMENU_ENTRY pc_trial_entries[5];   /* pc_trials_menu: the modifiers once there are portals, the Seals once there are some */
static OPTMENU pc_trial_menu = {60, 1.2f, "Challenge", 112, 130, -1, -1, pc_trial_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.75f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static void pc_trial_labels(s32 pidx) {
    sprintf(pc_trial_text[0], "Modifiers\t%d", trials_wanted());
    sprintf(pc_trial_text[1], "%s\t%d", SEALS_NAME, trials_seals(pidx));
    sprintf(pc_trial_text[2], "Difficulty\t%d", trials_wanted_tier());
}
/* ---- the pause menu's "Modifiers" in a random level: each one's symbol, its name and what it does, for guests of a match too ---- */
#include "../../../port/host/trialshow.h"
#define PC_MODS_OPEN 0x79
static OPTMENU_ENTRY pc_mods_entries[2] = {
    {"Done", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
static OPTMENU pc_mods_menu = {68, 1.2f, "Modifiers", 112, 272, -1, -1, pc_mods_entries, 243, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.6f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static OPTMENU_ENTRY pc_game_menu_all[8], pc_tower_menu_all[9];
/* a pause menu's lines, with this one second while there are modifiers, and the achievements above "Change Input" */
#define PC_ACH_OPEN 0x7B0
static void pc_menu_lines(OPTMENU *menu, OPTMENU_ENTRY *into, s32 room, const OPTMENU_ENTRY *from, s32 mods) {
    s32 n = 0, i;
    memset(into, 0, room * sizeof *into);
    for (i = 0; from[i].desc != NULL && n < room - 1; i++) {
        if (from[i].arg == PC_CHANGE_INPUT && n < room - 2) {
            into[n].desc = "Achievements";
            into[n++].arg = PC_ACH_OPEN;
        }
        into[n++] = from[i];
        if (i == 0 && mods) {
            into[n].desc = "Modifiers";
            into[n++].arg = PC_MODS_OPEN;
        }
    }
    menu->entries = into;
    menu->nentries = 0;
    menu->scale = n <= 5 ? 1.0f : n == 6 ? 0.9f : n == 7 ? 0.82f : 0.74f;
}
static void pc_mods_page(OPTMENU *menu);

/* ---- the rewards (port/host/rewards.h): 61 what there is, 62 limits, 63 bonuses, 64 items without end ---- */
#include "../../../port/host/rewards.h"
#define PC_RW_LIMITS 0x72
#define PC_RW_BONUSES 0x73
#define PC_RW_ENDLESS 0x74
#define PC_RW_ROW 0x100      /* + the line on the page */
#define PC_RW_LINES 8        /* items without end on a page; Left and Right turn it */
#define PC_RW_PAGE(mode, title, y, entries, flags, scale) {mode, 1.2f, title, 112, y, -1, -1, entries, flags, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, scale, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0}
static char pc_rw_text[PC_RW_LINES][64], pc_rw_title[32];
static OPTMENU_ENTRY pc_rw_main[7], pc_rw_list[3][PC_RW_LINES + 1];
static OPTMENU pc_rw_menu = PC_RW_PAGE(61, "Rewards", 130, pc_rw_main, 243, 0.75f);
static OPTMENU pc_rw_limits = PC_RW_PAGE(62, "Limits", 122, pc_rw_list[0], 243, 0.58f);
static OPTMENU pc_rw_bonuses = PC_RW_PAGE(63, "Bonuses", 122, pc_rw_list[1], 243, 0.58f);
static OPTMENU pc_rw_endless = PC_RW_PAGE(64, pc_rw_title, 122, pc_rw_list[2], 247, 0.52f);
static s32 pc_rw_first;      /* the first item on the page */
static s32 pc_rw_line(OPTMENU_ENTRY *e, s32 n, s32 arg, const char *text) {
    memset(&e[n], 0, 2 * sizeof e[n]);
    e[n].desc = (char *)text;
    e[n].arg = arg;
    return n + 1;
}
static s32 pc_rw_reward(s32 mode, s32 line) { return mode == 64 ? pc_rw_first + line : mode == 63 ? RW_XP + line : line; }
static void pc_rw_labels(s32 mode, s32 pidx) {
    s32 n = 0, k;
    if (mode == 61) {
        n = pc_rw_line(pc_rw_main, n, PC_RW_LIMITS, "Limits");
        n = pc_rw_line(pc_rw_main, n, PC_RW_BONUSES, "Bonuses");
        n = pc_rw_line(pc_rw_main, n, PC_RW_ENDLESS, "Endless Items");
        n = pc_rw_line(pc_rw_main, n, 0x7D0 /* PC_PR_OPEN */, "Prestige");
        n = pc_rw_line(pc_rw_main, n, -1, "Done");
        pc_rw_menu.nentries = n;
        return;
    }
    snprintf(pc_rw_title, sizeof pc_rw_title, "Endless Items %d/%d", (int)(pc_rw_first / PC_RW_LINES + 1), (endless_count() + PC_RW_LINES - 1) / PC_RW_LINES);
    for (; n < PC_RW_LINES && (k = pc_rw_reward(mode, n)) < (mode == 64 ? endless_count() : mode == 63 ? REWARDS : RW_XP); n++) {
        char value[24];
        if (mode == 64) {
            snprintf(value, sizeof value, "%s", endless_has(pidx, k) ? "Yes" : "No");
        } else {
            rewards_value(pidx, k, value, sizeof value);
        }
        snprintf(pc_rw_text[n], sizeof pc_rw_text[n], "%s\t%s", mode == 64 ? endless_name(k) : rewards_name(k), value);
        pc_rw_line(pc_rw_list[mode - 62], n, PC_RW_ROW + n, pc_rw_text[n]);
    }
    (mode == 64 ? &pc_rw_endless : mode == 63 ? &pc_rw_bonuses : &pc_rw_limits)->nentries = n;
}
void pc_rewards_menu(int num) {
    if (optmenu_active != 0) {
        return;
    }
    pc_rw_labels(61, num);
    pc_rw_menu.choice = 0;
    optmenu_abortall = 0;
    start_optmenu(&pc_rw_menu, num);
}
static s32 pc_value_column(const OPTMENU *menu);
#define PC_RW_COSTS 398      /* where the prices stand */
static void pc_rw_fit(OPTMENU *page) {   /* names and numbers end before the prices */
    while (page->scale > 0.42f && pc_value_column(page) + FontStringWidth("90000", OPTMENU_FONT, page->scale) + 10 > PC_RW_COSTS) {
        page->scale -= 0.01f;
    }
}
static void pc_rw_open(OPTMENU *page, s32 pidx) {
    page->choice = 0;
    pc_rw_first = 0;
    pc_rw_labels(page->mode, pidx);
    if (page->mode != 64) {
        pc_rw_fit(page);
    }
    start_optmenu(page, pidx);
}
static void pc_pr_open(s32 pidx);
static void pc_rw_words(OPTMENU *menu, s32 pidx);   /* what stands around the lines */
static void pc_rw_options(s32 act, OPTMENU *menu, s32 pidx) {
    static const char *about[5] = {"Carry more and grow stronger", "Small gains that always work", "Items that never run out", "Start a character over for a star and more Seals", ""};
    s32 mode = optmenu_active, k, bought;
    pc_rw_words(menu, pidx);
    if (mode == 61) {
        pc_help(272, about[ClampInt(menu->choice, 0, 4)]);
        if (act == 0x7D0) {
            pc_pr_open(pidx);
        } else if (act == PC_RW_LIMITS || act == PC_RW_BONUSES || act == PC_RW_ENDLESS) {
            pc_rw_open(act == PC_RW_LIMITS ? &pc_rw_limits : act == PC_RW_BONUSES ? &pc_rw_bonuses : &pc_rw_endless, pidx);
        }
        return;
    }
    k = pc_rw_reward(mode, menu->choice);
    if (mode == 64) {
        pc_help(272, endless_about(k));
    } else {
        char text[96];
        rewards_about(pidx, k, text, sizeof text);
        pc_help(272, text);
    }
    if (mode == 64 && (act == 3 || act == 4)) {
        s32 pages = (endless_count() + PC_RW_LINES - 1) / PC_RW_LINES;
        pc_rw_first = (pc_rw_first / PC_RW_LINES + (act == 4 ? 1 : pages - 1)) % pages * PC_RW_LINES;
        AudioCursorH();
        pc_rw_labels(mode, pidx);
        if (menu->choice >= menu->nentries) {
            menu->choice = menu->nentries - 1;
        }
    } else if (act >= PC_RW_ROW && act < PC_RW_ROW + PC_RW_LINES) {
        bought = mode == 64 ? endless_buy(pidx, k) : rewards_buy(pidx, k, 1);
        if (bought > 0) {
            AudioPickup(pidx);
        } else {
            AudioBuzzer();
        }
        pc_rw_labels(mode, pidx);
    }
}
/* ---- prestige (port/host/prestige.h), in the reward shop: 73 what it takes and brings, and whether they are sure ---- */
#include "../../../port/host/prestige.h"
#include "../../../port/host/prices.h"
#define PC_PR_OPEN 0x7D0
#define PC_PR_YES 0x7D1
static OPTMENU_ENTRY pc_pr_list[3];
static OPTMENU pc_pr_page = PC_RW_PAGE(73, "Prestige", 224, pc_pr_list, 243, 0.6f);
static void pc_pr_labels(s32 pidx) {
    s32 n = 0;
    if (prestige_can(pidx) == PRESTIGE_CAN) {
        n = pc_rw_line(pc_pr_list, n, PC_PR_YES, "Yes, Start Over");
        n = pc_rw_line(pc_pr_list, n, -1, "No");
    } else {
        n = pc_rw_line(pc_pr_list, n, -1, "Done");
    }
    pc_pr_page.nentries = n;
    pc_pr_page.choice = n - 1;   /* never on Yes by itself */
}
static void pc_pr_open(s32 pidx) {
    pc_pr_labels(pidx);
    start_optmenu(&pc_pr_page, pidx);
}
static void pc_pr_options(s32 act, OPTMENU *menu, s32 pidx) {
    static const char *about[5] = {"The character you play goes back to level 1", "with its first stats. Stats bought with gold are gone.",
        "It keeps its gold, items, crystals and runes,", "and everything that was bought with Garm's Seals.", ""};
    char text[80];
    s32 i, can = prestige_can(pidx), stars = prestige_stars(pidx, players[pidx].character);
    snprintf(text, sizeof text, "Level %d, %d of %d stars", (int)players[pidx].level, (int)stars, PRESTIGE_MOST);
    pc_help(118, text);
    prestige_draw(stars, 256.0f, 142.0f, 14.0f, 0.0f);
    for (i = 0; about[i][0] != 0; i++) {
        pc_help(154 + i * 15, about[i]);
    }
    snprintf(text, sizeof text, "Each star: %d%% more Garm's Seals in the endless content. Now: %d%%", PRESTIGE_PAY, prestige_percent(pidx));
    pc_help(can == PRESTIGE_CAN ? 272 : 256, text);
    if (can != PRESTIGE_CAN) {
        pc_help(272, can == PRESTIGE_FULL ? "This character has all its stars" : can == PRESTIGE_LOW ? "Reach level 99 with this character first" : "Not possible with this character now");
    }
    if (act == PC_PR_YES) {
        if (prestige_do(pidx)) {
            AudioPickup(pidx);
        } else {
            AudioBuzzer();
        }
        pc_pr_labels(pidx);
        menu->nentries = pc_pr_page.nentries;
        menu->choice = pc_pr_page.choice;
    }
}
/* ---- the achievements (port/host/achieve.h): 71 their groups, 72 those of one ---- */
#include "../../../port/host/achieve.h"
#define PC_ACH_GROUP 0x7B8   /* + the group */
#define PC_ACH_ROW 0x7C0     /* + the line on the page */
static OPTMENU_ENTRY pc_ach_main[ACHIEVE_GROUPS + 2], pc_ach_list[PC_RW_LINES + 1];
static char pc_ach_group_text[ACHIEVE_GROUPS][32], pc_ach_text[PC_RW_LINES][64], pc_ach_title[32];
static OPTMENU pc_ach_menu = PC_RW_PAGE(71, "Achievements", 122, pc_ach_main, 243, 0.65f);
static OPTMENU pc_ach_page = PC_RW_PAGE(72, pc_ach_title, 122, pc_ach_list, 247, 0.52f);
static s32 pc_ach_group, pc_ach_first, pc_ach_all, pc_ach_of[ACHIEVEMENTS];
static void pc_ach_labels(s32 mode, s32 pidx) {
    s32 n = 0, k;
    if (mode == 71) {
        for (k = 0; k < ACHIEVE_GROUPS; k++) {
            if (!achieve_shown(pidx, k)) {
                continue;
            }
            snprintf(pc_ach_group_text[k], sizeof pc_ach_group_text[k], "%s\t%d/%d", achieve_group_name(k), achieve_count(pidx, k), achieve_group(k, NULL));
            n = pc_rw_line(pc_ach_main, n, PC_ACH_GROUP + k, pc_ach_group_text[k]);
        }
        pc_ach_menu.nentries = pc_rw_line(pc_ach_main, n, -1, "Done");
        return;
    }
    pc_ach_all = achieve_group(pc_ach_group, pc_ach_of);
    snprintf(pc_ach_title, sizeof pc_ach_title, pc_ach_all > PC_RW_LINES ? "%s %d/%d" : "%s", achieve_group_name(pc_ach_group), (int)(pc_ach_first / PC_RW_LINES + 1), (int)((pc_ach_all + PC_RW_LINES - 1) / PC_RW_LINES));
    for (; n < PC_RW_LINES && pc_ach_first + n < pc_ach_all; n++) {
        char value[24];
        k = pc_ach_of[pc_ach_first + n];
        if (achieve_has(pidx, k)) {
            snprintf(value, sizeof value, "Yes");
        } else {
            achieve_progress(pidx, k, value, sizeof value);
        }
        snprintf(pc_ach_text[n], sizeof pc_ach_text[n], "%s\t%s", achieve_name(k), value[0] != 0 ? value : "No");
        pc_rw_line(pc_ach_list, n, PC_ACH_ROW + n, pc_ach_text[n]);
    }
    pc_ach_page.nentries = n;
    pc_ach_page.scale = 0.52f;
    pc_rw_fit(&pc_ach_page);
}
static void pc_ach_words(OPTMENU *menu, s32 pidx);
static void pc_ach_options(s32 act, OPTMENU *menu, s32 pidx) {
    pc_ach_words(menu, pidx);
    if (menu->mode == 71) {
        pc_help(272, achieve_testing(pidx) ? "This hero is for testing and earns none" : "Each one brings Garm's Seals, once for a saved hero");
        if (act >= PC_ACH_GROUP && act < PC_ACH_GROUP + ACHIEVE_GROUPS) {
            pc_ach_group = act - PC_ACH_GROUP;
            pc_ach_first = 0;
            pc_ach_page.choice = 0;
            pc_ach_page.x = 134;          /* the medals stand between the pointer and the names */
            pc_ach_page.icondx = -38;
            pc_ach_labels(72, pidx);
            start_optmenu(&pc_ach_page, pidx);
        }
        return;
    }
    if ((act == 3 || act == 4) && pc_ach_all > PC_RW_LINES) {
        s32 pages = (pc_ach_all + PC_RW_LINES - 1) / PC_RW_LINES;
        pc_ach_first = (pc_ach_first / PC_RW_LINES + (act == 4 ? 1 : pages - 1)) % pages * PC_RW_LINES;
        AudioCursorH();
        pc_ach_labels(72, pidx);
        if (menu->choice >= menu->nentries) {
            menu->choice = menu->nentries - 1;
        }
    }
    pc_help(272, achieve_about(pc_ach_of[ClampInt(pc_ach_first + menu->choice, 0, pc_ach_all - 1)]));
}
/* ---- the token shop in the tower (trials.h trials_token_...): 69 what one can do, 70 the list of modifiers for it ---- */
#define PC_TK_USE 0x7A0      /* + 1 sell, + 2 buy */
static OPTMENU_ENTRY pc_tk_main[6], pc_tk_list[PC_RW_LINES + 1];
static char pc_tk_title[32], pc_tk_text[PC_RW_LINES][64];
static OPTMENU pc_tk_menu = PC_RW_PAGE(69, "Modifier Tokens", 130, pc_tk_main, 243, 0.75f);
static OPTMENU pc_tk_page = PC_RW_PAGE(70, pc_tk_title, 122, pc_tk_list, 247, 0.52f);
static s32 pc_tk_kind, pc_tk_first, pc_tk_all, pc_tk_mod[TRIALS], pc_tk_why_at;
static const char *pc_tk_why;   /* why it was refused, until another line is chosen */
static void pc_tk_labels(s32 pidx) {
    static const char *const title[3] = {"Use Tokens", "Sell Tokens", "Buy Tokens"};
    s32 i, n = 0;
    for (i = pc_tk_all = 0; i < TRIALS; i++) {
        if (pc_tk_kind == 2 ? trials_token_price(i) > 0 : trials_tokens(pidx, i) > 0) {
            pc_tk_mod[pc_tk_all++] = i;
        }
    }
    if (pc_tk_first >= pc_tk_all) {
        pc_tk_first = pc_tk_all > 0 ? (pc_tk_all - 1) / PC_RW_LINES * PC_RW_LINES : 0;
    }
    snprintf(pc_tk_title, sizeof pc_tk_title, pc_tk_all > PC_RW_LINES ? "%s %d/%d" : "%s", title[pc_tk_kind], (int)(pc_tk_first / PC_RW_LINES + 1), (int)((pc_tk_all + PC_RW_LINES - 1) / PC_RW_LINES));
    for (; n < PC_RW_LINES && pc_tk_first + n < pc_tk_all; n++) {
        i = pc_tk_mod[pc_tk_first + n];
        snprintf(pc_tk_text[n], sizeof pc_tk_text[n], "%s\t%d", trials_mod_name(i), trials_tokens(pidx, i));
        pc_rw_line(pc_tk_list, n, PC_RW_ROW + n, pc_tk_text[n]);
    }
    if (n == 0) {
        n = pc_rw_line(pc_tk_list, n, -1, "You have none yet");
    }
    pc_tk_page.nentries = n;
    if (pc_tk_page.choice >= n) {
        pc_tk_page.choice = n - 1;
    }
}
void pc_tokens_menu(int num) {
    s32 n = 0;
    if (optmenu_active != 0) {
        return;
    }
    n = pc_rw_line(pc_tk_main, n, PC_TK_USE, "Use Tokens");
    n = pc_rw_line(pc_tk_main, n, PC_TK_USE + 1, "Sell Tokens");
    n = pc_rw_line(pc_tk_main, n, PC_TK_USE + 2, "Buy Tokens");
    n = pc_rw_line(pc_tk_main, n, -1, "Done");
    pc_tk_menu.nentries = n;
    pc_tk_menu.choice = 0;
    optmenu_abortall = 0;
    start_optmenu(&pc_tk_menu, num);
}
static void pc_tk_words(OPTMENU *menu, s32 pidx);
static void pc_tk_options(s32 act, OPTMENU *menu, s32 pidx) {
    static const char *about[4][2] = {
        {"Choose what the next random level brings", "Each token is used up when you go through the portal"},
        {"Every token is worth the same in blank ones", ""},
        {"Buy the modifiers you want with blank tokens", ""},
        {"Complete random levels to earn a token", "of each modifier that came by chance"},
    };
    s32 i, ok;
    pc_tk_words(menu, pidx);
    if (menu->mode == 69) {
        if (trials_campaign() || menu->choice == 1 || menu->choice == 2) {
            pc_help(262, about[menu->choice & 3][0]);
            pc_help(280, about[menu->choice & 3][1]);
        } else {
            pc_help(272, "Tokens are for after the game is finished");
        }
        if (act >= PC_TK_USE && act <= PC_TK_USE + 2) {
            pc_tk_kind = act - PC_TK_USE;
            pc_tk_first = 0;
            pc_tk_why = NULL;
            pc_tk_page.choice = 0;
            pc_tk_labels(pidx);
            start_optmenu(&pc_tk_page, pidx);
        }
        return;
    }
    if (pc_tk_all == 0) {
        pc_help(272, trials_campaign() ? "Complete random levels to earn some" : "Tokens are for after the game is finished");
        return;
    }
    i = pc_tk_mod[ClampInt(pc_tk_first + menu->choice, 0, pc_tk_all - 1)];
    if (pc_tk_why != NULL && pc_tk_why_at != i) {
        pc_tk_why = NULL;
    }
    pc_help(272, pc_tk_why != NULL ? pc_tk_why : trials_mod_about(i));
    if ((act == 3 || act == 4) && pc_tk_all > PC_RW_LINES) {
        s32 pages = (pc_tk_all + PC_RW_LINES - 1) / PC_RW_LINES;
        pc_tk_first = (pc_tk_first / PC_RW_LINES + (act == 4 ? 1 : pages - 1)) % pages * PC_RW_LINES;
        AudioCursorH();
        pc_tk_labels(pidx);
    } else if (act >= PC_RW_ROW && act < PC_RW_ROW + PC_RW_LINES) {
        if (pc_tk_kind == 0) {
            pc_tk_why = trials_token_use(pidx, i);
            pc_tk_why_at = i;
            ok = pc_tk_why == NULL;
        } else {
            ok = pc_tk_kind == 1 ? trials_token_sell(pidx, i) : trials_token_buy(pidx, i);
            if (!ok) {
                pc_tk_why = pc_tk_kind == 2 ? "You need more blank tokens" : "It can't be sold right now";
                pc_tk_why_at = i;
            }
        }
        if (ok) {
            AudioPickup(pidx);
        } else {
            AudioBuzzer();
        }
        pc_tk_labels(pidx);
    }
}
void pc_trials_menu(int num) {
    s32 n = 0;
    if (optmenu_active != 0) {
        return;
    }
    if (trials_campaign()) {
        n = pc_rw_line(pc_trial_entries, n, PC_TRIAL_ROW, pc_trial_text[0]);
    }
    n = pc_rw_line(pc_trial_entries, n, PC_TRIAL_TIER, pc_trial_text[2]);
    if (trials_earned(num)) {
        n = pc_rw_line(pc_trial_entries, n, PC_TRIAL_SEALS, pc_trial_text[1]);
    }
    n = pc_rw_line(pc_trial_entries, n, -1, "Done");
    pc_trial_menu.nentries = n;
    pc_trial_menu.choice = 0;
    pc_trial_labels(num);
    optmenu_abortall = 0;
    start_optmenu(&pc_trial_menu, num);
}
static void pc_trial_options(s32 act, OPTMENU *menu, s32 pidx) {
    static const char *about[6][2] = {
        {"The random portal takes you to a level you have opened", "Each level gets this many random modifiers"},
        {"All levels and both portals. Each step adds enemy", "health 30%, damage 20% and 20% more gold or Seals"},
        {"Random levels and the boss rush pay them", "The harder, the more they pay"},
        {"", ""},
        {"Each step adds enemy health 30%,", "damage 20% and 20% more gold"},   /* the game isn't finished: no word of the portals */
        {"Achievements pay them", "Spend them in the tower"},
    };
    s32 n = trials_wanted(), tier = trials_wanted_tier();
    s32 line = menu->entries[ClampInt(menu->choice, 0, menu->nentries - 1)].arg, k;
    k = line == PC_TRIAL_ROW ? 0 : line == PC_TRIAL_TIER ? 1 : line == PC_TRIAL_SEALS ? 2 : 3;
    if (!trials_campaign() && (k == 1 || k == 2)) {
        k += 3;
    }
    pc_help(262, about[k][0]);
    pc_help(280, about[k][1]);
    if (act == PC_TRIAL_TIER) {
        tier = tier % trials_tiers() + 1;
    } else if ((act == 3 || act == 4) && line == PC_TRIAL_TIER) {
        tier = ClampInt(tier + (act == 4 ? 1 : -1), 1, trials_tiers());
    }
    if (act == PC_TRIAL_ROW) {
        n = n % TRIALS_MOST + 1;
    } else if ((act == 3 || act == 4) && line == PC_TRIAL_ROW) {
        n = ClampInt(n + (act == 4 ? 1 : -1), 1, TRIALS_MOST);
    }
    if (n != trials_wanted() || tier != trials_wanted_tier()) {
        trials_want(n, tier);
        AudioCursorH();
        pc_trial_labels(pidx);
    }
}

/* the page's part of DoOptions: act is a row (A or a click), or 3/4 for left/right on the chosen row */
static void pc_coop_options(s32 act, OPTMENU *menu) {
    s32 row = menu->choice;
    s32 value;
    if (row >= 0 && row < PC_COOP_ROWS) {
        pc_help(278, net_guest() && pc_coop_rows[row].field != &g_coop.party_cameras
                         ? "Only the host of the match can change this"
                         : row == PC_COOP_MODE ? pc_mpmode_about[g_coop.multiplayer] : pc_coop_rows[row].about);
    }
    if (act >= PC_COOP_ROW && act < PC_COOP_ROW + PC_COOP_ROWS) {
        row = act - PC_COOP_ROW;
        value = row == PC_COOP_MODE ? (g_coop.multiplayer + 1) % 3 : !*pc_coop_rows[row].field;
    } else if ((act == 3 || act == 4) && row >= 0 && row < PC_COOP_ROWS) {
        value = row == PC_COOP_MODE ? ClampInt(g_coop.multiplayer + (act == 4 ? 1 : -1), 0, 2) : act == 4;
    } else {
        return;
    }
    if (net_guest() && pc_coop_rows[row].field != &g_coop.party_cameras) {
        return;   /* online the host's rules count */
    }
    if (value != *pc_coop_rows[row].field) {
        *pc_coop_rows[row].field = value;
        AudioCursorH();
        coop_settings_save();
        pc_coop_labels();
        if (pc_menulog()) {
            host_log("co-op rules: %s\n", pc_coop_text[row]);
        }
    }
}

/* ---- the PC's game.ini (port/host/settings.h): Audio and Compass live in GamePrefs, Rumble, Auto Aim and
   Auto Attack beside each hero's save (pc_hero_setting, port/sdk/pad.c); the control style is always Default ---- */
static s32 pc_prefs_ready;
static s32 pc_audio_drag;             /* the volume bar the mouse holds: its entry's arg, or 0 */
int net_remote(int num);
int net_first_slot(void);
int net_extra_seat(int num);
double host_seconds(void);
void OSSetSoundMode(u32 mode);

/* game.ini's values over p; what it does not have stays */
void pc_prefs_apply(PREFS *p) {
    game_settings_load();
    if (game_setting_known(&g_game.music)) p->music_volume = g_game.music;
    if (game_setting_known(&g_game.sfx)) p->sfx_volume = g_game.sfx;
    if (game_setting_known(&g_game.stereo)) p->mono_stereo = g_game.stereo;
    p->difficulty = 1;   /* always the original's Medium: the scroll in the tower has 1 to 10 (trials.h) */
    if (game_setting_known(&g_game.compass)) p->compass = g_game.compass;
    OSSetSoundMode(p->mono_stereo == 1 ? 1 : 0);
    pc_prefs_ready = 1;
}

/* port/host/items_pc.h: the hero's own choice for the device they play with, and the items kept in their boxes */
int pc_hero_pad(int num);
int pc_pad_bind_device(int port);
int pc_items_style_on(int num, int pad) {
    return pc_hero_setting(pc_hero_who(num), pad ? HS_ITEMS_PAD : HS_ITEMS_KB);
}
int pc_items_style(int num) { return pc_items_style_on(num, pc_pad_bind_device(pc_hero_pad(num)) != 0); }
const int *pc_items_slots(int num) { return pc_hero_slots(pc_hero_who(num)); }
/* controls.c ReadControls, every frame: the settings take effect, and changes are written */
void pc_prefs_frame(void) {
    static double saved_at;
    s32 i;
    if (!pc_prefs_ready) {
        return;
    }
    GamePrefs.multiplayer = g_coop.multiplayer;
    for (i = 0; i < MAX_PLAYERS; i++) {
        PlayerControl[i].scheme = 0;
        if (!net_remote(i)) {
            s32 who = pc_hero_who(i);
            PlayerControl[i].rumble = pc_hero_setting(who, HS_RUMBLE);
            PlayerControl[i].autoaim = pc_hero_setting(who, HS_AUTO_AIM);
            PlayerControl[i].autoattack = pc_hero_setting(who, HS_AUTO_ATTACK);
        }
    }
    g_game.music = GamePrefs.music_volume;
    g_game.sfx = GamePrefs.sfx_volume;
    g_game.stereo = GamePrefs.mono_stereo;
    g_game.compass = GamePrefs.compass;
    if (!pc_audio_drag && host_seconds() - saved_at > 0.5) {
        saved_at = host_seconds();
        game_settings_save();
    }
}

/* ---- Game Options (mode 54), from the title and the pause menus ---- */
#define PC_GO_ROW 0xC0
#if defined(__linux__) || defined(__APPLE__)
#define PC_GO_ROWS 6
#else
#define PC_GO_ROWS 7                  /* Crash Reports (port/host/report.h): only on Windows so far */
#endif
static s32 pc_go_own[2];   /* Auto Aim and Auto Attack: the hero's own */
static PcGfxRow pc_go_rows[PC_GO_ROWS] = {
    {"Compass", &GamePrefs.compass, pc_v01, pc_offon, 2},
    {"Auto Aim", &pc_go_own[0], pc_v01, pc_offon, 2},
    {"Auto Attack", &pc_go_own[1], pc_v01, pc_offon, 2},
    {"Shop Descriptions", &g_game.shop_help, pc_v01, pc_offon, 2},
    {"Active Items", &g_game.active_items, pc_v01, pc_offon, 2},
    {"Streamer Mode", &g_game.streamer, pc_v01, pc_offon, 2},
#if PC_GO_ROWS > 6
    {"Crash Reports", &g_game.reports, pc_v01, pc_offon, 2},
#endif
};
static const char *const pc_go_help[PC_GO_ROWS] = {
    "Shows the way in the levels",
    "Shots turn toward the nearest enemy",
    "Your hero attacks an enemy they walk into",
    "The shop says what the chosen item does",
    "Shows the items in use above each hero",
    "Hides the invite code, passwords and addresses",
#if PC_GO_ROWS > 6
    "After a crash: shows a report and asks to send it",
#endif
};
static char pc_go_text[PC_GO_ROWS][48];
static OPTMENU_ENTRY pc_go_entries[PC_GO_ROWS + 1];
static OPTMENU pc_go_menu = {54, 1.2f, "Game Options", 112, 104, -1, -1, pc_go_entries, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.63f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};

static void pc_go_labels(s32 pidx) {
    s32 i;
    pc_go_own[0] = pc_hero_setting(pc_hero_who(pidx), HS_AUTO_AIM);
    pc_go_own[1] = pc_hero_setting(pc_hero_who(pidx), HS_AUTO_ATTACK);
    for (i = 0; i < PC_GO_ROWS; i++) {
        pc_go_entries[i].desc = pc_go_text[i];
        pc_go_entries[i].arg = PC_GO_ROW + i;
        pc_row_text(&pc_go_rows[i], pc_go_text[i]);
    }
}

static void pc_go_options(s32 act, OPTMENU *menu, s32 pidx) {
    s32 row = menu->choice, dir = 1, wrap = 0;
    pc_go_labels(pidx);
    if (row >= 0 && row < PC_GO_ROWS) {
        pc_help(284, pc_go_help[row]);
    }
    if (act >= PC_GO_ROW && act < PC_GO_ROW + PC_GO_ROWS) {
        row = act - PC_GO_ROW;
        wrap = 1;
    } else if (act == 3 || act == 4) {
        dir = act == 3 ? -1 : 1;
    } else {
        return;
    }
    if (row < 0 || row >= PC_GO_ROWS || pc_go_entries[row].sel < 0) {
        return;
    }
    pc_row_step(&pc_go_rows[row], dir, wrap);
    if (row == 1 || row == 2) {
        pc_hero_setting_put(pc_hero_who(pidx), row == 1 ? HS_AUTO_AIM : HS_AUTO_ATTACK, pc_go_own[row - 1]);
    }
    AudioCursorH();
    pc_go_labels(pidx);
    if (pc_menulog()) {
        host_log("game options: %s\n", pc_go_text[row]);
    }
}

/* ---- the Online pages (port/host/online.h): modes 46 Online, 47 Host a Match, 48 Matches, 49 Join by Code, 52 Password,
   50 the lobby, 51 "Online" in the pause menus, 53 one of the players there, and 65 Choose a Profile ---- */
#include "code/game/memcard.h"
#include "../../../port/host/online.h"
#include "../../../port/host/badges.h"
#include "../../../port/host/menu_pc.h"
#include "../../../port/host/chat.h"
#include "game_version.h"       /* made by build_pc.py from port/version.txt */
#define PC_ONLINE_ITEM 0x75      /* title menu */
#define PC_SESSION_ITEM 0x76     /* pause menus */
#define PC_ON_HOST 0x90
#define PC_ON_BROWSE 0x91
#define PC_ON_JOIN 0x92
#define PC_ON_NAME 0x93
#define PC_ON_MATCH 0x94
#define PC_ON_PASS 0x95
#define PC_ON_MAX 0x96
#define PC_ON_LISTED 0x97
#define PC_ON_WAIT 0x98
#define PC_ON_NOW 0x99
#define PC_ON_ADDRESS 0x9A
#define PC_ON_GO 0x9B
#define PC_ON_SHOW 0x9C
#define PC_ON_LOCKED 0x9D
#define PC_ON_SORT 0x9E
#define PC_ON_FIND 0x9F
#define PC_ON_MORE 0xA0
#define PC_ON_REFRESH 0xA1
#define PC_ON_LEAVE 0xA2
#define PC_ON_START 0xA3
#define PC_ON_DOOR 0xA4
#define PC_ON_RETRY 0xA5
#define PC_ON_QUICK 0xA6
#define PC_ON_COPY 0xA7
#define PC_ON_MUTE 0xAC
#define PC_ON_REMOVE 0xAD
#define PC_ON_READY 0xAE
#define PC_ON_MUTE_ALL 0xAF
#define PC_ON_RULES 0xB8
#define PC_ON_PLAYER 0xD0        /* + slot */
#define PC_ON_ROW 0xB0           /* + row of the list */
#define PC_ON_PROF_NEW 0xE0
#define PC_ON_PROF_KEPT 0xE1     /* a new profile that has no save yet */
#define PC_ON_PROF_PREV 0xE2
#define PC_ON_PROF_NEXT 0xE3
#define PC_ON_PROF 0x1000        /* + hero file */
#define PC_PROF_ROWS 6
#define PC_PROF_MODE 65
#define PC_LIST_ROWS 5
#define PC_ON_LINES 16

int host_frame_number(void);
double host_seconds(void);
void controls_net_slot(int num, int on);
void pc_pad_move_port(int from, int to);

/* the open page's lines, made anew every frame */
static char pc_on_text[PC_ON_LINES][72];
static OPTMENU_ENTRY pc_on_entries[PC_ON_LINES + 1];
static s32 pc_on_n;
static char pc_on_title[32];
#define PC_ON_PAGE(mode, title, y, scale) \
    {mode, 1.0f, title, 112, y, -1, -1, pc_on_entries, 243, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, scale, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0}
static OPTMENU pc_on_main = PC_ON_PAGE(46, "Online", 130, 0.8f);
static OPTMENU pc_on_host = PC_ON_PAGE(47, "Host a Match", 112, 0.7f);
static OPTMENU pc_on_browse = PC_ON_PAGE(48, "Matches", 102, 0.44f);
static OPTMENU pc_on_join = PC_ON_PAGE(49, "Join by Code", 140, 0.7f);
static OPTMENU pc_on_lobby = PC_ON_PAGE(50, pc_on_title, 118, 0.54f);
static OPTMENU pc_on_session = PC_ON_PAGE(51, pc_on_title, 118, 0.54f);
static OPTMENU pc_on_pass = PC_ON_PAGE(52, "Password", 140, 0.7f);
static OPTMENU pc_on_player = PC_ON_PAGE(53, pc_on_title, 140, 0.7f);
static OPTMENU pc_up_main = PC_ON_PAGE(66, "Updates", 118, 0.62f);   /* its longest name leaves room for "Off" on the scroll */
static OPTMENU pc_up_news = PC_ON_PAGE(67, "What's New", 246, 0.6f);
static OPTMENU pc_sv_main = PC_ON_PAGE(74, "Save Files", 104, 0.56f);
static OPTMENU pc_sv_one = PC_ON_PAGE(75, "Restore", 104, 0.56f);
static OPTMENU pc_on_prof = PC_ON_PAGE(PC_PROF_MODE, "Choose a Profile", 108, 0.6f);

static char pc_on_typed_pass[13];     /* for the match being joined */
static s32 pc_on_who;
static char pc_on_code[8];            /* the match chosen in the list */
static char pc_on_find[13];           /* the list's filters */
static s32 pc_on_show, pc_on_locked, pc_on_sort, pc_on_page;
static s32 pc_on_sure;                /* "press again" was asked for this line's arg... */
static double pc_on_sure_at;          /* ... then */

/* ---- typing into a line: keys, or a controller (up/down change the last letter, right adds one, left takes one away) ---- */
static struct {
    char *text;                       /* NULL: nothing is being typed */
    s32 size;
    char undo[44];
    s32 line;                         /* its line on the page */
    s32 from, len;                    /* the first letter shown, and how long the text was then */
} pc_edit;
static const char pc_edit_letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .:,!?'#&()+-";

static void pc_edit_open(char *text, s32 size) {
    pc_edit.text = text;
    pc_edit.size = size;
    pc_edit.from = pc_edit.len = 0;
    strcpy(pc_edit.undo, text);
    pc_text_begin();
    AudioCursorSelect();
}

static const char *pc_edit_cursor(void) {
    return pc_font_has('_') ? "_" : ".";
}

/* The first letter shown of the text being typed, so that its end and the cursor are always in `room`. A letter that gets
   narrower moves nothing (a controller turns through them): only taking one away brings earlier letters back. */
static s32 pc_edit_from(const char *text, f32 scale, s32 room) {
    s32 n = strlen(text);
    if (n < pc_edit.len) {
        pc_edit.from = 0;
    }
    pc_edit.len = n;
    while (pc_edit.from < n && FontStringWidth((char *)text + pc_edit.from, OPTMENU_FONT, scale) > room) {
        pc_edit.from++;
    }
    return pc_edit.from < n ? pc_edit.from : n;
}

static void pc_edit_step(OPTMENU *menu) {
    char *t = pc_edit.text;
    s32 n = strlen(t), c, d = 0;
    u32 held = menu->pidx >= 0 ? PlayerControl[menu->pidx].edges : JoyAnyEdge;
    const char *at;
    pc_menu_owns_mouse();
    pc_menu_click_accepts(pc_mouse_hand());   /* a click anywhere ends it, as Enter does */
    pc_text_begin();
    while ((c = pc_text_char()) != 0) {
        if (c == 22) {                /* Ctrl+V */
            char clip[44];
            s32 k;
            online_paste(clip, sizeof clip);
            for (k = 0; clip[k] != 0 && n < pc_edit.size - 1; k++) {
                if (strchr(pc_edit_letters, clip[k] >= 'a' && clip[k] <= 'z' ? clip[k] - 32 : clip[k]) != NULL) {
                    t[n++] = clip[k];
                    t[n] = 0;
                }
            }
        } else if (c == 8) {
            if (n > 0) {
                t[--n] = 0;
            }
        } else if (c >= 32 && c < 127 && n < pc_edit.size - 1) {
            at = strchr(pc_edit_letters, c >= 'a' && c <= 'z' ? c - 32 : c);
            if (at != NULL) {
                t[n++] = (char)c;
                t[n] = 0;
            }
        }
    }
    if (held & 0x40000030) {
        d = 1;
    } else if (held & 0x800000C0) {
        d = -1;
    }
    if (d != 0) {
        s32 len = sizeof pc_edit_letters - 1;
        if (n == 0) {
            t[n++] = 'A';
            t[n] = 0;
        } else {
            at = strchr(pc_edit_letters, t[n - 1] >= 'a' && t[n - 1] <= 'z' ? t[n - 1] - 32 : t[n - 1]);
            t[n - 1] = pc_edit_letters[((at != NULL ? at - pc_edit_letters : 0) + d + len) % len];
        }
        AudioCursorV();
    }
    if ((held & 0x2000000C) && n < pc_edit.size - 1) {
        t[n++] = 'A';
        t[n] = 0;
        AudioCursorV();
    }
    if ((held & 0x10000003) && n > 0) {
        t[--n] = 0;
        AudioCursorV();
    }
    if (held & 0x08000000) {
        strcpy(t, pc_edit.undo);
        pc_edit.text = NULL;
        AudioMenuExit();
    } else if ((held & 0x02040000) || pc_mouse()->lclick) {
        while (n > 0 && t[n - 1] == ' ') {
            t[--n] = 0;
        }
        while (t[0] == ' ') {
            memmove(t, t + 1, strlen(t));
        }
        pc_edit.text = NULL;
        menu->choice++;               /* on to the next line */
        AudioCursorSelect();
    }
    if (pc_edit.text == NULL) {
        if (g_online.match[0] == 0) {
            strcpy(g_online.match, "Gauntlet Party");
        }
        online_settings_save();
        online_new_password();
    }
}

/* ---- the lines ---- */
static s32 pc_on_was[PC_ON_LINES], pc_on_was_n;   /* what the lines were a frame ago */
static OPTMENU *pc_on_last;
static void pc_on_begin(void) {
    for (pc_on_was_n = 0; pc_on_was_n < pc_on_n; pc_on_was_n++) {
        pc_on_was[pc_on_was_n] = pc_on_entries[pc_on_was_n].arg;
    }
    pc_on_n = 0;
}

static OPTMENU_ENTRY *pc_on_line(s32 arg, const char *fmt, ...) {
    OPTMENU_ENTRY *e = &pc_on_entries[pc_on_n];
    va_list ap;
    char *p;
    if (pc_on_n >= PC_ON_LINES) {
        return e;
    }
    va_start(ap, fmt);
    vsnprintf(pc_on_text[pc_on_n], sizeof pc_on_text[0], fmt, ap);
    va_end(ap);
    for (p = pc_on_text[pc_on_n]; *p != 0; p++) {   /* what the menu font does not have */
        if (*p != ' ' && *p != '\t' && *p != '+' && !pc_font_has((u8)*p)) {   /* (mb_font.c draws the + from another font) */
            *p = ' ';
        }
    }
    e->desc = pc_on_text[pc_on_n];
    e->arg = arg;
    e->sel = 0;
    e->dy = 0;
    e->color = 0;
    pc_on_n++;
    return e;
}

static void pc_on_value(s32 arg, const char *name, const char *value) {
    pc_on_line(arg, "%s\t%s", name, value);
}

/* a line that is typed into; secret: a password or the way to a match, which Streamer Mode keeps off the screen */
static void pc_on_field(s32 arg, const char *name, char *text, const char *empty, s32 secret) {
    char v[48];
    secret = secret && g_game.streamer;
    if (pc_edit.text == text) {
        snprintf(v, sizeof v, "%s", text);   /* show_optmenu scrolls it and draws the cursor */
        if (secret) {
            memset(v, pc_font_has('*') ? '*' : '.', strlen(v));
        }
        pc_edit.line = pc_on_n;
    } else if (text[0] == 0) {
        strcpy(v, empty);
    } else {
        strcpy(v, secret ? "Hidden" : text);
    }
    pc_on_value(arg, name, v);
}

static void pc_on_end(OPTMENU *menu) {
    if (menu == &pc_on_lobby || menu == &pc_on_session) {   /* five or more players: smaller lines, above the buttons */
        menu->scale = pc_on_n > 9 ? 0.54f * 9.0f / pc_on_n : 0.54f;
        if (pc_on_last == menu && menu->choice >= 0 && menu->choice < pc_on_was_n) {   /* players came or went: stay on the same line */
            s32 i;
            for (i = 0; i < pc_on_n; i++) {
                if (pc_on_entries[i].arg == pc_on_was[menu->choice] && pc_on_entries[i].sel >= 0) {
                    menu->choice = i;
                    break;
                }
            }
        }
    }
    pc_on_last = pc_on_n > 1 ? menu : NULL;
    pc_on_entries[pc_on_n].desc = NULL;
    menu->nentries = pc_on_n;
    if (menu->choice >= pc_on_n) {
        menu->choice = pc_on_n - 1;
    }
    while (menu->choice < pc_on_n - 1 && pc_on_entries[menu->choice].sel < 0) {
        menu->choice++;
    }
    if (pc_menulog()) {               /* test runs: the page's lines when they change, > is the chosen one */
        static char was[900];
        char now[900];
        s32 i, n = 0;
        for (i = 0; i < pc_on_n && n < (s32)sizeof now - 80; i++) {
            n += sprintf(now + n, "%s%s | ", i == menu->choice ? ">" : "", pc_on_text[i]);
        }
        now[n] = 0;
        if (strcmp(now, was) != 0) {
            strcpy(was, now);
            host_log("page %d: %s\n", (int)optmenu_active, now);
        }
    }
}

/* other words on the page, in the title's look; x below 0: centred there */
static void pc_on_words(s32 x, s32 y, f32 scale, const char *text) {
    char t[100];
    s32 i;
    MBTextMsg *obj;
    snprintf(t, sizeof t, "%s", text);
    for (i = 0; t[i] != 0; i++) {
        if (t[i] == 1 && t[i + 1] != 0) {   /* a button's picture (prompts.h) */
            i++;
        } else if (t[i] != ' ' && !pc_font_has((u8)t[i])) {
            t[i] = ' ';
        }
    }
    obj = DrawTextScaled(x, y, OPTMENU_FONT, PackColor(optmenu_rgb_text), pc_fit_scale(t, OPTMENU_FONT, scale, 400), t);   /* no wider than the scroll */
    if (obj != NULL) {
        obj->seq = (s16)MBOX_FindTexture("FONT32_PARCH", 0);
    }
}
#define PC_ON_MIDDLE (-(-1 + 480 / 2 + 8))
static void pc_help(s32 y, const char *text) {
    pc_on_words(PC_ON_MIDDLE, y, 0.42f, text);
}

static void pc_mods_words(s32 x, s32 y, f32 scale, s32 room, const char *text) {
    pc_on_words(x, y, pc_fit_scale(text, OPTMENU_FONT, scale, room), text);
}
static void pc_mods_page(OPTMENU *menu) {
    char text[64];
    TrialMods mods = trials_mods();
    f32 seen = (f32)ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES) / OPTMENU_FINISH_FRAMES;   /* comes in with the text */
    s32 i, n = 0, y = 100, step;
    for (i = 0; i < TRIALS; i++) {
        n += (s32)(mods >> i & 1);
    }
    step = n > 5 ? 150 / n : 30;
    for (i = 0; i < TRIALS; i++) {
        if (mods >> i & 1) {
            trialshow_mod(i, 100.0f, y + 12.0f, step - 4.0f, seen);
            pc_mods_words(120, y, 0.5f, 340, trials_mod_name(i));
            pc_mods_words(120, y + 14, 0.38f, 340, trials_mod_about(i));
            y += step;
        }
    }
    if (n > 0) {
        snprintf(text, sizeof text, "Difficulty %d, up to %d %s", trials_tier(), trials_most_pay(), SEALS_NAME);
        pc_mods_words(PC_ON_MIDDLE, 254, 0.42f, 400, text);
    }
}

/* ---- the dark window the match list, the players and the waiting room's chat stand in ---- */
#define PC_WIN_X 100
#define PC_WIN_W 370
#define PC_WIN_MIDDLE (-(PC_WIN_X + PC_WIN_W / 2))
#define PC_PAGE_RIGHT 466    /* the scroll's lines end here */
#define PC_VALUE_INK 0x1438D0   /* a setting's value, in blue ink beside its name */
#define PC_WIN_TEXT 0xF0E2BE          /* light parchment */
#define PC_WIN_HEAD 0xD9A441          /* gold */
#define PC_WIN_DIM 0x9A8B70           /* what can not be joined */
#define PC_WIN_WARN 0xF08A4B          /* locked, full */
#define PC_WIN_GOOD 0x8CDC6E          /* ready */

/* a flat rectangle behind the page's text; alpha 0x80 is solid */
static s32 pc_value_column(const OPTMENU *menu);
static void pc_on_quad(s32 x, s32 y, s32 w, s32 h, u32 rgb, s32 alpha) {
    MBBlitLetter *q = MBNewTempQuad();
    MBBlitSetPos((MBBlit *)q, x, y, 1.0f);
    MBBlitSetSize((MBBlit *)q, w, h);
    q->argb[0] = (u32)alpha << 24 | rgb;   /* MBBlitSetColor halves it, for textures */
    q->tex_idx = PC_QUAD_UNDER_TEXT;
}

static void pc_on_window_at(OPTMENU *menu, s32 x, s32 y, s32 w, s32 h) {
    s32 in = ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES);   /* comes in with the text */
    s32 a = 0x80 * in / OPTMENU_FINISH_FRAMES;
    pc_on_quad(x, y, w, h, 0x0C0703, a * 13 / 16);
    pc_on_quad(x, y, w, 1, 0x9A7030, a);
    pc_on_quad(x, y + h - 1, w, 1, 0x9A7030, a);
    pc_on_quad(x, y + 1, 1, h - 2, 0x9A7030, a);
    pc_on_quad(x + w - 1, y + 1, 1, h - 2, 0x9A7030, a);
}
/* the token shop: the blank tokens in that corner, and what a line costs, brings, or whether it is chosen */
static void pc_tk_words(OPTMENU *menu, s32 pidx) {
    char text[48];
    s32 i, k, values = pc_value_column(menu), high = FontHeight(OPTMENU_FONT, menu->scale);
    snprintf(text, sizeof text, "Blank tokens: %d", trials_blank_tokens(pidx));
    pc_on_words(pidx > 1 ? 58 : 458 - FontStringWidth(text, OPTMENU_FONT, 0.5f), menu->blity + OPTMENU_MARGIN_PLAYER + 3, 0.5f, text);
    if (menu->mode == 69 || pc_tk_all == 0) {
        return;
    }
    pc_on_words(menu->x, menu->y - 16, 0.42f, "Modifier");
    pc_on_words(values, menu->y - 16, 0.42f, "Owned");
    pc_on_words(PC_RW_COSTS, menu->y - 16, 0.42f, pc_tk_kind == 0 ? "Next" : pc_tk_kind == 1 ? "Worth" : "Cost");
    for (i = 0; i < menu->nentries && pc_tk_first + i < pc_tk_all; i++) {
        k = pc_tk_mod[pc_tk_first + i];
        if (pc_tk_kind == 0) {
            snprintf(text, sizeof text, "%s", trials_token_ready(pidx, k) ? "Yes" : "No");
        } else {
            snprintf(text, sizeof text, "%d", pc_tk_kind == 1 ? trials_token_worth() : trials_token_price(k));
        }
        DrawTextScaled(PC_RW_COSTS, menu->y + i * high, OPTMENU_FONT, i == menu->choice ? PackColor(menu->rgb_hi) : PC_VALUE_INK, menu->scale, text);
    }
}
/* the rewards: the profile's Seals in the corner across from "Player 1", names over the columns, and what each line costs */
static void pc_rw_words(OPTMENU *menu, s32 pidx) {
    char text[48];
    s32 i, k, price, values = pc_value_column(menu), costs = PC_RW_COSTS, high = FontHeight(OPTMENU_FONT, menu->scale);
    snprintf(text, sizeof text, "%s: %d", SEALS_NAME, trials_seals(pidx));
    pc_on_words(pidx > 1 ? 58 : 458 - FontStringWidth(text, OPTMENU_FONT, 0.5f), menu->blity + OPTMENU_MARGIN_PLAYER + 3, 0.5f, text);
    if (menu->mode == 61) {
        return;
    }
    pc_on_words(menu->x, menu->y - 16, 0.42f, menu->mode == 64 ? "Item" : "Reward");
    pc_on_words(values, menu->y - 16, 0.42f, menu->mode == 64 ? "Owned" : menu->mode == 63 ? "Now" : pc_rw_reward(62, menu->choice) == RW_HEALTH ? "Extra" : "Limit");
    pc_on_words(costs, menu->y - 16, 0.42f, "Cost");
    for (i = 0; i < menu->nentries; i++) {
        k = pc_rw_reward(menu->mode, i);
        price = menu->mode != 64 ? rewards_price(pidx, k) : endless_has(pidx, k) ? 0 : endless_price(k);
        if (price < 0 || (menu->mode == 64 && price == 0)) {   /* no more of it: a longer word, made to fit */
            f32 scale = menu->scale;
            while (scale > 0.3f && FontStringWidth("Sold Out", OPTMENU_FONT, scale) > 62) {
                scale -= 0.02f;
            }
            DrawTextScaled(costs, menu->y + i * high + (high - FontHeight(OPTMENU_FONT, scale)) / 2, OPTMENU_FONT, i == menu->choice ? PackColor(menu->rgb_hi) : PC_VALUE_INK, scale, "Sold Out");
            continue;
        }
        if (price == 0) {
            continue;
        }
        snprintf(text, sizeof text, "%d", (int)price);
        DrawTextScaled(costs, menu->y + i * high, OPTMENU_FONT, i == menu->choice ? PackColor(menu->rgb_hi) : PC_VALUE_INK, menu->scale, text);
    }
}
/* the achievements: how many of all, and for each line its medal (pale until it is earned) and its Seals */
static void pc_ach_words(OPTMENU *menu, s32 pidx) {
    char text[48];
    s32 i, k, high = FontHeight(OPTMENU_FONT, menu->scale);
    snprintf(text, sizeof text, "%d of %d", achieve_count(pidx, -1), ACHIEVEMENTS - (achieve_shown(pidx, AG_ENDLESS) ? 0 : achieve_group(AG_ENDLESS, NULL)));
    pc_on_words(pidx > 1 ? 58 : 458 - FontStringWidth(text, OPTMENU_FONT, 0.5f), menu->blity + OPTMENU_MARGIN_PLAYER + 3, 0.5f, text);
    if (menu->mode == 71) {
        return;
    }
    pc_on_words(PC_RW_COSTS, menu->y - 16, 0.42f, "Seals");
    for (i = 0; i < menu->nentries && pc_ach_first + i < pc_ach_all; i++) {
        k = pc_ach_of[pc_ach_first + i];
        snprintf(text, sizeof text, "%d", achieve_seals(k));
        DrawTextScaled(PC_RW_COSTS, menu->y + i * high, OPTMENU_FONT, i == menu->choice ? PackColor(menu->rgb_hi) : PC_VALUE_INK, menu->scale, text);
        achieve_picture(k, menu->x - 13, menu->y + i * high + high * 0.5f, high < 18 ? high : 18, achieve_has(pidx, k) ? 1.0f : 0.35f);
    }
}
static void pc_on_window(OPTMENU *menu, s32 y, s32 h) {
    pc_on_window_at(menu, PC_WIN_X, y, PC_WIN_W, h);
}

/* words in the window: plain letters in a light colour, made smaller when they are wider than `room` */
static void pc_on_win_words(s32 x, s32 y, f32 scale, u32 rgb, s32 room, const char *text) {
    char t[100];
    s32 i;
    snprintf(t, sizeof t, "%s", text);
    for (i = 0; t[i] != 0; i++) {
        if (t[i] != ' ' && !pc_font_has((u8)t[i])) {
            t[i] = ' ';
        }
    }
    while (scale > 0.26f && FontStringWidth(t, OPTMENU_FONT, scale) > room) {
        scale -= 0.02f;
    }
    DrawTextScaled(x, y, OPTMENU_FONT, rgb, scale, t);
}

/* ---- Controls (mode 45): "Bind Controls" opens the bind screen (mode 56, port/host/bindview.c); the other lines are the settings for
   the keyboard and mouse or for a controller. All of it belongs to the hero (settings.h HS_..., pad.c): from the pause menus it is this
   hero's own, kept with their save; on the title it is the hero player 1 used last, or the first one to come ---- */
#include "../../../port/host/bindview.h"
#define PC_BIND_SCREEN 0x7F
#define PC_BIND_SHOW 0x7E
#define PC_BIND_AIM 0x7D
#define PC_BIND_ITEMS 0x7C
#define PC_BIND_SLOTS 0x7B
#define PC_BIND_POINTER 0x7A
#define PC_BIND_RUMBLE 0x79
#define PC_BIND_LAYOUT 0x78
void pc_pad_bind_prepare(int who);
int pc_pad_bind_device(int port);
int pc_pad_layout(int who);
void pc_pad_grid_help(int who, int port, char *out, int n);
void pc_pad_set_layout(int who, int layout);
void pc_hero_binds_changed(s32 pidx);
static OPTMENU_ENTRY pc_bind_entries[8];
static OPTMENU pc_bind_menu = {45, 0.9f, "Controls", 112, 112, -1, -1, pc_bind_entries, 247, 308, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.64f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static s32 pc_bind_kind;   /* 1: the lines are the controller's */

/* the settings of a device: the gauntlet pointer's finish for the mouse, rumble for a controller */
static s32 pc_bind_own[3];   /* what the lines below show */
static PcGfxRow pc_bind_pointer = {"Mouse Pointer", &pc_bind_own[0], pc_v0123, pc_cursor_n, 4};
static PcGfxRow pc_bind_rumble = {"Rumble", &pc_bind_own[1], pc_v01, pc_offon, 2};
static char pc_bind_pointer_text[48], pc_bind_rumble_text[48];
/* how the player picks special items with this device (port/host/itembar.c) */
static const s32 pc_items_v[2] = {1, 2};
static const char *const pc_items_n[2] = {"Bar", "Grid"};
static PcGfxRow pc_bind_items = {"Special Items", &pc_bind_own[2], pc_items_v, pc_items_n, 2};
static char pc_bind_items_text[48];

/* whose controls the page changes */
static s32 pc_bind_who(s32 pidx) {
    return pc_hero_who(pidx);
}

static OPTMENU_ENTRY *pc_bind_line(s32 *k, s32 arg, char *desc) {
    OPTMENU_ENTRY *e = &pc_bind_entries[(*k)++];
    e->arg = arg;
    e->desc = desc;
    e->sel = 0;
    e->dy = 0;
    return e;
}

static void pc_bind_labels(s32 pidx) {
    s32 k = 0, who = pc_bind_who(pidx), layout = pc_pad_layout(who);
    pc_bind_own[0] = pc_hero_setting(who, HS_POINTER);
    pc_bind_own[1] = pc_hero_setting(who, HS_RUMBLE);
    pc_bind_own[2] = pc_hero_setting(who, pc_bind_kind ? HS_ITEMS_PAD : HS_ITEMS_KB);
    pc_bind_line(&k, PC_BIND_SCREEN, "Bind Controls")->dy = 10;
    pc_bind_line(&k, PC_BIND_SHOW, pc_bind_kind ? "Settings For\tController" : "Settings For\tKeyboard and Mouse");
    if (pc_bind_kind) {
        pc_bind_line(&k, PC_BIND_LAYOUT, layout == 0 ? "Button Layout\tOriginal" : layout == 1 ? "Button Layout\tThumbs on Sticks" : "Button Layout\tYour Own");
    }
    if (pc_bind_kind) {
        pc_row_text(&pc_bind_rumble, pc_bind_rumble_text);
        pc_bind_line(&k, PC_BIND_RUMBLE, pc_bind_rumble_text);
    } else {
        pc_bind_line(&k, PC_BIND_AIM, pc_hero_setting(who, HS_CURSOR_AIM) ? "Cursor Aim\tOn" : "Cursor Aim\tOff");
        pc_row_text(&pc_bind_pointer, pc_bind_pointer_text);
        pc_bind_line(&k, PC_BIND_POINTER, pc_bind_pointer_text);
    }
    pc_row_text(&pc_bind_items, pc_bind_items_text);
    pc_bind_line(&k, PC_BIND_ITEMS, pc_bind_items_text);
    pc_bind_line(&k, PC_BIND_SLOTS, *pc_bind_items.field == 1 ? "Bar Slots" : "Grid Slots");
    pc_bind_entries[k].desc = 0;
    pc_bind_menu.nentries = k;
}

static void pc_bind_open(s32 pidx) {
    pc_bind_menu.choice = 0;
    pc_bind_kind = pc_pad_bind_device(pidx < 0 ? 0 : pidx) == 1;
    pc_pad_bind_prepare(pc_bind_who(pidx));
    pc_bind_labels(pidx);
}

/* ---- the bind screen (mode 56). It draws and steers itself: its menu has three empty lines out of sight, and where
   the choice goes from the middle one is the way the player pressed ---- */
static OPTMENU_ENTRY pc_view_entries[4] = {{" ", 1}, {" ", 2}, {" ", 3}, {0}};
#define PC_VIEW_PAGE(mode) {mode, 1.0f, 0, 256, 2000, -1, -1, pc_view_entries, 0xC00, 2000, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.5f, 0, 0.05f, -16, 0, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0}
static OPTMENU pc_view_menu = PC_VIEW_PAGE(56);

static void pc_view_open(s32 pidx) {
    pc_pad_bind_prepare(pc_bind_who(pidx));
    bind_view_open(pidx, pc_bind_who(pidx));
    pc_view_menu.choice = 1;
    start_optmenu(&pc_view_menu, pidx);
}

static void pc_view_options(s32 act, OPTMENU *menu, s32 pidx) {
    s32 key = act == -1 ? BINDVIEW_LEAVE : act == 3 ? BINDVIEW_LEFT : act == 4 ? BINDVIEW_RIGHT : BINDVIEW_NONE;
    if (menu->choice != 1) {
        key = menu->choice == 0 ? BINDVIEW_UP : BINDVIEW_DOWN;
        menu->choice = 1;
    } else if (act == 2 && !pc_mouse()->lclick) {   /* the middle line's arg */
        key = BINDVIEW_SELECT;
    }
    act = bind_view_frame(key, (f32)ClampInt(menu->timer, 0, 12) / 12);
    if (bind_view_changed() && pc_bind_who(pidx) >= 0) {
        pc_hero_binds_changed(pc_bind_who(pidx));
    }
    if (act == BINDVIEW_BACK) {
        AudioMenuExit();
        start_optmenu(0, pidx);
        if (optmenu_active == 45) {
            pc_bind_labels(pidx);
        }
    }
}

/* ---- Bar Slots or Grid Slots (mode 55), from Controls: which item is kept in which box of the bar and the grid. Left and Right change the
   item, and selecting two lines one after the other swaps them. The same boxes count for both devices ---- */
#include "../../../port/host/items_pc.h"
#define PC_SLOT_ROW 0xD0     /* + box */
#define PC_SLOT_RESET 0xDC
#define PC_SLOT_CX 402       /* the picture of the grid, or of the part of the bar around the chosen slot */
#define PC_SLOT_CY 182
#define PC_SLOT_SIZE 23
static char pc_slot_text[ITEM_BOXES][64];
static OPTMENU_ENTRY pc_slot_entries[ITEM_BOXES + 2];
static OPTMENU pc_slot_menu = {55, 0.9f, "Item Slots", 112, 94, -1, -1, pc_slot_entries, 247, 308, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.44f, optmenu_icon, 0.05f, -16, optplain_blit, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
static s32 pc_slot_held = -1;   /* the line that was selected first */
static s32 pc_slot_bar, pc_slot_mid;   /* opened with Bar chosen; the slot in the middle of its picture */

static const int *pc_slot_list(s32 pidx) {
    return pc_hero_slots(pc_bind_who(pidx));
}

static void pc_slot_labels(s32 pidx) {
    static const char *const where[ITEM_BOXES] = {"Up", "Right", "Down", "Left", "Up Right", "Down Right", "Down Left", "Up Left", "Far Up", "Far Right", "Far Down", "Far Left"};
    const int *slot = pc_slot_list(pidx);
    s32 i;
    for (i = 0; i < ITEM_BOXES; i++) {
        const char *name = item_id_name(slot[i]);
        const char *item = i == pc_slot_held ? "Swap with" : name != NULL ? name : "Any Item";
        if (pc_slot_bar) {   /* in a row: a number says it all */
            snprintf(pc_slot_text[i], sizeof pc_slot_text[i], "Slot %d\t%s", (int)i + 1, item);
        } else {
            snprintf(pc_slot_text[i], sizeof pc_slot_text[i], "%d  %s\t%s", (int)i + 1, where[i], item);
        }
        pc_slot_entries[i].desc = pc_slot_text[i];
        pc_slot_entries[i].arg = PC_SLOT_ROW + i;
    }
    pc_slot_entries[i].desc = "Reset Slots";
    pc_slot_entries[i].arg = PC_SLOT_RESET;
    pc_slot_entries[i + 1].desc = 0;
    pc_slot_menu.nentries = i + 1;
}

static void pc_slot_open(s32 pidx, s32 bar) {
    pc_slot_bar = bar;
    pc_slot_mid = 0;
    pc_slot_menu.title = bar ? "Bar Slots" : "Grid Slots";
    pc_slot_held = -1;
    pc_slot_menu.choice = 0;
    pc_slot_labels(pidx);
    start_optmenu(&pc_slot_menu, pidx);
}

/* the next item by name that no other box keeps; before the first and after the last: any */
static void pc_slot_step(int *slot, s32 box, s32 by) {
    const unsigned char *ids;
    s32 n = item_ids(&ids), at = 0, k, i;
    for (k = 0; k < n; k++) {
        if (ids[k] == slot[box]) {
            at = k + 1;
        }
    }
    do {
        at = (at + by + n + 1) % (n + 1);
        for (i = 0; at != 0 && i < ITEM_BOXES && (i == box || slot[i] != ids[at - 1]); i++) {
        }
    } while (at != 0 && i < ITEM_BOXES);
    slot[box] = at != 0 ? ids[at - 1] : 0;
}

static void pc_slot_options(s32 act, OPTMENU *menu, s32 pidx) {
    const PcMouse *m = pc_mouse();
    int slot[ITEM_BOXES];
    s32 box = menu->choice, hit, i, step = act == 3 ? -1 : act == 4 ? 1 : 0, sel = act >= PC_SLOT_ROW && act < PC_SLOT_ROW + ITEM_BOXES;
    memcpy(slot, pc_slot_list(pidx), sizeof slot);
    hit = !m->inside ? -1 : pc_slot_bar ? pc_items_preview_bar_at(pc_slot_mid, m->x, m->y, PC_SLOT_CX, PC_SLOT_CY, PC_SLOT_SIZE)
                          : pc_items_preview_at(m->x, m->y, PC_SLOT_CX, PC_SLOT_CY, PC_SLOT_SIZE);
    if (hit >= 0 && ((m->moved && !pc_slot_bar) || m->lclick)) {   /* the picture's boxes are the lines too; the bar turns, so only for a click */
        menu->choice = box = hit;
        sel = m->lclick;
    } else if (sel && m->lclick && pc_slot_held < 0 && m->x >= pc_value_column(menu)) {   /* a click on the item: the next one */
        sel = 0;
        step = 1;
    }
    if (box >= 0 && box < ITEM_BOXES && step != 0) {
        pc_slot_held = -1;
        pc_slot_step(slot, box, step);
        AudioCursorH();
    } else if (box >= 0 && box < ITEM_BOXES && sel) {
        if (pc_slot_held < 0) {
            pc_slot_held = box;
        } else {
            i = slot[box];
            slot[box] = slot[pc_slot_held];
            slot[pc_slot_held] = i;
            pc_slot_held = -1;
        }
        AudioCursorSelect();
    } else if (act == PC_SLOT_RESET) {
        for (i = 0; i < ITEM_BOXES; i++) {
            slot[i] = 0;
        }
        pc_slot_held = -1;
        AudioCursorSelect();
    }
    if (memcmp(slot, pc_slot_list(pidx), sizeof slot) != 0) {
        pc_hero_slots_put(pc_bind_who(pidx), slot);
    }
    pc_slot_labels(pidx);
    if ((step != 0 || sel || act == PC_SLOT_RESET) && pc_menulog()) {
        char line[80];
        s32 at = 0;
        for (i = 0; i < ITEM_BOXES; i++) {
            at += snprintf(line + at, sizeof line - at, " %d", slot[i]);
        }
        host_log("item slots: %d held %d:%s\n", (int)box + 1, (int)pc_slot_held + 1, line);
    }
    if (pc_slot_bar) {
        if (box >= 0 && box < ITEM_BOXES) {
            pc_slot_mid = box;
        }
        pc_items_preview_bar(slot, pc_slot_mid, box >= 0 && box < ITEM_BOXES, PC_SLOT_CX, PC_SLOT_CY, PC_SLOT_SIZE, (f32)ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES) / OPTMENU_FINISH_FRAMES);
    } else {
        pc_items_preview(slot, box < ITEM_BOXES ? box : -1, PC_SLOT_CX, PC_SLOT_CY, PC_SLOT_SIZE, (f32)ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES) / OPTMENU_FINISH_FRAMES);
    }
    pc_help(286, pc_slot_held >= 0 ? "Select another slot to swap the two" : box >= ITEM_BOXES ? "Every slot takes any item again"
                 : slot[box] ? "Kept for this item, also while you have none. Select it to move it" : "Left and Right choose an item to keep here");
}

/* the page's part of DoOptions */
static void pc_bind_options(s32 act, OPTMENU *menu, s32 pidx) {
    s32 who = pc_bind_who(pidx), on = menu->choice >= 0 && menu->choice < menu->nentries ? menu->entries[menu->choice].arg : 0;
    s32 step = act == 3 ? -1 : act == 4 || act == on ? 1 : 0;
    const PcGfxRow *r = on == PC_BIND_POINTER ? &pc_bind_pointer : on == PC_BIND_RUMBLE ? &pc_bind_rumble : on == PC_BIND_ITEMS ? &pc_bind_items : NULL;
    const char *help = "";
    char grid[100];
    if (on == PC_BIND_SCREEN && act == on) {
        pc_view_open(pidx);
        return;
    } else if (on == PC_BIND_SLOTS && act == on) {
        pc_slot_open(pidx, *pc_bind_items.field == 1);
        return;
    } else if (on == PC_BIND_SHOW && step != 0) {
        pc_bind_kind = !pc_bind_kind;
        AudioCursorH();
        if (pc_menulog()) {
            host_log("controls: %s\n", pc_bind_kind ? "controller" : "keyboard and mouse");
        }
    } else if (on == PC_BIND_LAYOUT && step != 0) {
        pc_pad_set_layout(who, pc_pad_layout(who) == 0);
        if (who >= 0) {
            pc_hero_binds_changed(who);
        }
        AudioCursorH();
    } else if (on == PC_BIND_AIM && (act == on || (step != 0 && pc_hero_setting(who, HS_CURSOR_AIM) != (act == 4)))) {
        pc_hero_setting_put(who, HS_CURSOR_AIM, !pc_hero_setting(who, HS_CURSOR_AIM));
        AudioCursorH();
    } else if (r != NULL && step != 0) {
        pc_row_step(r, step, act == on);
        pc_hero_setting_put(who, on == PC_BIND_POINTER ? HS_POINTER : on == PC_BIND_RUMBLE ? HS_RUMBLE : pc_bind_kind ? HS_ITEMS_PAD : HS_ITEMS_KB, *r->field);
        AudioCursorH();
        if (pc_menulog()) {
            host_log("controls: %s %d\n", r->name, (int)*r->field);
        }
    }
    switch (on) {
    case PC_BIND_SCREEN:
        help = who < 0 ? "Change what every button does" : "Change this hero's buttons";
        break;
    case PC_BIND_SHOW:
        help = who < 0 ? "All of this is kept for the first hero you make" : who == WHO_PLAYER1 ? "All of this is kept with player 1's last hero" : "All of this is kept with this hero, on any device";
        break;
    case PC_BIND_LAYOUT:
        help = pc_pad_layout(who) == 1 ? "Attack and block without leaving the sticks" : pc_pad_layout(who) == 0 ? "The buttons the game came with"
             : "Changing this replaces your own buttons";
        break;
    case PC_BIND_AIM:
        help = pc_hero_setting(who, HS_CURSOR_AIM) ? "The hero faces and attacks toward the mouse pointer" : "Attacks go where the hero is walking";
        break;
    case PC_BIND_POINTER:
        help = "The look of the mouse pointer";
        break;
    case PC_BIND_RUMBLE:
        help = "Your controller shakes when you are hit";
        break;
    case PC_BIND_ITEMS:
        if (pc_bind_kind && *pc_bind_items.field != 1) {
            pc_pad_grid_help(who, pidx, grid, sizeof grid);
        }
        help = *pc_bind_items.field == 1 ? "Previous and Next Item turn a row of slots above your panel"
             : pc_bind_kind ? grid : "Previous and Next Item go through a grid of slots";
        break;
    case PC_BIND_SLOTS:
        help = "Choose which item goes in which slot";
        break;
    }
    pc_bind_labels(pidx);
    pc_help(286, help);
}

/* what the chosen line of an Online page does, or how to type while something is typed */
int pc_pad_bind_device(int port);
static void pc_on_help(OPTMENU *menu, s32 y) {
    static const struct { s32 arg; const char *text; } about[] = {
        {PC_ON_QUICK, "Join the best open match right away"},
        {PC_ON_HOST, "Start your own match for friends or anyone"},
        {PC_ON_BROWSE, "See all open matches and pick one"},
        {PC_ON_JOIN, "Type the code a friend sent you"},
        {PC_ON_NAME, "Its name is the one other players see. Select it to change"},
        {PC_ON_PROF_NEW, "Type a name. You pick the hero when the match starts"},
        {PC_ON_PROF_KEPT, "New. You pick the hero when the match starts"},
        {PC_ON_MATCH, "What others see in the list of matches"},
        {PC_ON_PASS, "Only players who know it can join"},
        {PC_ON_MAX, "Everybody counts, also who plays beside you"},
        {PC_ON_RULES, "Shared gold, reviving and more"},
        {PC_ON_WAIT, "Gather there first. New players stay out once you start"},
        {PC_ON_NOW, "You start alone and others join while you play"},
    };
    s32 i, on = menu->choice >= 0 && menu->choice < pc_on_n ? pc_on_entries[menu->choice].arg : 0;
    if (pc_edit.text != NULL) {
        const char *prompt_text(int family, unsigned id);
        int prompt_family(int player);
        char say[100];
        if (pc_pad_bind_device(menu->pidx) == 1) {
            s32 f = prompt_family(menu->pidx + 1);   /* 1, 2, 4 and 8: the D-pad's bits (gamepad.h) */
            sprintf(say, "%s %s change the letter. %s adds, %s erases", prompt_text(f, 1), prompt_text(f, 2), prompt_text(f, 8), prompt_text(f, 4));
        } else {
            sprintf(say, "Type it, then press %s. %s undoes it", prompt_text(4, pc_mouse_hand() ? 1 : 13), prompt_text(4, 27));   /* a click or Enter, Esc */
        }
        pc_help(y, say);
        return;
    }
    if (on == PC_ON_LISTED) {
        pc_help(y, g_online.listed ? "Your match is in the list for anyone to see" : "Players need the code you give them");
    }
    for (i = 0; i < (s32)(sizeof about / sizeof about[0]); i++) {
        if (about[i].arg == on && optmenu_active != 49 && optmenu_active != 52) {
            pc_help(y, about[i].text);
        }
    }
}

/* a line that asks "press again": 1 when it was */
static s32 pc_on_confirm(s32 arg) {
    if (pc_on_sure == arg && host_seconds() - pc_on_sure_at < 4.0) {
        pc_on_sure = 0;
        return 1;
    }
    pc_on_sure = arg;
    pc_on_sure_at = host_seconds();
    AudioCursorH();
    return 0;
}
static s32 pc_on_asked(s32 arg) {
    return pc_on_sure == arg && host_seconds() - pc_on_sure_at < 4.0;
}

/* on the title this PC's player holds the slot the host gave them, else the first */
static void pc_on_slot(OPTMENU *menu) {
    s32 want = net_guest() ? net_slot() : 0, i, from = menu->pidx;
    if (game_mode != 0x8009 || from < 0 || from == want || want < 0) {
        return;
    }
    controls_net_slot(from, 0);
    controls_net_slot(want, 1);
    pc_pad_move_port(from, want);
    for (i = 0; i <= options_level; i++) {
        if (options_stack[i] != NULL) {
            options_stack[i]->pidx = want;
        }
    }
    host_log("online: this PC plays as player %d\n", want + 1);
}

static void pc_on_open(OPTMENU *menu, s32 pidx) {
    menu->choice = 0;
    pc_on_sure = 0;
    pc_on_begin();
    pc_on_line(PC_ON_LEAVE, " ");
    pc_on_end(menu);
    start_optmenu(menu, pidx);
}

/* from any page to the lobby, right above the Online page */
static void pc_on_to_lobby(s32 pidx) {
    while (options_level > 1) {
        end_optmenu(-1, 1);
    }
    pc_on_open(&pc_on_lobby, pidx);
}

/* the menus close and the game starts, as with Start */
static void pc_on_play(void) {
    while (options_level >= 0) {
        end_optmenu(-1, 1);
    }
    titlemenu_startgame = 1;
}

/* ---- the profiles: the saved heroes. The one chosen here gives the online name, and is loaded when the match starts ---- */
s32 pc_dir_count(void);              /* memcard.c */
SavedFileInfo *pc_dir_entry(s32 i);
s32 pc_dir_about(s32 i, s32 *cls, s32 *level);
const char *pc_class_name(s32 c);    /* select.c */
void pc_room_players(int me, int room);   /* controls.c */
void pc_room_leave(int p);
int pc_pad_keyboard_player(void);
/* a few seconds of news on the Online pages, where net_note's lines are not shown */
static char pc_on_news[80];
static double pc_on_news_until;
void pc_on_tell(const char *text) {   /* pad.c too */
    snprintf(pc_on_news, sizeof pc_on_news, "%s", text);
    pc_on_news_until = host_seconds() + 6.0;
    host_log("online page: %s\n", text);
}
static const char *pc_on_told(void) { return host_seconds() < pc_on_news_until ? pc_on_news : NULL; }

static s32 pc_prof_need = 1;         /* none was chosen since the program started: Online asks first */
static s32 pc_prof_page, pc_prof_pages;
static s32 pc_prof_n;
static struct { s32 file, ok; char name[12], about[32]; } pc_prof[PC_PROF_ROWS];
static char pc_prof_new[7];
static s32 pc_prof_naming;
static s32 pc_prof_at = -1;         /* the line the page opens on, set once its lines are there */

static void pc_prof_text(char *out, const char *name) {   /* 8 letters at most, _ is a space */
    s32 i;
    for (i = 0; i < 8 && name[i] != 0; i++) {
        out[i] = name[i] == '_' ? ' ' : name[i];
    }
    out[i] = 0;
}
/* the page's heroes, read once and not on every frame */
static void pc_prof_read(void) {
    s32 i, k = 0, n = pc_dir_count(), cls, level;
    pc_prof_n = 0;
    for (i = 0; i < n; i++) {
        if (pc_dir_entry(i)->level < 0) {
            continue;
        }
        if (k / PC_PROF_ROWS == pc_prof_page) {
            pc_prof[pc_prof_n].file = i;
            pc_prof_text(pc_prof[pc_prof_n].name, pc_dir_entry(i)->name);
            pc_prof[pc_prof_n].ok = pc_dir_about(i, &cls, &level);
            if (pc_prof[pc_prof_n].ok) {
                char *c = pc_prof[pc_prof_n].about;
                snprintf(c, sizeof pc_prof[0].about, "%s, Level %d", pc_class_name(cls), (int)level);
                for (c++; *c != 0 && *c != ','; c++) {   /* the class names are in capitals */
                    if (*c >= 'A' && *c <= 'Z') {
                        *c += 32;
                    }
                }
            } else {
                strcpy(pc_prof[pc_prof_n].about, "Damaged");
            }
            pc_prof_n++;
        }
        k++;
    }
    pc_prof_pages = (k + PC_PROF_ROWS - 1) / PC_PROF_ROWS;
}
/* the first line is the one that makes a profile, then the one without a save, "Previous" and the heroes */
static s32 pc_prof_first(void) {
    return 1 + (g_online.profile == PROFILE_NEW) + (pc_prof_page > 0);
}
static void pc_prof_open(s32 pidx) {
    s32 i, k = 0, have = online_profile(), at = -1;
    pc_prof_page = 0;
    pc_prof_naming = 0;
    for (i = 0; have && g_online.profile >= 0 && i < pc_dir_count(); i++) {
        if (i == g_online.profile) {
            at = k % PC_PROF_ROWS;
            pc_prof_page = k / PC_PROF_ROWS;
        }
        k += pc_dir_entry(i)->level >= 0;
    }
    pc_prof_read();
    pc_on_open(&pc_on_prof, pidx);
    pc_prof_at = at >= 0 ? pc_prof_first() + at : have || pc_prof_n > 0 ? 1 : 0;
}
static void pc_prof_take(s32 file, const char *name, s32 pidx) {
    online_profile_set(file, name);
    pc_prof_need = 0;
    start_optmenu(0, pidx);
}
/* the name was typed: letters, digits and spaces, as the game's own name page has them */
static void pc_prof_named(s32 pidx) {
    s32 i, n = 0, count = pc_dir_count();
    char name[8];
    for (i = 0; pc_prof_new[i] != 0; i++) {
        char c = pc_prof_new[i];
        c = c >= 'a' && c <= 'z' ? c - 32 : c == ' ' ? '_' : c;
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
            name[n++] = c;
        }
    }
    name[n] = 0;
    if (n == 0) {
        return;                       /* Esc, or nothing typed */
    }
    for (i = 0; i < count; i++) {
        if (pc_dir_entry(i)->level >= 0 && strncmp(pc_dir_entry(i)->name, name, 8) == 0) {
            AudioBuzzer();
            pc_prof_new[0] = 0;
            pc_on_tell("You already have a profile with this name");
            return;
        }
    }
    pc_prof_take(PROFILE_NEW, name, pidx);
}
static void pc_on_prof_page(s32 act, OPTMENU *menu, s32 pidx) {
    s32 i;
    char name[12];
    if (pc_prof_naming && pc_edit.text == NULL) {
        pc_prof_naming = 0;
        menu->choice = 0;
        pc_prof_named(pidx);
        if (optmenu_active != PC_PROF_MODE) {
            return;
        }
    } else if (act == PC_ON_PROF_NEW) {
        pc_prof_new[0] = 0;
        pc_prof_naming = 1;
        pc_edit_open(pc_prof_new, sizeof pc_prof_new);
    } else if (act == PC_ON_PROF_KEPT) {
        strcpy(name, g_online.player);
        pc_prof_take(PROFILE_NEW, name, pidx);
        return;
    } else if (act == PC_ON_PROF_PREV || act == PC_ON_PROF_NEXT) {
        pc_prof_page += act == PC_ON_PROF_NEXT ? 1 : -1;
        pc_prof_read();
        menu->choice = pc_prof_first();
        AudioCursorV();
    } else if (act >= PC_ON_PROF) {
        for (i = 0; i < pc_prof_n; i++) {
            if (pc_prof[i].file == act - PC_ON_PROF && pc_prof[i].ok) {
                AudioCursorSelect();
                pc_prof_take(pc_prof[i].file, pc_dir_entry(pc_prof[i].file)->name, pidx);
                return;
            }
        }
    }
    pc_on_begin();
    pc_on_field(PC_ON_PROF_NEW, "New Profile", pc_prof_new, " ", 0);
    if (g_online.profile == PROFILE_NEW) {
        pc_prof_text(name, g_online.player);
        pc_on_value(PC_ON_PROF_KEPT, name, "New");
    }
    if (pc_prof_page > 0) {
        pc_on_line(PC_ON_PROF_PREV, "Previous");
    }
    for (i = 0; i < pc_prof_n; i++) {
        pc_on_value(PC_ON_PROF + pc_prof[i].file, pc_prof[i].name, pc_prof[i].about);
        if (!pc_prof[i].ok) {
            pc_on_entries[pc_on_n - 1].sel = -1;
        }
    }
    if (pc_prof_page + 1 < pc_prof_pages) {
        pc_on_line(PC_ON_PROF_NEXT, "More");
    }
    if (pc_prof_at >= 0) {
        menu->choice = pc_prof_at;
        pc_prof_at = -1;
    }
    pc_on_end(menu);
    if (pc_edit.text == NULL && pc_on_told() != NULL) {
        pc_help(284, pc_on_told());
    } else if (pc_edit.text == NULL && menu->choice < pc_on_n && (pc_on_entries[menu->choice].arg >= PC_ON_PROF ||
        pc_on_entries[menu->choice].arg == PC_ON_PROF_PREV || pc_on_entries[menu->choice].arg == PC_ON_PROF_NEXT)) {
        pc_help(284, "Your profile's name is the name other players see");
    } else {
        pc_on_help(menu, 284);
    }
}

static s32 pc_on_players_at, pc_on_players_n;   /* where the players' lines are on the page */
static s32 pc_on_win_w = PC_WIN_W;              /* how wide their window is */
#define PC_ON_BADGE 10                          /* the symbols for a player's system and input device (badges.c) */
#define PC_ON_BADGES (2 * PC_ON_BADGE + 1)
static void pc_on_badges(OPTMENU *menu, s32 slot, s32 x, s32 y, s32 dh) {
    s32 in = ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES);   /* they come in with the text */
    badges_draw(slot, x, y + (dh - PC_ON_BADGE) / 2, PC_ON_BADGE, 0.85f * in / OPTMENU_FINISH_FRAMES);
}
static void pc_on_player_lines(s32 room) {      /* room: the waiting room, which shows host, ping and ready at the lines' ends */
    s32 i, open = 0;
    pc_on_players_at = pc_on_n;
    for (i = 0; i < MAX_PLAYERS; i++) {
        char ping[16];
        OPTMENU_ENTRY *e;
        const char *name = online_name(i);
        ping[0] = 0;
        if (online_here(i)) {
            if (!room && i != 0 && !online_beside(i) && online_ping(i) > 0) {
                sprintf(ping, "%d ms", online_ping(i));
            }
            e = pc_on_line(PC_ON_PLAYER + i, "%d  %s  %s%s", i + 1, name[0] ? name : "Player", i == 0 && !room ? "Host" : ping, online_muted(i) ? "  Muted" : "");
            e->sel = i != (net_guest() ? net_slot() : 0) && !online_beside(i) ? 0 : -1;
            e->color = online_muted(i) ? PC_WIN_WARN : i == 0 ? PC_WIN_HEAD : PC_WIN_TEXT;
        } else if (i < online_max()) {
            if (online_max() <= 4) {
                e = pc_on_line(PC_ON_PLAYER + i, "%d  %s", i + 1, room ? "Open" : "Free");
                e->sel = -1;
                e->color = PC_WIN_DIM;
            }
            open++;
        }
    }
    if (open > 0 && online_max() > 4) {   /* a line for each would fill the page */
        OPTMENU_ENTRY *e = pc_on_line(PC_ON_PLAYER, room ? open == 1 ? "1 more can join" : "%d more can join" : open == 1 ? "1 free place" : "%d free places", open);
        e->sel = -1;
        e->color = PC_WIN_DIM;
    }
    pc_on_players_n = pc_on_n - pc_on_players_at;
    if (pc_on_players_at > 0) {
        pc_on_entries[pc_on_players_at - 1].dy = 8;
    }
    pc_on_entries[pc_on_n - 1].dy = 8;
}

/* the dark window behind them; after pc_on_end, which settles the size of the lines. Returns where it ends */
static s32 pc_on_player_window(OPTMENU *menu) {
    s32 i, y = menu->y, dh = FontHeight(OPTMENU_FONT, menu->scale);
    for (i = 0; i < pc_on_players_at; i++) {
        y += dh + pc_on_entries[i].dy;
    }
    pc_on_window_at(menu, PC_WIN_X, y - 4, pc_on_win_w, pc_on_players_n * dh + 7);
    i = menu->choice - pc_on_players_at;
    if (i >= 0 && i < pc_on_players_n) {
        pc_on_quad(PC_WIN_X + 4, y + i * dh - 1, pc_on_win_w - 8, dh, 0x6A3FA8, 0x38);
    }
    return y + pc_on_players_n * dh + 3;
}

/* mutes everybody on this PC, or lets all of them be heard again; single players on their own page */
static void pc_on_mute_all(s32 act) {
    if (act == PC_ON_MUTE_ALL) {
        online_mute_all(!online_all_muted());
        AudioCursorSelect();
    }
}
static void pc_on_mute_all_line(void) {
    pc_on_line(PC_ON_MUTE_ALL, online_all_muted() ? "Unmute Everybody" : "Mute Everybody");
}

/* the waiting room: host, ready or ping at the end of the players' lines, and the chat: beside the page's last lines,
   or, when the players' lines leave little room there, beside the players */
static void pc_on_room_extras(OPTMENU *menu) {
    s32 i, k, x, y, bottom, side = pc_on_players_n >= 5, dh = FontHeight(OPTMENU_FONT, menu->scale), top;
    f32 small = menu->scale > 0.46f ? 0.46f : menu->scale;
    pc_on_win_w = side ? 216 : PC_WIN_W;
    bottom = pc_on_player_window(menu);
    top = bottom - 3 - pc_on_players_n * dh;
    for (i = 0; i < pc_on_players_n; i++) {
        char *name = pc_on_text[pc_on_players_at + i], t[16];
        s32 slot = pc_on_entries[pc_on_players_at + i].arg - PC_ON_PLAYER, ready;
        if (pc_on_entries[pc_on_players_at + i].color == PC_WIN_DIM || slot < 0 || slot >= MAX_PLAYERS || !online_here(slot)) {
            continue;
        }
        for (k = strlen(name); k > 4 && FontStringWidth(name, OPTMENU_FONT, menu->scale) > pc_on_win_w - 69 - PC_ON_BADGES; k--) {
            name[k - 1] = 0;          /* very wide names lose their end */
        }
        x = menu->x + (s32)FontStringWidth(name, OPTMENU_FONT, menu->scale) + 8;   /* another version than ours, where there is room; the player's page has it too */
        if (online_other_version(slot)[0] != 0 && x + (s32)FontStringWidth(online_other_version(slot), OPTMENU_FONT, 0.36f) < PC_WIN_X + pc_on_win_w - 59 - PC_ON_BADGES) {
            pc_on_win_words(x, top + i * dh + 2, 0.36f, PC_WIN_WARN, 100, online_other_version(slot));
        }
        pc_on_badges(menu, slot, PC_WIN_X + pc_on_win_w - 55 - PC_ON_BADGES, top + i * dh, dh);
        ready = slot > 0 && online_ready(slot);
        t[0] = 0;
        if (slot == 0 || ready) {
            strcpy(t, ready ? "Ready" : "Host");
        } else if (!online_beside(slot) && online_ping(slot) > 0) {
            sprintf(t, "%d ms", online_ping(slot));
        }
        if (t[0] != 0) {
            pc_on_win_words(PC_WIN_X + pc_on_win_w - 6 - (s32)FontStringWidth(t, OPTMENU_FONT, small), top + i * dh, small,
                            ready ? PC_WIN_GOOD : slot == 0 ? PC_WIN_HEAD : PC_WIN_DIM, 60, t);
        }
    }
    x = side ? PC_WIN_X + pc_on_win_w + 6 : 268;
    for (i = pc_on_players_at + pc_on_players_n; !side && i < pc_on_n; i++) {   /* clear of the lines beside it */
        k = menu->x + (s32)FontStringWidth(pc_on_text[i], OPTMENU_FONT, menu->scale) + 10;
        x = k > x ? k : x;
    }
    y = side ? top - 4 : bottom + 4;
    pc_on_window_at(menu, x, y, PC_WIN_X + PC_WIN_W - x, 288 - y);
    chat_room(x, y, PC_WIN_X + PC_WIN_W - x, 288 - y);
}

/* the waiting room's last line; the host hears when the last one gets ready */
static const char *pc_on_ready_words(s32 host) {
    static char t[64];
    static s32 all_were;
    s32 i, n = 0, ready = 0, all, here = 0, beside = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        here += online_here(i) != 0;
        beside += online_beside(i) && !net_remote(i);
    }
    for (i = 1; i < MAX_PLAYERS; i++) {
        if (online_here(i) && !online_beside(i)) {
            n++;
            ready += online_ready(i) != 0;
        }
    }
    all = n > 0 && ready == n;
    if (host && all && !all_were) {
        AudioCursorSelect();
    }
    all_were = all;
    if (pc_on_told() != NULL) {
        return pc_on_told();
    }
    i = (s32)(host_seconds() / 5.0) % 3;          /* in turns with the words below */
    if (i == 2 && n > 0) {
        return host ? "Pick a player to mute or remove them" : "Pick a player to mute them";
    }
    if (i == 1) {
        if (beside > 0) {
            return "Back takes an added player out again";
        }
        if (here < online_max()) {
            const char *prompt_text(int family, unsigned id);
            int pc_pad_family(int port);
            static char add[80];
            sprintf(add, "Somebody beside you? Press %s on their controller", prompt_text(pc_pad_family(0) == 0 ? 1 : pc_pad_family(0), 0x10));   /* its Start */
            return add;
        }
    }
    if (!host) {
        return online_ready(net_slot()) ? "The host knows you are ready, and starts the game" : "Tell the host when you are ready";
    }
    if (n == 0) {
        return "Start now or wait. Friends can also join later.";
    }
    if (all) {
        return n == 1 ? "Your friend is ready" : "Everyone is ready";
    }
    sprintf(t, "%d of %d friends ready. You can start at any time.", (int)ready, (int)n);
    return t;
}

/* the page of one player: opened from their line */
static s32 pc_on_player_open(s32 act, s32 pidx) {
    if (act < PC_ON_PLAYER || act >= PC_ON_PLAYER + MAX_PLAYERS) {
        return 0;
    }
    pc_on_who = act - PC_ON_PLAYER;
    pc_on_open(&pc_on_player, pidx);
    return 1;
}
static void pc_on_player_page(s32 act, OPTMENU *menu, s32 pidx) {
    if (!net_on() || !online_here(pc_on_who) || act == PC_ON_LEAVE) {
        start_optmenu(0, pidx);
        return;
    }
    if (act == PC_ON_MUTE) {
        online_mute(pc_on_who, !online_muted(pc_on_who));
        AudioCursorH();
    }
    if (act == PC_ON_REMOVE && pc_on_confirm(act)) {
        net_remove(pc_on_who);
        start_optmenu(0, pidx);
        return;
    }
    snprintf(pc_on_title, sizeof pc_on_title, "%s", online_name(pc_on_who)[0] ? online_name(pc_on_who) : "Player");
    pc_on_begin();
    pc_on_value(PC_ON_MUTE, "Messages", online_muted(pc_on_who) ? "Muted" : "Shown");
    if (!net_guest()) {
        pc_on_line(PC_ON_REMOVE, pc_on_asked(PC_ON_REMOVE) ? "Sure? Press again" : "Remove from the Match");
    }
    pc_on_line(PC_ON_LEAVE, "Back");
    pc_on_end(menu);
    if (online_other_version(pc_on_who)[0] != 0) {
        char t[80];
        snprintf(t, sizeof t, "Has version %s, yours is %s", online_other_version(pc_on_who), GAME_VERSION);
        pc_on_words(PC_ON_MIDDLE, 118, 0.42f, t);
    }
    if (!net_guest()) {
        pc_on_words(PC_ON_MIDDLE, 250, 0.42f, "A removed player can not come back to this match");
    }
}

void pc_autosave_tower_left(void);   /* player.c */
static void pc_on_code_words(s32 y) {
    char t[100];
    if (online_code()[0]) {
        sprintf(t, "Invite Code  %s", g_game.streamer ? "Hidden" : online_code());
        pc_on_words(PC_ON_MIDDLE, y, 0.5f, t);
    } else if (online_code_problem()[0]) {
        pc_on_words(PC_ON_MIDDLE, y - 5, 0.36f, online_code_problem());
        pc_on_words(PC_ON_MIDDLE, y + 6, 0.36f, "Friends can still join by your address");
    }
}

/* ---- the list, as the filters leave it ---- */
static s32 pc_on_order[50], pc_on_shown;

static s32 pc_on_same(char a, char b) {
    a = a >= 'a' && a <= 'z' ? a - 32 : a;
    b = b >= 'a' && b <= 'z' ? b - 32 : b;
    return a == b;
}
static s32 pc_on_found(const char *name) {
    s32 i, k;
    for (i = 0; name[i] != 0 || i == 0; i++) {
        for (k = 0; pc_on_find[k] != 0 && pc_on_same(name[i + k], pc_on_find[k]); k++) {
        }
        if (pc_on_find[k] == 0) {
            return 1;
        }
    }
    return 0;
}
static s32 pc_on_before(const OnlineMatch *a, const OnlineMatch *b) {
    if (a->same != b->same) {
        return a->same;               /* what can not be joined comes last */
    }
    if (pc_on_sort == 3) {
        return (a->ping > 0 ? a->ping : 9999) < (b->ping > 0 ? b->ping : 9999);
    }
    if (pc_on_sort == 1) {
        return a->players > b->players;
    }
    return pc_on_sort == 2 && _stricmp(a->name, b->name) < 0;
}
static void pc_on_filter(void) {
    s32 i, k, n = 0;
    for (i = 0; i < online_list_count() && i < 50; i++) {   /* newest first, as they come */
        const OnlineMatch *m = online_list(i);
        if ((pc_on_show == 1 && m->playing) || (pc_on_show == 2 && !m->playing) || (pc_on_locked && m->locked) || !pc_on_found(m->name)) {
            continue;
        }
        for (k = n++; k > 0 && pc_on_before(m, online_list(pc_on_order[k - 1])); k--) {
            pc_on_order[k] = pc_on_order[k - 1];
        }
        pc_on_order[k] = i;
    }
    pc_on_shown = n;
    if (pc_on_page * PC_LIST_ROWS >= n) {
        pc_on_page = 0;
    }
}

static void pc_on_browse_page(s32 act, OPTMENU *menu, s32 pidx) {
    static const char *const show[3] = {"All Matches", "Waiting for Players", "Playing Now"};
    static const char *const sort[4] = {"Newest", "Most Players", "Name", "Lowest Ping"};
    s32 state = online_list_state(), i, first, rows, top, dh, turn = act == 3 ? -1 : 1;
    s32 on = menu->choice >= 0 && menu->choice < pc_on_n ? pc_on_entries[menu->choice].arg : 0;
    if (act == 3 || act == 4) {       /* left and right change the filter they are on */
        act = on >= PC_ON_SHOW && on <= PC_ON_SORT ? on : 0;
    }
    switch (act) {
    case PC_ON_SHOW:
        pc_on_show = (pc_on_show + turn + 3) % 3;
        AudioCursorH();
        break;
    case PC_ON_LOCKED:
        pc_on_locked = !pc_on_locked;
        AudioCursorH();
        break;
    case PC_ON_SORT:
        pc_on_sort = (pc_on_sort + turn + 4) % 4;
        AudioCursorH();
        break;
    case PC_ON_FIND:
        pc_edit_open(pc_on_find, sizeof pc_on_find);
        break;
    case PC_ON_MORE:
        pc_on_page++;                 /* past the last page: the first again */
        break;
    case PC_ON_REFRESH:
        online_list_fetch();
        break;
    }
    if (act >= PC_ON_ROW && act < PC_ON_ROW + PC_LIST_ROWS && pc_on_page * PC_LIST_ROWS + act - PC_ON_ROW < pc_on_shown) {
        const OnlineMatch *m = online_list(pc_on_order[pc_on_page * PC_LIST_ROWS + act - PC_ON_ROW]);
        if (!m->same) {
            AudioCursorH();
            return;
        }
        strcpy(pc_on_code, m->code);
        pc_on_typed_pass[0] = 0;
        if (m->locked) {
            pc_on_open(&pc_on_pass, pidx);
        } else {
            online_join(pc_on_code, "");
            pc_on_to_lobby(pidx);
        }
        return;
    }
    if (on >= PC_ON_ROW && act == 1) {
        pc_on_code[0] = 0;
    }
    if (on >= PC_ON_ROW && pc_on_page * PC_LIST_ROWS + on - PC_ON_ROW < pc_on_shown && pc_on_code[0] == 0 &&
        pc_on_order[pc_on_page * PC_LIST_ROWS + on - PC_ON_ROW] < online_list_count()) {
        strcpy(pc_on_code, online_list(pc_on_order[pc_on_page * PC_LIST_ROWS + on - PC_ON_ROW])->code);
    }
    pc_on_filter();
    pc_on_begin();
    pc_on_value(PC_ON_SHOW, "Show", show[pc_on_show]);
    pc_on_value(PC_ON_LOCKED, "Locked Matches", pc_on_locked ? "Hidden" : "Shown");
    pc_on_value(PC_ON_SORT, "Sort by", sort[pc_on_sort]);
    pc_on_field(PC_ON_FIND, "Search by Name", pc_on_find, "Any", 0);
    /* the window keeps its size however many matches there are: heading, five rows, two lines about the chosen one */
    dh = FontHeight(OPTMENU_FONT, menu->scale);
    pc_on_entries[pc_on_n - 1].dy = 16;
    top = menu->y + pc_on_n * dh + 16;
    first = pc_on_page * PC_LIST_ROWS;
    for (i = 0; i < PC_LIST_ROWS && first + i < pc_on_shown; i++) {
        const OnlineMatch *m = online_list(pc_on_order[first + i]);
        if (on >= PC_ON_ROW && strcmp(m->code, pc_on_code) == 0) {
            menu->choice = pc_on_n;   /* the list may have moved under the arrow */
        }
        {
            char t[32];
            s32 n = snprintf(t, sizeof t, "%s", m->name);
            while (n > 1 && FontStringWidth(t, OPTMENU_FONT, menu->scale) > 144) {   /* all of it stands below */
                n--;
                sprintf(t + n - 1, ".");
            }
            pc_on_line(PC_ON_ROW + i, "%s", t)->color = m->same ? PC_WIN_TEXT : PC_WIN_DIM;
        }
    }
    rows = i;
    pc_on_entries[pc_on_n - 1].dy += (PC_LIST_ROWS - rows) * dh + 28;
    if (pc_on_shown > PC_LIST_ROWS) {
        pc_on_line(PC_ON_MORE, "More");
    }
    pc_on_line(PC_ON_REFRESH, "Refresh");
    pc_on_end(menu);
    pc_on_window(menu, top - 15, PC_LIST_ROWS * dh + 42);
    if (state != 1 || pc_on_shown == 0) {
        pc_on_win_words(PC_WIN_MIDDLE, top + 2 * dh, 0.5f, PC_WIN_TEXT, PC_WIN_W - 16, state == 0 ? "Looking for matches" : state == 2 ? online_list_problem()
                    : online_list_count() > 0 ? "No match fits these filters" : "No matches right now. Host one!");
    } else {
        pc_on_win_words(112, top - 12, 0.36f, PC_WIN_HEAD, 140, "Match");
        pc_on_win_words(260, top - 12, 0.36f, PC_WIN_HEAD, 46, "Players");
        pc_on_win_words(313, top - 12, 0.36f, PC_WIN_HEAD, 28, "Ping");
        pc_on_win_words(342, top - 12, 0.36f, PC_WIN_HEAD, 74, "Now");
        pc_on_quad(PC_WIN_X + 6, top - 1, PC_WIN_W - 12, 1, 0x8A6228, 0x50);
        for (i = 0; i < rows; i++) {
            const OnlineMatch *m = online_list(pc_on_order[first + i]);
            char t[40];
            s32 y = top + i * dh + 2;
            u32 rgb = m->same ? PC_WIN_TEXT : PC_WIN_DIM;
            if (menu->choice == 4 + i) {
                pc_on_quad(PC_WIN_X + 4, y - 2, PC_WIN_W - 8, dh, 0x6A3FA8, 0x38);
            }
            sprintf(t, "%d of %d", m->players, m->max);
            pc_on_win_words(260, y, 0.38f, m->same && m->players >= m->max ? PC_WIN_WARN : rgb, 48, t);
            sprintf(t, m->ping > 0 ? "%d" : " ", m->ping);
            pc_on_win_words(313, y, 0.38f, rgb, 28, t);
            pc_on_win_words(342, y, 0.38f, rgb, m->same ? 74 : 120, m->same ? m->place : m->version[0] ? m->version : "Other Version");
            if (m->locked && m->same) {
                pc_on_win_words(420, y, 0.38f, PC_WIN_WARN, 46, "Locked");
            }
        }
        for (i = 0; i < pc_on_shown && on >= PC_ON_ROW && on < PC_ON_ROW + PC_LIST_ROWS; i++) {
            const OnlineMatch *m = online_list(pc_on_order[i]);
            char t[120];
            if (strcmp(m->code, pc_on_code) != 0) {
                continue;
            }
            if (!m->same) {
                const char *more;
                online_versions(m->version, t, sizeof t, &more);
                pc_on_win_words(PC_WIN_MIDDLE, top + PC_LIST_ROWS * dh + 3, 0.36f, PC_WIN_HEAD, PC_WIN_W - 16, t);
                snprintf(t, sizeof t, "%s", more);
            } else {
                snprintf(t, sizeof t, m->version[0] ? "%s. Version %s" : "%s", m->name, m->version);
                pc_on_win_words(PC_WIN_MIDDLE, top + PC_LIST_ROWS * dh + 3, 0.36f, PC_WIN_HEAD, PC_WIN_W - 16, t);
                snprintf(t, sizeof t, "Rules  %s%s%s%s%s%s%s", m->rules & ON_RULE_REVIVE ? "Revive  " : "",
                         m->rules & ON_RULE_LOOT ? "Shared Loot  " : "", m->rules & ON_RULE_XP ? "Shared XP  " : "",
                         m->rules & ON_RULE_VETERAN ? "Coop Scaling  " : "", m->rules & ON_RULE_PASS ? "No Collision  " : "",
                         m->rules & ON_RULE_HURT ? "Friendly Fire Shots Hurt" : m->rules & ON_RULE_STUN ? "Friendly Fire Shots Stun" : "", m->rules == 0 ? "Original" : "");
            }
            pc_on_win_words(PC_WIN_MIDDLE, top + PC_LIST_ROWS * dh + 14, 0.36f, PC_WIN_TEXT, PC_WIN_W - 16, t);
            break;
        }
    }
}

static void pc_on_copy(s32 act) {
    if (act == PC_ON_COPY) {
        online_copy_code();
        AudioCursorSelect();
    }
}

static void pc_on_lobby_page(s32 act, OPTMENU *menu, s32 pidx) {
    static s32 last, slot;
    static double since;
    s32 phase = online_phase(), host = net_state() == NET_HOSTING;
    if (phase == ON_PLAYING) {
        pc_on_play();
        return;
    }
    if (phase != last || net_slot() != slot) {
        since = host_seconds();
        slot = net_slot();
    }
    if (phase != last) {
        menu->choice = 0;
        last = phase;
    }
    /* a guest's devices move to their new place, where the press that joined, still held, is a new one: it pressed Cancel */
    if (act != 0 && host_seconds() - since < 0.4) {
        act = 0;
    }
    switch (act) {
    case PC_ON_START:
        online_start();
        pc_on_play();
        return;
    case PC_ON_LEAVE:
        online_leave();
        start_optmenu(0, pidx);
        return;
    case PC_ON_PASS:
        pc_edit_open(pc_on_typed_pass, sizeof pc_on_typed_pass);
        break;
    case PC_ON_RETRY:
        online_retry(pc_on_typed_pass);
        break;
    }
    if (act == PC_ON_READY) {
        online_set_ready(!online_ready(net_slot()));
        AudioCursorSelect();
    }
    pc_on_copy(act);
    pc_on_mute_all(act);
    if (phase == ON_LOBBY && pc_on_player_open(act, pidx)) {
        return;
    }
    strcpy(pc_on_title, phase == ON_LOBBY ? online_match_name() : "Join a Match");
    pc_on_begin();
    switch (phase) {
    case ON_LOBBY:
        if (host) {
            pc_on_line(PC_ON_START, "Start the Game");
        } else {
            pc_on_line(PC_ON_READY, online_ready(net_slot()) ? "Not Ready Yet" : "I am Ready");
        }
        pc_on_player_lines(1);
        pc_on_mute_all_line();
        if (online_code()[0]) {
            pc_on_line(PC_ON_COPY, "Copy Invite Code");
        }
        pc_on_line(PC_ON_LEAVE, host ? "Close the Match" : "Leave");
        pc_on_code_words(100);
        pc_on_words(PC_ON_MIDDLE, 292, 0.36f, pc_on_ready_words(host));
        break;
    case ON_FAILED:
        if (online_problem_more()[0]) {
            pc_on_words(PC_ON_MIDDLE, 92, 0.44f, online_problem());
            pc_on_words(PC_ON_MIDDLE, 105, 0.4f, online_problem_more());
        } else {
            pc_on_words(PC_ON_MIDDLE, 100, 0.5f, online_problem());
        }
        if (online_needs_password()) {
            pc_on_field(PC_ON_PASS, "Password", pc_on_typed_pass, "None", 1);
        }
        pc_on_line(PC_ON_RETRY, "Try Again");
        pc_on_line(PC_ON_LEAVE, "Back");
        break;
    default:
        pc_on_words(PC_ON_MIDDLE, 100, 0.5f, phase == ON_FINDING ? "Looking for the match" : "Connecting to the host");
        pc_on_line(PC_ON_LEAVE, "Cancel");
        break;
    }
    pc_on_end(menu);
    if (phase == ON_LOBBY) {
        pc_on_room_extras(menu);
    }
}

/* the pause menus' Online page */
static void pc_on_session_page(s32 act, OPTMENU *menu, s32 pidx) {
    s32 host = !net_guest();
    if (!net_on()) {                  /* the connection ended meanwhile */
        start_optmenu(0, pidx);
        return;
    }
    if (pc_on_player_open(act, pidx)) {
        return;
    }
    pc_on_copy(act);
    pc_on_mute_all(act);
    if (act == PC_ON_PASS) {
        pc_edit_open(g_online.password, sizeof g_online.password);
    }
    if (act == PC_ON_DOOR || ((act == 3 || act == 4) && menu->choice < pc_on_n && pc_on_entries[menu->choice].arg == PC_ON_DOOR)) {
        online_set_open(!online_open());
        AudioCursorH();
    }
    if (act == PC_ON_LEAVE && pc_on_confirm(act)) {
        if (host) {                   /* the friends leave, the host plays on alone */
            online_leave();
            net_note(6.0, "The online session has ended");
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
        } else {
            quit_game = 1;
            end_optmenu(-1, -1);
        }
        return;
    }
    strcpy(pc_on_title, online_match_name());
    pc_on_begin();
    pc_on_win_w = PC_WIN_W;
    pc_on_player_lines(0);
    pc_on_mute_all_line();
    if (g_game.streamer && online_code()[0]) {   /* it can't be read off this page then */
        pc_on_line(PC_ON_COPY, "Copy Invite Code");
    }
    if (host) {
        pc_on_value(PC_ON_DOOR, "New Players", online_open() ? "Can Join" : "Kept Out");
        if (online_from_menu()) {
            pc_on_field(PC_ON_PASS, "Password", g_online.password, "None", 1);
        }
    }
    pc_on_line(PC_ON_LEAVE, pc_on_asked(PC_ON_LEAVE) ? "Sure? Press again" : host ? "End Online Match" : "Leave Online Match");
    pc_on_code_words(100);
    if (pc_edit.text != NULL) {
        pc_on_help(menu, 292);
    } else {
        pc_on_words(PC_ON_MIDDLE, 292, 0.36f, host && !online_open() ? "New players are kept out until you let them in" : host ? "Pick a player to mute or remove them" : "Pick a player to mute them");
    }
    pc_on_end(menu);
    {
        s32 i, slot, dh = FontHeight(OPTMENU_FONT, menu->scale), top = pc_on_player_window(menu) - 3 - pc_on_players_n * dh;
        for (i = 0; i < pc_on_players_n; i++) {
            slot = pc_on_entries[pc_on_players_at + i].arg - PC_ON_PLAYER;
            if (pc_on_entries[pc_on_players_at + i].color != PC_WIN_DIM) {   /* (those are the free places) */
                pc_on_badges(menu, slot, PC_WIN_X + PC_WIN_W - 6 - PC_ON_BADGES, top + i * dh, dh);
            }
        }
    }
}

/* the Online pages' part of DoOptions: 1 when the page is one of them; *act is what is left for the menu to do */
static s32 pc_on_options(s32 *actp, OPTMENU *menu, s32 pidx) {
    static const char *const listed[2] = {"Only With Code", "Everyone"};
    char v[8];
    s32 act = *actp;
    s32 on = menu->choice >= 0 && menu->choice < pc_on_n ? pc_on_entries[menu->choice].arg : 0;
    if ((optmenu_active < 46 || optmenu_active > 53) && optmenu_active != PC_PROF_MODE) {
        return 0;
    }
    {
        s32 room = game_mode == 0x8009 && online_phase() == ON_LOBBY, mouse = pc_pad_keyboard_player();
        if (game_mode == 0x8009 && !room && online_phase() != ON_PLAYING) {
            pc_room_players(menu->pidx, 0);
        }
        pc_on_slot(menu);
        if (room) {
            if (act == -1 && pc_mouse()->rclick && mouse >= 0 && mouse != menu->pidx && !net_remote(mouse)) {
                pc_room_leave(mouse);     /* the right click of an added player is their Back, not the menu's */
                act = *actp = 0;
            }
            pc_room_players(menu->pidx, 1);
        }
    }
    pidx = menu->pidx;
    if (optmenu_active == 50) {
        if (act == -2) {              /* Start does not close the lobby */
            optmenu_abortall = 0;
            act = *actp = 0;
        }
        if (act == -1) {
            online_leave();
            return 1;
        }
    }
    if (act == -1 || act == -2) {
        return 1;
    }
    switch (optmenu_active) {
    case PC_PROF_MODE:
        pc_on_prof_page(act, menu, pidx);
        return 1;
    case 46:
        if (pc_prof_need || !online_profile()) {   /* Back on the profiles: out of Online too */
            *actp = -1;
            return 1;
        }
        switch (act) {
        case PC_ON_HOST:
            pc_on_open(&pc_on_host, pidx);
            return 1;
        case PC_ON_BROWSE:
            pc_on_page = 0;
            pc_on_code[0] = 0;
            pc_on_open(&pc_on_browse, pidx);
            online_list_fetch();
            return 1;
        case PC_ON_QUICK:
            online_quick();
            pc_on_to_lobby(pidx);
            return 1;
        case PC_ON_JOIN:
            pc_on_open(&pc_on_join, pidx);
            return 1;
        case PC_ON_NAME:
            pc_prof_open(pidx);
            return 1;
        }
        pc_on_begin();
        pc_on_line(PC_ON_QUICK, "Quick Join");
        pc_on_line(PC_ON_HOST, "Host a Match");
        pc_on_line(PC_ON_BROWSE, "Browse Matches");
        pc_on_line(PC_ON_JOIN, "Join by Code");
        pc_on_entries[pc_on_n - 1].dy = 8;
        {
            char name[12];
            pc_prof_text(name, g_online.player);
            pc_on_value(PC_ON_NAME, "Your Profile", name);
        }
        pc_on_end(menu);
        pc_on_help(menu, 276);
        return 1;
    case 47:
        if (act == 3 || act == 4) {
            if (on == PC_ON_MAX) {
                g_online.max += act == 3 ? -1 : 1;
                g_online.max = ClampInt(g_online.max, 2, MAX_PLAYERS);
            }
            if (on == PC_ON_LISTED) {
                g_online.listed = !g_online.listed;
            }
            if (on == PC_ON_MAX || on == PC_ON_LISTED) {
                AudioCursorH();
                online_settings_save();
            }
        }
        switch (act) {
        case PC_ON_MATCH:
            pc_edit_open(g_online.match, sizeof g_online.match);
            break;
        case PC_ON_PASS:
            pc_edit_open(g_online.password, sizeof g_online.password);
            break;
        case PC_ON_MAX:
            g_online.max = g_online.max >= MAX_PLAYERS ? 2 : g_online.max + 1;
            online_settings_save();
            break;
        case PC_ON_LISTED:
            g_online.listed = !g_online.listed;
            online_settings_save();
            break;
        case PC_ON_RULES:
            start_optmenu(&pc_coop_menu, pidx);
            return 1;
        case PC_ON_WAIT:
        case PC_ON_NOW:
            online_host(act == PC_ON_WAIT);
            pc_on_to_lobby(pidx);
            return 1;
        }
        pc_on_begin();
        pc_on_field(PC_ON_MATCH, "Match Name", g_online.match, "", 0);
        pc_on_field(PC_ON_PASS, "Password", g_online.password, "None", 1);
        sprintf(v, "%d", g_online.max);
        pc_on_value(PC_ON_MAX, "Player Limit", v);
        pc_on_value(PC_ON_LISTED, "Who Finds It", listed[g_online.listed != 0]);
        pc_on_line(PC_ON_RULES, "Coop Rules");
        pc_on_entries[pc_on_n - 1].dy = 8;
        pc_on_line(PC_ON_WAIT, "Open Waiting Room");
        pc_on_line(PC_ON_NOW, "Start Playing Now");
        pc_on_end(menu);
        pc_on_help(menu, 278);
        return 1;
    case 48:
        pc_on_browse_page(act, menu, pidx);
        return 1;
    case 49:
        if (act == PC_ON_GO && g_online.address[0] == 0) {
            menu->choice = 0;
            act = PC_ON_ADDRESS;
        }
        if (act == PC_ON_ADDRESS) {
            pc_edit_open(g_online.address, sizeof g_online.address);
        } else if (act == PC_ON_GO) {
            pc_on_typed_pass[0] = 0;
            online_join(g_online.address, "");
            pc_on_to_lobby(pidx);
            return 1;
        }
        pc_on_begin();
        pc_on_field(PC_ON_ADDRESS, "Match Code", g_online.address, "Not Set", 1);
        pc_on_line(PC_ON_GO, "Join");
        pc_on_end(menu);
        if (pc_edit.text == NULL) {
            pc_help(230, "Type the code your friend sent you, or their address");
        }
        pc_on_help(menu, 230);
        return 1;
    case 52:
        if (act == PC_ON_PASS) {
            pc_edit_open(pc_on_typed_pass, sizeof pc_on_typed_pass);
        } else if (act == PC_ON_GO) {
            online_join(pc_on_code, pc_on_typed_pass);
            pc_on_to_lobby(pidx);
            return 1;
        }
        pc_on_begin();
        pc_on_field(PC_ON_PASS, "Password", pc_on_typed_pass, "Not Set", 1);
        pc_on_line(PC_ON_GO, "Join");
        pc_on_end(menu);
        if (pc_edit.text == NULL) {
            pc_help(230, "This match is locked. Ask the host for the password");
        }
        pc_on_help(menu, 230);
        return 1;
    case 50:
        pc_on_lobby_page(act, menu, pidx);
        return 1;
    case 51:
        pc_on_session_page(act, menu, pidx);
        return 1;
    case 53:
        pc_on_player_page(act, menu, pidx);
        return 1;
    }
    return 1;
}

/* ---- Updates (mode 66) and the release notes of the version on offer (mode 67), only from the title's Options (port/host/updater.h).
   Nothing is downloaded before the player has had the notes in front of them and picked "Download and Install" there ---- */
#include "../../../port/host/updater.h"
#include "../../../port/host/download.h"
#include "game_version.h"       /* made by build_pc.py from port/version.txt */
f32 pc_plain_width(s32 font, s32 c, f32 scale);   /* mb_font.c */
#define PC_UP_CHECK 0x2001
#define PC_UP_READ 0x2002
#define PC_UP_BETAS 0x2003
#define PC_UP_CANCEL 0x2004
#define PC_UP_RESTART 0x2005
#define PC_UP_GET 0x2006
#define PC_UP_LATER 0x2007
#define PC_UP_SHOW 0x2008
#define PC_UP_START 0x2009
#define PC_UP_TOP 100        /* the notes' window */
#define PC_UP_HIGH 140
#define PC_UP_PITCH 10
#define PC_UP_ROWS 13
#define PC_UP_FONT 6         /* the menus' letters, small, with every sign, as in the chat (mb_font.c) */
#define PC_UP_LINES 1600
static struct { char text[104]; u8 kind, first; s16 x; } pc_up_line[PC_UP_LINES];
static s32 pc_up_n, pc_up_from;

static f32 pc_up_width(const char *t, s32 n, f32 scale) {
    f32 w = 0;
    while (n-- > 0) {
        w += pc_plain_width(PC_UP_FONT, *t++, scale);
    }
    return w;
}

/* the notes broken into lines that fit the window */
static void pc_up_wrap(void) {
    int i, kind, level;
    const char *t;
    pc_up_n = pc_up_from = 0;
    for (i = 0; updater_notes(i, &kind, &level, &t); i++) {
        f32 scale = kind == UPN_VERSION ? 0.42f : 0.31f;
        s32 x = kind == UPN_BULLET ? 10 + 8 * level : kind == UPN_PARA ? 8 * level : 0, room = PC_WIN_W - 28 - x, first = 1;
        if (i > 0 && kind <= UPN_SUB && pc_up_n < PC_UP_LINES) {   /* a gap above headings */
            pc_up_line[pc_up_n].text[0] = 0;
            pc_up_line[pc_up_n].kind = UPN_PARA;
            pc_up_line[pc_up_n++].first = 0;
        }
        while (*t != 0 && pc_up_n < PC_UP_LINES) {
            s32 n = 0, cut = 0;
            f32 w = 0;
            while (t[n] != 0 && n < 100) {
                w += pc_up_width(t + n, 1, scale);
                if (w > room) {
                    break;
                }
                n++;
                if (t[n] == ' ' || t[n] == 0) {
                    cut = n;
                }
            }
            if (cut == 0) {           /* one long word */
                cut = n > 0 ? n : 1;
            }
            memcpy(pc_up_line[pc_up_n].text, t, cut);
            pc_up_line[pc_up_n].text[cut] = 0;
            pc_up_line[pc_up_n].kind = kind;
            pc_up_line[pc_up_n].first = first;
            pc_up_line[pc_up_n++].x = x;
            first = 0;
            t += cut;
            while (*t == ' ') {
                t++;
            }
        }
    }
    if (pc_menulog()) {
        host_log("notes: %d lines\n", (int)pc_up_n);
        for (i = 0; i < pc_up_n; i++) {
            host_log("  %d %s\n", pc_up_line[i].kind, pc_up_line[i].text);
        }
    }
}

static void pc_up_scroll(s32 by) {
    s32 most = pc_up_n > PC_UP_ROWS ? pc_up_n - PC_UP_ROWS : 0;
    pc_up_from = ClampInt(pc_up_from + by, 0, most);
}

static void pc_up_notes_page(s32 act, OPTMENU *menu, s32 pidx) {
    extern int pc_text_plain;
    static double next;
    const PcMouse *m = pc_mouse();
    double now = host_seconds();
    s32 i, y, clear = 255 - 255 * ClampInt(menu->timer, 0, OPTMENU_FINISH_FRAMES) / OPTMENU_FINISH_FRAMES;
    if (updater_state() != UP_NEW || act == PC_UP_LATER) {   /* (it is looked for again, say) */
        start_optmenu(0, pidx);
        return;
    }
    if (act == PC_UP_GET && download_busy() == 0) {
        updater_install();
        start_optmenu(0, pidx);       /* its progress is on the page before */
        pc_up_main.choice = 0;
        return;
    }
    if (act == 3 || act == 4) {       /* a page less one line; held, line by line */
        pc_up_scroll(act == 3 ? 1 - PC_UP_ROWS : PC_UP_ROWS - 1);
        AudioCursorH();
        next = now + 0.4;
    } else if ((act == 5 || act == 6) && now >= next) {
        pc_up_scroll(act == 5 ? -1 : 1);
        next = now + 0.05;
    } else if (act == 7 || act == 8) {
        pc_up_scroll(act == 7 ? -3 : 3);
    }
    if (m->ldown && m->inside && pc_up_n > PC_UP_ROWS && m->x >= PC_WIN_X + PC_WIN_W - 14 && m->x < PC_WIN_X + PC_WIN_W &&
        m->y >= PC_UP_TOP && m->y < PC_UP_TOP + PC_UP_HIGH) {   /* the bar, dragged */
        pc_up_from = 0;
        pc_up_scroll((m->y - PC_UP_TOP - 8) * (pc_up_n - PC_UP_ROWS) / (PC_UP_HIGH - 16));
    }
    pc_on_begin();
    if (updater_cannot() == NULL) {
        pc_on_line(PC_UP_GET, "Download and Install");
    }
    pc_on_line(PC_UP_LATER, updater_cannot() == NULL ? "Later" : "Back");
    pc_on_end(menu);
    pc_on_window(menu, PC_UP_TOP, PC_UP_HIGH);
    pc_text_plain = 1;
    for (i = 0; i < PC_UP_ROWS && pc_up_from + i < pc_up_n; i++) {
        s32 k = pc_up_line[pc_up_from + i].kind, x = PC_WIN_X + 8 + pc_up_line[pc_up_from + i].x;
        u32 rgb = k == UPN_VERSION || k == UPN_HEAD || k == UPN_SUB ? PC_WIN_HEAD : PC_WIN_TEXT;
        MBTextMsg *t;
        y = PC_UP_TOP + 5 + i * PC_UP_PITCH;
        if (pc_up_line[pc_up_from + i].text[0] == 0) {
            continue;
        }
        if (k == UPN_BULLET && pc_up_line[pc_up_from + i].first) {
            pc_on_quad(x - 7, y + 4, 2, 2, PC_WIN_HEAD, 0x80 - clear / 2);
        }
        t = DrawTextScaled(x, y - (k == UPN_VERSION ? 2 : 0), PC_UP_FONT, rgb, k == UPN_VERSION ? 0.42f : 0.31f, pc_up_line[pc_up_from + i].text);
        if (t != NULL) {
            MBFontMsgSetAlpha(t, clear);
        }
    }
    pc_text_plain = 0;
    if (pc_up_n > PC_UP_ROWS) {
        s32 h = PC_UP_HIGH - 6, bar = h * PC_UP_ROWS / pc_up_n;
        bar = bar < 10 ? 10 : bar;
        pc_on_quad(PC_WIN_X + PC_WIN_W - 9, PC_UP_TOP + 3, 4, h, 0x9A7030, 0x20);
        pc_on_quad(PC_WIN_X + PC_WIN_W - 9, PC_UP_TOP + 3 + (h - bar) * pc_up_from / (pc_up_n - PC_UP_ROWS), 4, bar, PC_WIN_HEAD, 0x70);
    }
    pc_on_words(PC_ON_MIDDLE, 290, 0.36f, download_busy() ? "First wait for the other download to finish" : updater_cannot() != NULL ? updater_cannot() :
                pc_up_n > PC_UP_ROWS ? "Left and Right turn the page. Saves and settings are kept" : "Your saves and settings are kept");
}

static s32 pc_up_options(s32 *actp, OPTMENU *menu, s32 pidx) {
    s32 act = *actp, state;
    char v[48];
    const char *help;
    if (optmenu_active != 66 && optmenu_active != 67) {
        return 0;
    }
    if (act == -1 || act == -2) {
        return 1;                     /* the menu goes back */
    }
    if (optmenu_active == 67) {
        pc_up_notes_page(act, menu, pidx);
        return 1;
    }
    state = updater_state();
    if (act == PC_UP_CHECK) {
        updater_check();
    } else if (act == PC_UP_READ && state == UP_NEW) {
        pc_up_wrap();
        start_optmenu(&pc_up_news, pidx);
        pc_up_news.choice = updater_cannot() == NULL ? 1 : 0;   /* on "Later": reading comes first */
        return 1;
    } else if (act == PC_UP_CANCEL) {
        updater_cancel();
    } else if (act == PC_UP_RESTART && net_state() == NET_OFF) {
        updater_restart();
    } else if (act == PC_UP_START || ((act == 3 || act == 4) && menu->choice == pc_on_n - 2)) {
        if (act == PC_UP_START || updater_at_start() != (act == 4)) {
            updater_at_start_set(act == PC_UP_START ? !updater_at_start() : act == 4);
            AudioCursorH();
        }
    } else if (act == PC_UP_BETAS || ((act == 3 || act == 4) && menu->choice == pc_on_n - 1)) {
        if (act == PC_UP_BETAS || updater_betas() != (act == 4)) {
            updater_betas_set(act == PC_UP_BETAS ? !updater_betas() : act == 4);
            AudioCursorH();
        }
    }
    state = updater_state();
    snprintf(v, sizeof v, "%s", updater_version());
    pc_on_begin();
    switch (state) {
    case UP_NEW:
        pc_on_line(PC_UP_READ, "Update to %s", v);
        break;
    case UP_INSTALLING:
        if (updater_can_cancel()) {
            pc_on_line(PC_UP_CANCEL, "Cancel the Update");
        } else {
            pc_on_line(PC_UP_SHOW, "Please Wait");
        }
        break;
    case UP_READY:
        pc_on_line(PC_UP_RESTART, "Restart the Game");
        break;
    default:                          /* also while it looks: only the words below change */
        pc_on_line(PC_UP_CHECK, "Check for Updates");
        break;
    }
    pc_on_entries[pc_on_n - 1].dy = 8;
    pc_on_value(PC_UP_START, "Look for Updates at Start", updater_at_start() ? "On" : "Off");
    pc_on_value(PC_UP_BETAS, "Get Beta Versions", updater_betas() ? "On" : "Off");
    pc_on_end(menu);
    {
        char t[100];
        snprintf(t, sizeof t, "This is version %s", GAME_VERSION);
        pc_help(214, t);
        help = state == UP_CHECKING ? "Checking for updates..." :
               state == UP_UNKNOWN ? "GitHub could not be reached. Check your internet connection" :
               state == UP_READY ? "The game closes and starts again by itself as the new version" :
               state == UP_NEW ? updater_error()[0] != 0 ? updater_error() : "Read what is new, then decide" : "";
        if (state == UP_INSTALLING) {
            snprintf(t, sizeof t, "Updating to %s. %d of 100", v, updater_percent());
            help = t;
        } else if (state == UP_NEWEST) {
            snprintf(t, sizeof t, "You have the newest version. Checked %s", updater_when());
            help = t;
        }
        if (state == UP_INSTALLING) {
            pc_on_quad(PC_WIN_X + 60, 250, PC_WIN_W - 120, 6, 0x0C0703, 0x60);
            pc_on_quad(PC_WIN_X + 60, 250, (PC_WIN_W - 120) * updater_percent() / 100, 6, PC_WIN_HEAD, 0x80);
        }
        pc_help(232, help);
    }
    pc_help(276, menu->choice == pc_on_n - 1 ? "Beta versions are newer, but less tried" :
            menu->choice == pc_on_n - 2 ? "Asks GitHub when the title screen comes up. Nothing is installed by itself" : state == UP_READY && updater_error()[0] != 0 ? updater_error() : "");
    return 1;
}

/* ---- Save Files: back up, import, and put back what a backup holds (savefiles.h) ---- */
#include "../../../port/host/savefiles.h"
void host_restart(void);
#define PC_SV_BACKUP 0x2101
#define PC_SV_IMPORT 0x2102
#define PC_SV_NEWER 0x2103
#define PC_SV_OLDER 0x2104
#define PC_SV_ALL 0x2105
#define PC_SV_ROW 0x2200         /* + row of the backup */
#define PC_SV_AT 0x3000          /* + number of the backup */
#define PC_SV_ROWS 5
static s32 pc_sv_heroes, pc_sv_page, pc_sv_at, pc_sv_part;
static char pc_sv_msg[256];      /* what happened last; stays until something else is done */

static void pc_sv_say(const char *text) {   /* under the lines, in one or two rows */
    char a[256];
    s32 n = strlen(text), cut;
    snprintf(a, sizeof a, "%s", text);
    if (n < 66) {
        pc_help(284, a);
        return;
    }
    n = strlen(a);
    for (cut = n / 2; a[cut] != 0 && a[cut] != ' '; cut++) {
    }
    if (a[cut] != 0) {
        a[cut++] = 0;
        pc_help(284, a + cut);
    }
    pc_help(272, a);
}
static void pc_sv_open(s32 pidx) {
    pc_sv_heroes = savefiles_look();
    pc_sv_page = 0;
    pc_sv_msg[0] = 0;
    pc_on_open(&pc_sv_main, pidx);
}
static void pc_sv_list(s32 act, OPTMENU *menu, s32 pidx) {
    s32 i, n;
    char when[40], what[80], help[100];
    if (act == PC_SV_BACKUP || act == PC_SV_IMPORT) {
        if (act == PC_SV_BACKUP ? savefiles_make(pc_sv_msg, sizeof pc_sv_msg) : savefiles_import(pc_sv_msg, sizeof pc_sv_msg)) {
            AudioCursorSelect();
            pc_sv_page = 0;
        } else {
            AudioBuzzer();
        }
    } else if (act == PC_SV_NEWER || act == PC_SV_OLDER) {
        pc_sv_page += act == PC_SV_OLDER ? 1 : -1;
        menu->choice = 2 + (pc_sv_page > 0);
        AudioCursorV();
    } else if (act >= PC_SV_AT && act < PC_SV_AT + savefiles_backups()) {
        pc_sv_at = act - PC_SV_AT;
        pc_sv_part = 0;
        pc_sv_msg[0] = 0;
        pc_on_open(&pc_sv_one, pidx);
        return;
    }
    n = savefiles_backups();
    pc_on_begin();
    pc_on_line(PC_SV_BACKUP, "Back Up All");
    pc_on_line(PC_SV_IMPORT, "Import a Backup");
    pc_on_entries[pc_on_n - 1].dy = 6;
    if (pc_sv_page > 0) {
        pc_on_line(PC_SV_NEWER, "Newer");
    }
    for (i = pc_sv_page * PC_SV_ROWS; i < n && i < (pc_sv_page + 1) * PC_SV_ROWS; i++) {
        savefiles_backup(i, when, sizeof when, what, sizeof what);
        pc_on_value(PC_SV_AT + i, when, what);
    }
    if ((pc_sv_page + 1) * PC_SV_ROWS < n) {
        pc_on_line(PC_SV_OLDER, "Older");
    }
    pc_on_end(menu);
    i = pc_on_entries[menu->choice].arg;
    if (pc_sv_msg[0] != 0) {
        pc_sv_say(pc_sv_msg);
    } else if (i == PC_SV_BACKUP) {
        snprintf(help, sizeof help, pc_sv_heroes == 1 ? "A copy of your hero and all settings" : "A copy of your %d heroes and all settings", (int)pc_sv_heroes);
        pc_sv_say(pc_sv_heroes > 0 ? help : "A copy of all settings. No hero is saved yet");
    } else if (i == PC_SV_IMPORT) {
        pc_sv_say("Brings in a backup from another folder or PC, to restore from the list");
    } else if (i >= PC_SV_AT) {
        pc_sv_say("Shows what is in this backup and what to bring back");
    }
}
static void pc_sv_backup(s32 act, OPTMENU *menu, s32 pidx) {
    s32 i, on, rows = savefiles_rows(pc_sv_at), all = rows > 1;
    char name[24], about[48], help[220];
    if (act == PC_SV_NEWER || act == PC_SV_OLDER) {
        pc_sv_part += act == PC_SV_OLDER ? 1 : -1;
        menu->choice = 0;
        AudioCursorV();
    } else if (act == PC_SV_ALL || (act >= PC_SV_ROW && act < PC_SV_ROW + rows)) {
        const char *not = net_state() != NET_OFF ? "Leave the online match first" : download_busy() ? "Wait until the download is done" :
                          updater_state() == UP_INSTALLING ? "Wait until the update is done" : NULL;
        if (not != NULL) {
            snprintf(pc_sv_msg, sizeof pc_sv_msg, "%s", not);
            AudioBuzzer();
        } else if (pc_on_confirm(act)) {
            if (savefiles_restore(pc_sv_at, act == PC_SV_ALL ? SAVEFILES_ALL : act - PC_SV_ROW, pc_sv_msg, sizeof pc_sv_msg)) {
                host_restart();
            }
            AudioBuzzer();
            pc_sv_page = 0;
            start_optmenu(0, pidx);   /* back to the list, which has changed; it shows why */
            return;
        } else {
            pc_sv_msg[0] = 0;
        }
    }
    pc_on_begin();
    if (all) {
        i = savefiles_row(pc_sv_at, SAVEFILES_ALL, name, sizeof name, about, sizeof about, help, sizeof help);
        pc_on_value(PC_SV_ALL, name, pc_on_asked(PC_SV_ALL) ? "Sure? Press again" : about);
        pc_on_entries[pc_on_n - 1].sel = i ? 0 : -1;
        pc_on_entries[pc_on_n - 1].dy = 6;
    }
    if (pc_sv_part > 0) {
        pc_on_line(PC_SV_NEWER, "Previous");
    }
    for (i = pc_sv_part * PC_SV_ROWS; i < rows && i < (pc_sv_part + 1) * PC_SV_ROWS; i++) {
        on = savefiles_row(pc_sv_at, i, name, sizeof name, about, sizeof about, help, sizeof help);
        pc_on_value(PC_SV_ROW + i, name, pc_on_asked(PC_SV_ROW + i) ? "Sure? Press again" : about);
        pc_on_entries[pc_on_n - 1].sel = on ? 0 : -1;
    }
    if ((pc_sv_part + 1) * PC_SV_ROWS < rows) {
        pc_on_line(PC_SV_OLDER, "More");
    }
    pc_on_end(menu);
    on = pc_on_entries[menu->choice].arg;
    if (pc_sv_msg[0] != 0) {
        pc_sv_say(pc_sv_msg);
    } else if (pc_on_entries[menu->choice].sel < 0) {
        pc_sv_say("Everything in this backup is the same as what you have now");
    } else if (pc_on_asked(on)) {
        pc_sv_say("The game closes and starts again by itself");
    } else if (on == PC_SV_ALL || on >= PC_SV_ROW) {
        savefiles_row(pc_sv_at, on == PC_SV_ALL ? SAVEFILES_ALL : on - PC_SV_ROW, name, sizeof name, about, sizeof about, help, sizeof help);
        pc_sv_say(help);
    }
}
static s32 pc_sv_options(s32 act, OPTMENU *menu, s32 pidx) {
    if (optmenu_active != 74 && optmenu_active != 75) {
        return 0;
    }
    if (act != -1 && act != -2) {
        (optmenu_active == 74 ? pc_sv_list : pc_sv_backup)(act, menu, pidx);
    }
    return 1;                         /* -1, -2: the menu goes back */
}

/* the Options lists get a Graphics line (their own .data tables stay as the GameCube has them) */
static void pc_gfx_hook_menus(void) {
    if (title_options.entries != pc_title_options_entries) {
        title_options.entries = pc_title_options_entries;
        title_options.nentries = 0;
        title_options.y = 104;       /* more lines than the original: a little smaller, clear of the title */
        title_options.scale = 0.7f;
        tower_options.entries = pc_tower_options_entries;
        tower_options.nentries = 0;
        game_options.entries = pc_game_options_entries;
        game_options.nentries = 0;
        tower_menu.entries = pc_tower_menu_entries;
        tower_menu.nentries = 0;
        game_menu.entries = pc_game_menu_entries;
        game_menu.nentries = 0;
        quitgame_question.entries = pc_quitgame_entries;
        quitlevel_question.entries = pc_quitlevel_entries;
        quitgame_question.nentries = quitlevel_question.nentries = 0;
        quitgame_question.x = quitlevel_question.x = 148;   /* three lines, one of them long: smaller, from the left, below the title */
        quitgame_question.y = quitlevel_question.y = 164;
        quitgame_question.scale = quitlevel_question.scale = 0.8f;
        online_settings_load();
    }
    pc_bar_settle();
    pc_res_settle();
    download_frame();
    pc_gfx_labels();
    pc_coop_labels();
}

/* Left or Right held on a bar: one step at the press, after a moment more, and faster the longer it lasts */
static void pc_bar_hold(s32 row, s32 act) {
    static s32 dir, on;
    static double from, next;
    double now = host_seconds();
    if (act == 3 || act == 4) {
        dir = act + 2;   /* what do_optmenu says while it stays down */
        on = row;
        from = now;
        next = now + 0.35;
    } else if (act != dir || row != on) {
        dir = 0;
    } else if (now >= next && pc_gfx_rows[row].step > 0) {
        pc_gfx_step(row, act == 5 ? -1 : 1, 0);
        next = now + (now - from > 1.5 ? 0.025 : 0.06);
    }
}

/* the Graphics menus' part of DoOptions; returns 1 if it handled the menu */
static s32 pc_gfx_options(s32 act, OPTMENU *menu, s32 pidx) {
    s32 row;
    int w, h;
    switch (optmenu_active) {
    case 40:
        switch (act) {
        case PC_GFX_DISPLAY:
            start_optmenu(&pc_gfx_display, pidx);
            return 1;
        case PC_GFX_PICTURE:
            start_optmenu(&pc_gfx_picture, pidx);
            return 1;
        case PC_GFX_ARCADE:
            start_optmenu(&pc_gfx_arcade, pidx);
            return 1;
        case PC_GFX_DEFAULTS:
            row = g_gfx.cursor;   /* on the Game Options page */
            gfx_settings_defaults();
            g_gfx.cursor = row;
            gfx_settings_apply();
            pc_gfx_labels();
            if (pc_menulog()) {
                host_log("graphics: defaults\n");
            }
            return 1;
        }
        return 1;
    case 43:
        pc_coop_options(act, menu);
        return 1;
    case 60:
        pc_trial_options(act, menu, pidx);
        return 1;
    case 68:
        pc_mods_page(menu);
        return 1;
    case 61:
    case 62:
    case 63:
    case 64:
        pc_rw_options(act, menu, pidx);
        return 1;
    case 69:
    case 70:
        pc_tk_options(act, menu, pidx);
        return 1;
    case 71:
    case 72:
        pc_ach_options(act, menu, pidx);
        return 1;
    case 73:
        pc_pr_options(act, menu, pidx);
        return 1;
    case 45:
        pc_bind_options(act, menu, pidx);
        return 1;
    case 56:   /* the player is gone */
        return 1;
    case 54:
        pc_go_options(act, menu, pidx);
        return 1;
    case 55:
        pc_slot_options(act, menu, pidx);
        return 1;
    case 44:
        if (act == PC_QUIT_YES) {
            host_quit();
        }
        if (act == PC_QUIT_NO) {
            start_optmenu(0, pidx);   /* back to the title menu */
        }
        return 1;
    case 58:
        if (act == PC_QUIT_YES) {
            pc_quit_desktop = quit_game = 1;
            end_optmenu(-1, -1);
        }
        if (act == PC_QUIT_NO) {
            start_optmenu(0, pidx);   /* back to the question before */
        }
        return 1;
    case 41:
    case 42:
    case 59:
        row = menu->choice + (optmenu_active == 42 ? PC_GFX_DISPLAY_ROWS : optmenu_active == 59 ? PC_GFX_ARCADE_AT : 0);
        if (row >= 0 && row < PC_GFX_ROWS) {
            if (optmenu_active != 41) {
                download_look();
            }
            pc_help(282, row == PC_GFX_RES || (row < PC_GFX_DISPLAY_ROWS && gfx_resolution_trying(&w, &h) > 0) ? pc_res_help() : pc_dl_of(row) < 0 ? pc_gfx_help[row] : pc_dl_sure() ? "Select again to stop it. What has come is deleted" : download_help(pc_dl_of(row)));
            pc_bar_hold(row, act);
        }
        if (act == 3 || act == 4) {
            if (pc_gfx_rows[row].step > 0) {
                AudioCursorH();
            }
            pc_gfx_step(row, act == 3 ? -1 : 1, 0);
        } else if (act >= PC_GFX_ROW && act < PC_GFX_ROW + PC_GFX_ROWS) {
            pc_gfx_step(act - PC_GFX_ROW, 1, 1);
        }
        return 1;
    }
    return 0;
}

/* the Audio page's bars say how loud they are, as the launcher does */
static void pc_audio_labels(void) {
    static char text[2][32];
    s32 i, v;
    for (i = 0; i < 2; i++) {
        v = i == 0 ? OPTG.prefs.music_volume : OPTG.prefs.sfx_volume;
        sprintf(text[i], pc_font_has('%') ? "%s\t%d%%" : "%s\t%d", i == 0 ? "Music Volume" : "Sfx Volume", (int)((v * 100 + 127) / 255));
        audio_options_entries[i].desc = text[i];
    }
}
#endif

#ifdef PLATFORM_PC
/* the PC version's own lines and pages: act is the menu's answer and can be changed; 1: DoOptions has nothing more to do */
static s32 pc_own_options(s32 *act, OPTMENU *menu, s32 pidx) {
    if (optmenu_active == 56 && *act != -2) {
        if (bind_view_busy()) {
            *act = 0;   /* setting a bind: clicks, Back and the press itself do nothing else */
            menu->choice = 1;
        }
        pc_view_options(*act, menu, pidx);
        return 1;
    }
    if ((optmenu_active == 3 || optmenu_active == 4) && *act == PC_CHANGE_INPUT) {
        AudioCursorSelect();
        pc_pad_change_input(pidx);
        *act = -1;   /* the menu closes as with Back; the notice says what to press */
    }
    if (optmenu_active == 4 && *act == PC_MODS_OPEN) {
        if (trials_mods() != 0) {
            start_optmenu(&pc_mods_menu, pidx);
        }
        return 1;
    }
    if ((optmenu_active == 3 || optmenu_active == 4) && *act == PC_ACH_OPEN) {
        pc_ach_labels(71, pidx);
        pc_ach_menu.choice = 0;
        start_optmenu(&pc_ach_menu, pidx);
        return 1;
    }
    if (optmenu_active == 4 && *act == PC_SPECTATE_ITEM) {
        AudioCursorSelect();
        pc_spectate_ask(pidx);
        *act = -1;
    }
    if ((optmenu_active == 3 || optmenu_active == 4) && *act == PC_SESSION_ITEM) {
        pc_on_open(&pc_on_session, pidx);
        return 1;
    }
    if (pc_up_options(act, menu, pidx) || pc_sv_options(*act, menu, pidx) || pc_on_options(act, menu, pidx) || pc_gfx_options(*act, menu, pidx)) {
        if (*act == -2 || *act == -1) {
            start_optmenu(0, pidx);
            AudioMenuExit();
        }
        return 1;
    }
    return 0;
}
#endif

s32 DoOptions(void) {
    s32 act;
    s32 pidx;
    s32 freed = 0;
    u8 *data = (u8 *)audio_options_entries;
    OPTGLOBALS *g = &OPTG;
    s32 state;
    OPTMENU_ENTRY *entry;
    OPTMENU *menu;
    s32 *mode;
    void **p;
    s32 j;
    void **q;
    s32 i;

    /* update_options_time() written out: with the call (act = 0 before or
     * after it) the code changes. */
    if ((AuxLevels & 8) != ((u32)(act = 0) | (u32)(act = 0))) {
        if ((JoyEdges[0] & 0x02000000) || (JoyLevels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = vb_elapsed_ctl;
    }
    state = ServeFireScroll();
#ifdef PLATFORM_PC
    pc_gfx_hook_menus();
    pc_audio_labels();
#endif
    if (optmenu_active == 0 && optmenu_disable == 0 && (s32)WelcomeFlag < 0 &&
        !(game_mode == 0x4010 && start_of_stage != 0)) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].state == 1 && (PlayerControl[i].edges & 0x40000) && OptionsStart(i) != 0) {
                break;
            }
        }
    }
    if (controller_lost != 0 && ((game_mode != 0x4010 && game_mode != 0x400C) || optmenu_active != 0)) {
        ticks_for_firescroll();
    }
    if (optmenu_active == 0) {
        return state;
    }
    if (optmenu_active == 1) {
        return finish_optmenu(g->options_stack[0], 0);
    }
    if (options_level > 0 && g->options_stack[options_level - 1] != NULL) {
        finish_optmenu(g->options_stack[options_level - 1], 0);
    }
    if (options_level < 3 && g->options_stack[options_level + 1] != NULL) {
        finish_optmenu(g->options_stack[options_level + 1], 0);
    }
    menu = g->options_stack[options_level];
    pidx = menu->pidx;
    if (full_screen_inventory_up != 0) {
        s32 res;

        draw_fullscreen_inventory();
        res = do_optmenu(menu, 0);
#ifdef PLATFORM_PC
        pc_menu_owns_mouse(); /* a click anywhere closes the inventory, as B does */
        if (pc_mouse()->lclick || pc_mouse()->rclick) {
            res = -1;
        }
        pc_menu_click_accepts(pc_mouse_hand());
#endif
        hide_optmenu(menu);
        if (res == -2 || res == -1 || res == 0xF) {
            end_fullscreen_inventory();
        }
        return 1;
    }
    if (optmenu_active != 2 || state == 0) {
        show_optmenu(menu);
#ifdef PLATFORM_PC
        if (pc_edit.text != NULL) {
            pc_edit_step(menu);
        } else if (chat_typing() && !chat_clicked_away()) {   /* the waiting room's chat has the keys and the mouse */
            pc_menu_owns_mouse();
        } else
#endif
        act = do_optmenu(menu, 1);
#ifdef PLATFORM_PC
        if ((optmenu_active == 3 || optmenu_active == 4) && net_pause_text() != NULL) {
            pc_help(292, net_pause_text());   /* online: who has to pause too before the game does */
        }
#endif
    }
    entry = &menu->entries[menu->choice];
    LowerBGMusic(0.1f, -1.0f);
#ifdef PLATFORM_PC
    if (pc_own_options(&act, menu, pidx)) {
        return 1;
    }
#endif
    switch (optmenu_active) {
    case 2:
        if (AuxLevels & 4) {
            act = 0xB;
        }
        switch (act) {
        case 1:
            titlemenu_changed = 1;
            break;
        case 0xC:
            AudioCursorSelect();
            start_optmenu((OPTMENU *)OPT_AT(data, 0x338, title_options), pidx);
            break;
        case 0xB:
            titlemenu_startgame = 1;
            end_optmenu(-1, 0);
            break;
#ifdef PLATFORM_PC
        case PC_ONLINE_ITEM:
            pc_on_open(&pc_on_main, pidx);
            if (pc_prof_need || !online_profile()) {
                pc_prof_need = 1;
                pc_prof_open(pidx);
            }
            return 1;
        case PC_QUIT_ITEM:
        case -1:   /* Back (Esc) on the title menu asks to quit too */
            AudioCursorSelect();
            start_optmenu(&pc_quit_menu, pidx);
            return 1;   /* not the Back handling below: it would close the question at once */
#else
        case -1:
#endif
        case -2:
            start_optmenu(0, pidx);
            controls_remove_active_player(pidx);
            return 1;
        }
        break;
    case 3:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x670, tower_options), pidx);
            break;
        case 0xD:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
#ifdef PLATFORM_PC
            pc_autosave_tower_left();   /* what still waits to be saved, before a hero is changed */
#endif
            init_player_select(1);
            if (pidx >= 0) {
                players[pidx].state = 2;
                players[pidx].motion_state = 1;
            }
            break;
        case 0xE:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            AudioCursorSelect();
            init_shop(1);
            break;
        case 0xF:
            AudioCursorSelect();
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_shop(2);
            break;
        case 0x25:
            start_optmenu((OPTMENU *)OPT_AT(data, 0xDFC, quitgame_question), pidx);
            ((OPTMENU *)OPT_AT(data, 0xDFC, quitgame_question))->choice = 0;
            break;
        }
        break;
    case 4:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x918, game_options), pidx);
            break;
        case 0x26:
            start_optmenu((OPTMENU *)OPT_AT(data, 0xBC0, quitlevel_question), pidx);
            ((OPTMENU *)OPT_AT(data, 0xBC0, quitlevel_question))->choice = 0;
            break;
        }
        break;
    case 5:
    case 6:
    case 7:
        switch (act) {
        case 0x11:
            start_optmenu((OPTMENU *)OPT_AT(data, 0xCA8, audio_options), pidx);
            g->music_slider.vol = g->prefs.music_volume;
            g->sfx_slider.vol = g->prefs.sfx_volume;
            start_audioslider(&g->music_slider);
            start_audioslider(&g->sfx_slider);
            sfx_sound_count = 0;
#ifdef PLATFORM_PC
            /* the Mono/Stereo item kept its .data value (Mono lit) while the game plays stereo, so the first
               press only lit Stereo and the labels ran opposite to the sound: show the real setting */
            audio_options_entries[2].sel = g->prefs.mono_stereo ? 1 : 0;
            pc_audio_drag = 0;
#endif
            break;
        case 0x10:
#ifdef PLATFORM_PC
            pc_go_labels(pidx);
            start_optmenu(&pc_go_menu, pidx);
#else
            start_optmenu((OPTMENU *)OPT_AT(data, 0xA6C, gameoption_options), pidx);
#endif
            break;
#ifdef PLATFORM_PC
        case PC_GFX_OPEN:
            start_optmenu(&pc_gfx_menu, pidx);
            break;
        case PC_COOP_OPEN:
            start_optmenu(&pc_coop_menu, pidx);
            break;
        case PC_SV_OPEN:
            pc_sv_open(pidx);
            break;
        case PC_UP_OPEN:
            start_optmenu(&pc_up_main, pidx);
            break;
        case PC_BIND_OPEN:
            pc_bind_open(pidx);
            start_optmenu(&pc_bind_menu, pidx);
            break;
#endif
        case 0x14:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1240, compass_options), pidx);
            ((OPTMENU *)OPT_AT(data, 0x1240, compass_options))->choice = g->prefs.compass;
            break;
        case 0x15:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x141C, controls_options), pidx);
            break;
        }
        break;
    case 9:
        switch (act) {
        case 0x12:
            start_optmenu((OPTMENU *)OPT_AT(data, 0xF74, difficulty_options), pidx);
            ((OPTMENU *)OPT_AT(data, 0xF74, difficulty_options))->choice = g->prefs.difficulty;
            break;
        case 0x13:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x10EC, multiplayer_options), pidx);
            ((OPTMENU *)OPT_AT(data, 0x10EC, multiplayer_options))->choice = g->prefs.multiplayer;
            break;
        }
        break;
    case 19:
        switch (act) {
#ifdef PLATFORM_PC
        case PC_QUIT_ASK:
            start_optmenu(&pc_sure_menu, pidx);
            pc_sure_menu.choice = 0;
            break;
#endif
        case 0x25:
            quit_game = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 20:
        switch (act) {
#ifdef PLATFORM_PC
        case PC_QUIT_ASK:
            start_optmenu(&pc_sure_menu, pidx);
            pc_sure_menu.choice = 0;
            break;
#endif
        case 0x26:
            quit_level = 1;
#ifdef PLATFORM_PC
            net_quit_level();
#endif
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 8: {
        s32 dir = 0;

        LowerBGMusic(0.0f, 1.0f);
        do_audiomenu(menu);
#ifdef PLATFORM_PC
        if (act == 25) {
            act = 4;   /* A or a click on Mono/Stereo switches it, as left and right do */
        }
#endif
        switch (act) {
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            switch (entry->arg) {
            case 0x18:
                g->sfx_slider.vol += (dir + 1) * vb_elapsed_menu;
                g->sfx_slider.vol = ClampInt(g->sfx_slider.vol, 0, 0xFF);
                if (g->prefs.sfx_volume != g->sfx_slider.vol) {
                    AudioSetVolSfx(g->sfx_slider.vol);
                    g->prefs.sfx_volume = g->sfx_slider.vol;
                } else if (sfx_sound_count > 0xF) {
                    AudioVolSfx(1);
                    sfx_sound_count = 0;
                }
                break;
            case 0x17:
                g->music_slider.vol += (dir + 1) * vb_elapsed_menu;
                g->music_slider.vol = ClampInt(g->music_slider.vol, 0, 0xFF);
                AudioSetVolMusic(g->music_slider.vol);
                AudioTuneUpdateVol(0x80);
                g->prefs.music_volume = g->music_slider.vol;
                break;
            case 0x19:
                if (act == 3 || act == 4) {
                    AudioCursorH();
                    mode = &g->prefs.mono_stereo;
                    entry->sel ^= 1;
                    *mode = entry->sel;
                    OSSetSoundMode(*mode == 1 ? 1 : 0);
                    AudioSetStereo(*mode);
                }
                break;
            }
            break;
        case -2:
        case -1:
            end_audioslider(&g->music_slider);
            end_audioslider(&g->sfx_slider);
            AudioPlayerStart(pidx);
            freed = 1;
            break;
        case 23:
        case 24:
        case 25:
            break;
        default:
            switch (entry->arg) {
            case 0x18:
                if (sfx_sound_count > 0x3C) {
                    AudioVolSfx(0);
                    sfx_sound_count = 0;
                }
                break;
            }
            break;
        }
        break;
    }
    case 10: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.difficulty) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.difficulty = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 11: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.multiplayer) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->prefs.multiplayer = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 12: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == g->prefs.compass) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1F:
            g->prefs.compass = 1;
            AudioPlayerStart(pidx);
            break;
        case 0x20:
            g->prefs.compass = 0;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 18: {
        s32 dir = 0;

        do_screenmenu();
        switch (act) {
        case 2:
            screen_dx = 0;
            screen_dy = 0;
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            screen_dx += (dir + 1) * 4;
            screen_dx = ClampInt(screen_dx, -0x80, 0x80);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 7:
        case 9:
            dir = -2;
        case 8:
        case 10:
            screen_dy += dir + 1;
            screen_dy = (screen_dy < -0x28) ? -0x28 : ((screen_dy > 0x28) ? 0x28 : screen_dy);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case -2:
        case -1:
            pbScreenSetAdjust(g->prefs.screen_dx, g->prefs.screen_dy);
            break;
        }
        break;
    }
    case 13:
        switch (act) {
        case 0x21:
            control_style = PlayerControl[pidx].scheme;
            start_optmenu((OPTMENU *)OPT_AT(data, 0x154C, controlstyle_options), pidx);
            for (i = 0; i < 3; i++) {
                LoadSprite(&((CTLBLIT *)OPT_AT(data, 0x1DD8, opt_ctlblit))[i]);
            }
            AudioPlayerStart(pidx);
            break;
        case 0x22:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x16A0, control_rumble_options), pidx);
            break;
        case 0x23:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x17F4, control_autoaim_options), pidx);
            break;
        case 0x24:
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1948, control_autoattack_options), pidx);
            break;
        case -1:
            player_save_controls(pidx);
            break;
        }
        break;
    case 14: {
        s32 pl = pidx;
        s32 dir = 0;

        if (pidx >= 0) {
            menu->entries->desc = ((char (*)[16])OPT_AT(data, 0x1328, opt_controls_desc))[control_style];
            do_controlsmenu(menu, pl);
        }
        switch (act) {
        case 3:
            dir = -2;
        case 4:
            switch (entry->arg) {
            case 0x21:
                if (pidx >= 0) {
                    control_style += dir + 1;
                    if (control_style < 0) {
                        control_style += 3;
                    }
                    control_style %= 3;
                    AudioCursorH();
                }
                break;
            }
            break;
        case -1:
            act = 0;
            break;
        case -2:
        case 0x21:
            PlayerControl[pidx].scheme = control_style;
            for (j = 0; j < 3; j++) {
                q = &((CTLBLIT *)OPT_AT(data, 0x1DD8, opt_ctlblit))[j].win;
                p = q;
                if (*p != NULL) {
                    *p = MBRemoveBlit(*p);
                }
            }
            AudioPlayerStart(pidx);
            start_optmenu(0, pidx);
            break;
        }
        break;
    }
    case 15: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == PlayerControl[pidx].rumble) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1B:
            break;
        case 0x1A:
        case 0x1C:
        case 0x1D:
        case 0x1E:
            PlayerControl[pidx].rumble = menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 16: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == !PlayerControl[pidx].autoaim) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[pidx].autoaim = !menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 17: {
        s32 n = 0;

        for (; n < menu->nentries; n++) {
            if (n == !PlayerControl[pidx].autoattack) {
                menu->entries[n].set = 1;
            } else {
                menu->entries[n].set = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[pidx].autoattack = !menu->choice;
            AudioPlayerStart(pidx);
            break;
        }
        break;
    }
    case 22:
        hint_submenu = act;
        switch (act) {
        case 0x27:
            next_general_hint(1);
            ((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu))->title = "A Hint for You";
            ScrollTextListMax(1, 3);
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu), pidx);
            break;
        case 0x28:
            next_boss_hint(1);
            ((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu))->title = GetScrollText(1, 0xC, boss_hint_index, NULL);
            ScrollTextListMax(1, 0);
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu), pidx);
            break;
        case 0x29:
            next_legend_hint(1);
            ((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu))->title = GetScrollText(1, 0x28, legend_hint_index, NULL);
            ScrollTextListMax(1, 2);
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu), pidx);
            break;
        case 0x2A:
            next_rune_hint(1);
            ((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu))->title =
                GetScrollText(1, 0x1B, ((s32 *)OPT_AT(data, 0x1CD8, rune_idx_table))[rune_hint_index] - 1, NULL);
            ScrollTextListMax(1, 1);
            start_optmenu((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu), pidx);
            break;
        case -2:
        case -1:
            SumnerHintsDeActivate(pidx);
            break;
        }
        break;
    case 23: {
        u32 color = PackColor(menu->rgb_off);
        s32 y;

        SetDrawStringScale(menu->scale);
        switch (hint_submenu) {
        case 0x27:
            DrawScrollListText(1, -0x100, -((OPTMENU *)OPT_AT(data, 0x1BF0, hint_general_menu))->y, 0, 6, color, 3, general_hint_index, general_hint_num);
            break;
        case 0x28: {
            s32 k;

            y = 0x70;
            for (k = 0; k < boss_hint_pass; k++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 0, boss_hint_index, k);
                y = stringtext_y + 0x10;
            }
            break;
        }
        case 0x29:
            y = 0x70;
            for (j = 0; j < legend_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 2, legend_hint_index, j);
                y = stringtext_y + 0x10;
            }
            break;
        case 0x2A: {
            s32 n = ((s32 *)OPT_AT(data, 0x1CD8, rune_idx_table))[rune_hint_index] - 1;

            y = 0x70;
            for (j = 0; j < rune_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 1, n, j);
                y = stringtext_y;
            }
            break;
        }
        }
        RestoreDrawStringScale();
        break;
    }
    }
    if (act == -2 || act == -1) {
        start_optmenu(0, pidx);
        if (!freed) {
            AudioMenuExit();
        }
    }
    return 1;
}


s32 OptionsStart(s32 pidx) {
    OPTMENU_ENTRY *e;
    s32 i;

    if (optmenu_active != 0) {
        return optmenu_active;
    }
    optmenu_abortall = 0;
#ifdef PLATFORM_PC
    pc_menu_lines(&tower_menu, pc_tower_menu_all, 9, net_on() ? pc_tower_menu_online : pc_tower_menu_entries, 0);
    pc_menu_lines(&game_menu, pc_game_menu_all, 8, net_on() ? pc_game_menu_online : pc_spectate_offered() ? pc_game_menu_party : pc_game_menu_entries, trials_mods() != 0);
#endif
    switch (game_mode) {
    case 0x8009:
        start_optmenu(&title_options, pidx);
        break;
    case 0x4010:
        if (game_wave == TowerWave) {
            start_optmenu(&tower_menu, pidx);
        } else {
            start_optmenu(&game_menu, pidx);
            i = 0;
            while (1) {
                e = &game_menu.entries[i];
                if (e->desc == NULL) {
                    break;
                }
                switch (e->arg) {
#ifdef PLATFORM_PC
                case PC_SPECTATE_ITEM: {
                    s32 can = pc_spectate_menu(pidx);
                    e->desc = can >= 2 ? "Back to Play" : "Spectate";
                    e->sel = can == 1 || can == 2 ? 0 : -1;   /* grey: not now */
                    break;
                }
#endif
                case 0x26:
#ifdef PLATFORM_PC
                    /* not out of a secret level, and online the host gives a level up: then Yes is grey, only the program can be left */
                    pc_quitlevel_entries[1].sel = CurWorld == 0xC || net_guest() ? -1 : 0;
                    e->sel = 0;
#else
                    if (CurWorld == 0xC) {
                        e->sel = -1;
                    } else {
                        e->sel = 0;
                    }
#endif
                    break;
                }
                i++;
            }
        }
        AudioStopAll();
        break;
    }
    if (optmenu_active != 0) {
        AudioCursorSelect();
    }
    return optmenu_active;
}


static inline void NewTempBlitZ(s32 texidx, s32 x, s32 y, s32 w, s32 h, f32 z) {
    void *p = MBNewTempBlit(texidx, x, y, w, h);
    if (p != NULL) {
        MBBlitSetZ(p, z);
    }
}

void do_screenmenu(void) {
    char buf[64];
    s32 len = 0x10;
    s32 w = 2;
    f32 scale = 1.0f;
    s32 tex;

    tex = MBOX_FindTexture("AAAWHITE", 0);
    NewTempBlitZ(tex, 1, 1, len, w, scale);
    NewTempBlitZ(tex, 1, 1, w, len, scale);
    NewTempBlitZ(tex, 0x1FF - len, 1, len, w, scale);
    NewTempBlitZ(tex, 0x1FF - w, 1, w, len, scale);
    NewTempBlitZ(tex, 1, 0x17F - w, len, w, scale);
    NewTempBlitZ(tex, 1, 0x17F - len, w, len, scale);
    NewTempBlitZ(tex, 0x1FF - len, 0x17F - w, len, w, scale);
    NewTempBlitZ(tex, 0x1FF - w, 0x17F - len, w, len, scale);
    NewTempBlitZ(tex, 0x100 - len, 0xC0 - w / 2, len * 2, w, scale);
    NewTempBlitZ(tex, 0x100 - w / 2, 0xC0 - len, w, len * 2, scale);
    w = 0x20;
    NewTempBlitZ(button_u_tex, 0x100 - w / 2, 0x90, w, w, scale);
    NewTempBlitZ(button_l_tex, 0x100 - w - w / 2, 0xB0, w, w, scale);
    NewTempBlitZ(button_r_tex, 0x120 - w / 2, 0xB0, w, w, scale);
    NewTempBlitZ(button_d_tex, 0x100 - w / 2, 0xD0, w, w, scale);
}

#define CTL_RGB(d) ((u8)((s32 *)OPT_AT((d), 0xE4, optmenu_rgb_ctls))[2] | ((u8)((s32 *)OPT_AT((d), 0xE4, optmenu_rgb_ctls))[0] << 16 | (u8)((s32 *)OPT_AT((d), 0xE4, optmenu_rgb_ctls))[1] << 8))

void do_controlsmenu(OPTMENU *menu, s32 p) {
    u8 *d = (u8 *)audio_options_entries;
    s32 j;
    s32 c;
    s32 str;
    s32 w;
    s32 i;
    s32 h;
    CTLBLIT *s;
    CTLLABEL *t;
    s32 x;
    s32 y;
    u32 color;

    if (p >= 0) {
        c = control_style;
        for (i = 0; i < 3; i++) {
            s = &((CTLBLIT *)OPT_AT(d, 0x1DD8, opt_ctlblit))[i];
            MBBlitSetPos(s->win, s->x, s->y, -1.0f);
            MBBlitSetSize(s->win, s->w, s->h);
        }
        SetDrawStringScale(OPTCTL_SCALE);
        stringtext_dy = OPTCTL_DY;
        for (j = 0; j < 16; j++) {
            str = GetStringListMsg(3, c);
            w = StringTextWidth(str, j, OPTCTL_SCALE);
            h = StringTextHeight(str, j, -1, OPTCTL_SCALE);
            t = &((CTLLABEL *)OPT_AT(d, 0x1D18, ctl_label_pos))[j];
            if (t->type == 1) {
                x = -(t->x + 0x100);
            } else if (t->type == 2) {
                x = -(t->x + 0x100 - w / 2);
            } else {
                y = w / 2;
                y = t->x + y;
                x = -(y + 0x100);
            }
            y = t->y - h / 2;
            color = CTL_RGB(d);
            DrawStringText(x, y, OPTCTL_FONT, color, str, j);
        }
        RestoreDrawStringScale();
        stringtext_dy = 0;
    }
}

static inline void place_volume_slider(AUDIO_SLIDER *bar, OPTMENU *obj, OPTMENU_ENTRY *e, s32 t, s32 sel) {
    s32 x = t + OPTMENU_VOL_DY;
    position_audioslider(bar, obj->x, e->y + x, OPTAUDIO_VOL_WIDTH, OPTAUDIO_VOL_HEIGHT, sel);
}

void do_audiomenu(OPTMENU *menu) {
    s32 dh;
    u8 *base;
    s32 *p;
    s32 i;
    s32 sel;
    OPTMENU_ENTRY *e;
    s32 unused[1];

    base = (u8 *)tbuf;
    i = 0;
    dh = FontHeight(OPTMENU_FONT, menu->scale);
    p = (s32 *)(base + offsetof(OPTGLOBALS, prefs.mono_stereo));
    sfx_sound_count += vb_elapsed_menu;
    for (;;) {
        s32 off = i * sizeof(OPTMENU_ENTRY);
        e = (OPTMENU_ENTRY *)((u8 *)menu->entries + off);
        if ((uptr)e->desc == 0) {
            break;
        }
        sel = (i == menu->choice) ? 0 : 1;
        switch (e->arg) {
        case 23:
            place_volume_slider((AUDIO_SLIDER *)(base + offsetof(OPTGLOBALS, music_slider)), menu, e, dh, sel);
            break;
        case 24:
            place_volume_slider((AUDIO_SLIDER *)(base + offsetof(OPTGLOBALS, sfx_slider)), menu, e, dh, sel);
            break;
        case 25:
            e->set = *p + 1;
            e->sel = *p;
            break;
        }
        i++;
    }
}


static const char sFontParch[] = "FONT32_PARCH";

void position_audioslider(AUDIO_SLIDER *slider, s32 x, s32 y, s32 w, s32 h, s32 a) {
    s32 temp;
    s32 fillWidth;
    s32 alpha;
    s32 pos[2];

    temp = (w * slider->vol) / 255;
    fillWidth = temp;
    if (temp < 1) {
        fillWidth = 1;
    }
    MBBlitSetHide(slider->win[0], 0);
    MBBlitSetHide(slider->win[4], 0);
    MBBlitSetHide(slider->win[1], 0);
    MBBlitSetHide(slider->win[2], 0);
    MBBlitSetHide(slider->win[3], 0);
    MBBlitSetPos(slider->win[0], x + slider_dxl, y, -1.0f);
    MBBlitSetPos(slider->win[4], x + w + slider_dxr, y, -1.0f);
    MBBlitSetPos(slider->win[1], x, y + 0xB, -1.0f);
    MBBlitSetSize(slider->win[1], w, 0x20);
    MBBlitSetPos(slider->win[2], x, y + 0xF, -1.0f);
    MBBlitSetSize(slider->win[2], fillWidth, 0x20);
    MBBlitSetPos(slider->win[3], x + fillWidth - 0x14, y + 2, -1.0f);
    alpha = a * 100;
    MBBlitSetAlpha(slider->win[0], alpha);
    MBBlitSetAlpha(slider->win[4], alpha);
    MBBlitSetAlpha(slider->win[1], a * 150);
    MBBlitSetAlpha(slider->win[2], a * 160);
    MBBlitSetAlpha(slider->win[3], alpha);
}


void start_audioslider(AUDIO_SLIDER *slider) {
    slider->win[1] = MBOX_NewBlit("empty_bar", 0, 0);
    slider->win[2] = MBOX_NewBlit("pink_bar", 0, 0);
    slider->win[0] = MBOX_NewBlit("marker_left", 0, 0);
    slider->win[4] = MBOX_NewBlit("marker_right", 0, 0);
    slider->win[3] = MBOX_NewBlit("slider", 0, 0);
    MBBlitSetHide(slider->win[0], 1);
    MBBlitSetHide(slider->win[4], 1);
    MBBlitSetHide(slider->win[1], 1);
    MBBlitSetHide(slider->win[2], 1);
    MBBlitSetHide(slider->win[3], 1);
}


#ifdef PLATFORM_PC
/* ---- the mouse in OPTMENU menus (every options-style menu, the pause menus and the character select menus).
 * show_optmenu already records where each item was drawn (entry->y, entry->xend); hovering an item chooses it,
 * a click accepts it as A does, right click goes back as B does, the wheel moves as up/down do, and the button
 * hints under the menu can be clicked. The menu's own code still decides what each choice does. */
#include "../../../port/host/menu_pc.h"
int host_frame_number(void);
int pc_menulog(void);
void host_log(const char *fmt, ...);
s32 pc_sel_hint_hit(OPTMENU *menu, s32 mx, s32 my);
#define PC_MOUSE_NONE (-1000)
/* the menus drawn lately (several at once on the character select screen, one per player) */
static struct { OPTMENU *menu; s32 frame; s32 dh; } pc_shown[8];
static s32 pc_shown_dh;

static void pc_optmenu_shown(OPTMENU *menu, s32 dh) {
    s32 i, slot = 0;
    for (i = 0; i < 8; i++) {
        if (pc_shown[i].menu == menu) {
            slot = i;
            break;
        }
        if (pc_shown[i].frame < pc_shown[slot].frame) {
            slot = i;
        }
    }
    if (pc_menulog() && host_frame_number() - pc_shown[slot].frame > 1) { /* newly on screen: where its items are */
        s32 n, len;
        static char line[1024];
        len = snprintf(line, sizeof line, "menu \"%s\" mode %d x %d dh %d msgy %d flags %x:",
                       menu->title ? menu->title : "", menu->mode, menu->x, dh, menu->msgy, menu->flags);
        for (n = 0; menu->entries[n].desc != NULL && len < (s32)sizeof line - 80; n++) {
            len += snprintf(line + len, sizeof line - len, " [%.24s y %d xend %d]", menu->entries[n].desc,
                            menu->entries[n].y, menu->entries[n].xend);
        }
        host_log("%s\n", line);
    }
    pc_shown[slot].menu = menu;
    pc_shown[slot].frame = host_frame_number();
    pc_shown[slot].dh = dh;
}

/* drawn this frame or the last one: its item positions are current */
static s32 pc_optmenu_on_screen(OPTMENU *menu) {
    s32 i;
    for (i = 0; i < 8; i++) {
        if (pc_shown[i].menu == menu && host_frame_number() - pc_shown[i].frame <= 1) {
            pc_shown_dh = pc_shown[i].dh;
            return 1;
        }
    }
    return 0;
}

/* the item under the mouse, or -1 */
static s32 pc_optmenu_hit(OPTMENU *menu, s32 mx, s32 my) {
    s32 i, left, right, w;
    for (i = 0; menu->entries[i].desc != NULL; i++) {
        OPTMENU_ENTRY *e = &menu->entries[i];
        if (menu->x < 0) { /* centred on -x */
            w = e->xend - menu->x;
            left = -menu->x - w / 2;
            right = -menu->x + w / 2;
        } else {
            left = menu->x;
            right = e->xend;
        }
        if (right - left < 48) { /* short words (Yes, No) get a wider target */
            left -= (48 - (right - left)) / 2;
            right = left + 48;
        }
        if (my >= e->y - 2 && my < e->y + pc_shown_dh + 2 && mx >= left - 10 && mx <= right + 10) {
            return i;
        }
    }
    return -1;
}

/* the button hints under the menu (laid out as show_optmenu draws them): what clicking there does */
static s32 pc_optmenu_hint_hit(OPTMENU *menu, s32 mx, s32 my) {
    static const s32 bits[4] = {1, 4, 2, 8};
    s32 k, count = 0, step, bx = 0, bw, lw;
    s32 fl = menu->flags;
    const char *label;
    if (!(fl & 0xF) || menu->finish != 0) {
        return PC_MOUSE_NONE;
    }
    for (k = 0; k < 4; k++) {
        if (fl & (1 << k)) {
            count++;
        }
    }
    step = 0x200 / (count + 1);
    bw = 32.0f * msg_scale;
    if (my < menu->msgy - 2 || my > menu->msgy + bw + 2) {
        return PC_MOUSE_NONE;
    }
    for (k = 0; k < 4; k++) {
        if (!(fl & bits[k])) {
            continue;
        }
        bx += step;
        label = bits[k] == 1 ? "Back" : bits[k] == 4 ? "Change" : bits[k] == 8 ? "Center"
              : (fl & 0x102) == 0x102 ? "Accept" : "Select";
        lw = FontStringWidth(label, OPTMENU_FONT, msg_scale);
        if (mx > bx + lw / 2 + 4 || mx < bx - lw / 2 - 4 - bw * (bits[k] == 4 ? 2 : 1) - 4) {
            continue;
        }
        switch (bits[k]) {
        case 1:
            if (menu->flags & 0x800) {
                AudioMenuExit();
            }
            return -1;
        case 4: /* the L picture steps back, the R picture and the word step forward */
            return mx < bx - lw / 2 - 4 - bw ? 3 : 4;
        case 8:
            return 2;
        default:
            if (menu->entries[menu->choice].sel >= 0) {
                if (menu->flags & 0x400) {
                    AudioCursorSelect();
                }
                return menu->entries[menu->choice].arg;
            }
            AudioBuzzer();
            return 0;
        }
    }
    return PC_MOUSE_NONE;
}

/* the Audio page's volume bars (laid out as do_audiomenu and position_audioslider draw them): a press on a bar takes hold
 * of it and the volume follows the mouse until the button is let go, also off the bar; returns 1 while it is held */
static s32 pc_audio_mouse(OPTMENU *menu, const PcMouse *m) {
    s32 i, y, vol;
    if (m->lclick && m->inside) {
        for (i = 0; menu->entries[i].desc != NULL; i++) {
            y = menu->entries[i].y + pc_shown_dh + OPTMENU_VOL_DY;
            if ((menu->entries[i].arg == 23 || menu->entries[i].arg == 24) && m->y >= y + 2 && m->y < y + 0x30 &&
                m->x >= menu->x - 16 && m->x <= menu->x + OPTAUDIO_VOL_WIDTH + 16) {
                pc_audio_drag = menu->entries[i].arg;
                menu->choice = i;
            }
        }
    }
    if (!pc_audio_drag) {
        return 0;
    }
    vol = ClampInt(((m->x - menu->x) * 0xFF + OPTAUDIO_VOL_WIDTH / 2) / OPTAUDIO_VOL_WIDTH, 0, 0xFF);
    if (pc_audio_drag == 23 && (m->ldown || m->lclick)) {
        if (vol != OPTG.prefs.music_volume) {
            OPTG.music_slider.vol = OPTG.prefs.music_volume = vol;
            AudioSetVolMusic(vol);
            AudioTuneUpdateVol(0x80);
        }
    } else if (pc_audio_drag == 24 && (m->ldown || m->lclick)) {
        if (vol != OPTG.prefs.sfx_volume) {
            OPTG.sfx_slider.vol = OPTG.prefs.sfx_volume = vol;
            AudioSetVolSfx(vol);
        }
    } else {
        if (pc_audio_drag == 24) {   /* let go: how loud it is now */
            AudioVolSfx(1);
            sfx_sound_count = 0;
        }
        if (pc_menulog()) {
            host_log("audio: music %d sfx %d\n", OPTG.prefs.music_volume, OPTG.prefs.sfx_volume);
        }
        pc_audio_drag = 0;
    }
    return 1;
}

/* the bar on this line of a Graphics page, or NULL */
static s32 pc_bar_row(const OPTMENU *menu, s32 line) {
    s32 r = menu == &pc_gfx_display ? line : menu == &pc_gfx_picture ? PC_GFX_DISPLAY_ROWS + line : menu == &pc_gfx_arcade ? PC_GFX_ARCADE_AT + line : -1;
    return r >= 0 && r < PC_GFX_ROWS && pc_gfx_rows[r].step > 0 ? r : -1;
}
/* where the bars of a page are: between the value column and their numbers, with room for the horns at both ends. They are
 * the Audio page's bars (position_audioslider), made small enough for a line: 51 is how high those are */
#define PC_BAR_GAP 6
#define PC_BAR_SMALL(dh) ((dh) / 51.0f)
#define PC_BAR_HORN(dh) ((s32)(50 * PC_BAR_SMALL(dh)) + 1)
static void pc_bar_place(const OPTMENU *menu, s32 row, s32 *x, s32 *w) {
    char widest[32];
    s32 horn = PC_BAR_HORN(FontHeight(OPTMENU_FONT, menu->scale));
    *x = pc_value_column(menu) + horn - 6;
    strcpy(widest, pc_font_has('%') ? "400%" : "400");
    if (row == PC_GFX_RSCALE) {   /* a shorter bar: the resolution stands behind the percent */
        pc_rscale_value(400, widest, sizeof widest);
    }
    *w = PC_PAGE_RIGHT - FontStringWidth(widest, OPTMENU_FONT, menu->scale) - PC_BAR_GAP - horn - *x;
    if (*w < 40) {
        *w = 40;
    }
}
/* one of its pictures, placed finer than the page's whole points; alpha as MBBlitSetAlpha (0 is solid) */
static void pc_bar_part(const char *name, f32 x, f32 y, f32 w, f32 h, s32 alpha) {
    MBBlit *b;
    s32 tex = MBOX_FindTexture_Err(name, 0, -1);
    if (tex < 0) {
        return;
    }
    b = MBNewTempBlit(tex, x, y, 1, 1);
    b->x = x * pbg->blit_p->scale_x;
    b->y = y * pbg->blit_p->scale_y;
    b->width = w * pbg->blit_p->scale_x;
    b->height = h * pbg->blit_p->scale_y;
    b->prompt_player = PC_BLIT_UNDER_TEXT;
    MBBlitSetAlpha(b, alpha);
}
/* a: the line's own alpha, 0x80 is solid. The bars that are not chosen are see-through, as on the Audio page */
static void pc_bar_draw(const PcGfxRow *r, s32 x, s32 y, s32 w, s32 dh, s32 a, s32 chosen) {
    f32 k = PC_BAR_SMALL(dh), at = (f32)ClampInt(*r->field - r->lo, 0, r->hi - r->lo) * w / (r->hi - r->lo);
    s32 ends = 0xFF - (chosen ? 0xFF : 0xFF - 100) * a / 0x80, empty = 0xFF - (chosen ? 0xFF : 0xFF - 150) * a / 0x80,
        full = 0xFF - (chosen ? 0xFF : 0xFF - 160) * a / 0x80;
    if (r->lo < 100 && r->hi > 100) {   /* the original's look: a mark at 100%, above and below the bar */
        s32 mark = x + (100 - r->lo) * w / (r->hi - r->lo) - 1, top = 11 * k, end = 41 * k + 1;
        pc_on_quad(mark, y + 1, 2, top - 1, 0x3A1A08, a);
        pc_on_quad(mark, y + end, 2, dh - end, 0x3A1A08, a);
    }
    pc_bar_part("marker_left", x - 52 * k, y, 128 * k, 64 * k, ends);
    pc_bar_part("marker_right", x + w - 24 * k, y, 128 * k, 64 * k, ends);
    pc_bar_part("empty_bar", x, y + 11 * k, w, 32 * k, empty);
    if (at > 0) {
        pc_bar_part("pink_bar", x, y + 15 * k, at, 32 * k, full);
    }
    pc_bar_part("slider", x + at - 18 * k, y, 64 * k, 64 * k, ends);
}

/* a press on a bar takes hold of it and it follows the mouse until the button is let go, also off the bar; 1 while it is held */
static s32 pc_bar_mouse(OPTMENU *menu, const PcMouse *m) {
    s32 i, x, w, row, steps;
    const PcGfxRow *r;
    if (m->lclick && m->inside) {
        for (i = 0; menu->entries[i].desc != NULL; i++) {
            if (pc_bar_row(menu, i) < 0 || menu->entries[i].sel < 0 || m->y < menu->entries[i].y || m->y >= menu->entries[i].y + pc_shown_dh) {
                continue;
            }
            pc_bar_place(menu, pc_bar_row(menu, i), &x, &w);
            if (m->x >= x - 6 && m->x <= x + w + 6) {
                pc_bar_drag = i + 1;
                menu->choice = i;
            }
        }
    }
    if (pc_bar_drag == 0) {
        return 0;
    }
    row = pc_bar_row(menu, pc_bar_drag - 1);
    if (row < 0 || !(m->ldown || m->lclick)) {   /* let go */
        pc_bar_drag = 0;
        pc_bar_at = 0;
        return 1;
    }
    r = &pc_gfx_rows[row];
    pc_bar_place(menu, row, &x, &w);
    steps = (r->hi - r->lo) / r->step;
    pc_bar_put(row, r->lo + ClampInt(((m->x - x) * steps * 2 + w) / (w * 2), 0, steps) * r->step);
    return 1;
}

static s32 pc_optmenu_mouse(OPTMENU *menu, s32 changeok) {
    const PcMouse *m;
    s32 hit, start;

    pc_menu_owns_mouse();
    m = pc_mouse();
    if (!pc_optmenu_on_screen(menu) || full_screen_inventory_up) {
        return PC_MOUSE_NONE;
    }
    if (menu == &audio_options && changeok && pc_audio_mouse(menu, m)) {
        return 0;
    }
    if (changeok && pc_bar_mouse(menu, m)) {
        return 0;
    }
    if (menu == &pc_up_news && m->wheel != 0) {   /* it scrolls the notes */
        return m->wheel > 0 ? 7 : 8;
    }
    if (menu == &pc_view_menu && bind_view_busy()) {   /* the wheel and the buttons are being set */
        return PC_MOUSE_NONE;
    }
    if (m->wheel != 0 && menu->entries[0].desc != NULL) {
        if (!changeok) {
            return m->wheel > 0 ? 7 : 8;
        }
        start = menu->choice;
        do {
            menu->choice += m->wheel > 0 ? -1 : 1;
            if (menu->choice < 0) {
                menu->choice = menu->nentries - 1;
            }
            if (menu->choice >= menu->nentries) {
                menu->choice = 0;
            }
        } while (menu->choice != start && menu->entries[menu->choice].sel < 0);
        AudioCursorV();
        return 1;
    }
    if (m->rclick) {
        if (menu->flags & 0x800) {
            AudioMenuExit();
        }
        return -1;
    }
    if (!m->inside) {
        return PC_MOUSE_NONE;
    }
    hit = changeok ? pc_optmenu_hit(menu, m->x, m->y) : -1;
    if (hit >= 0 && (m->moved || m->lclick) && hit != menu->choice && menu->entries[hit].sel >= 0) {
        menu->choice = hit;
        if (!m->lclick) {
            AudioCursorV();
            return 1;
        }
    }
    if (m->lclick) {
        if (hit >= 0) {
            if (menu->entries[hit].sel >= 0) {
                if (menu->flags & 0x400) {
                    AudioCursorSelect();
                }
                return menu->entries[hit].arg;
            }
            AudioBuzzer();
            return 0;
        }
        if (changeok) {   /* the character menus draw their own Select and Back (select.c) */
            s32 r = pc_sel_hint_hit(menu, m->x, m->y);
            if (r < 0) {
                if (menu->flags & 0x800) {
                    AudioMenuExit();
                }
                return -1;
            }
            if (r == 2) {
                return 2;   /* as X does: delete this hero */
            }
            if (r == 3) {
                return 2002;   /* as Y does: rename this hero (select.c PC_FILE_RENAME) */
            }
            if (r > 0 && menu->entries[menu->choice].sel >= 0) {
                if (menu->flags & 0x400) {
                    AudioCursorSelect();
                }
                return menu->entries[menu->choice].arg;
            }
        }
        return pc_optmenu_hint_hit(menu, m->x, m->y);
    }
    return PC_MOUSE_NONE;
}
#endif

#ifdef PLATFORM_PC
/* the "Select" and "Back" hints: the mouse buttons instead of Enter and Esc from the mouse's use until a key or controller is
   pressed, wherever the pointer is (they flipped as it moved over the lines) */
static void pc_optmenu_accept_hint(OPTMENU *menu, s32 changeok) {
    s32 on = pc_mouse_hand() && !chat_typing();
    if (game_mode == 0x400B && menu->pidx >= 0 && menu->pidx != pc_pad_keyboard_player()) {
        return;   /* the hero pick has a menu for each player */
    }
    if (changeok) {   /* else the screen says it itself (hero pick, name entry, inventory) */
        pc_menu_click_accepts(on);
    }
    /* "Back": a right click anywhere. In the waiting room that of an added player is their own Back (pc_on_options) */
    pc_menu_click_backs(on && (menu->pidx < 0 || menu->pidx == pc_pad_keyboard_player()));
}
#endif

s32 do_optmenu(OPTMENU *menu, s32 changeok) {
    u32 held;
    u32 pressed;
    s32 n;
    s32 start;

    update_options_time();
    menu->timer += vb_elapsed_menu;
    if (menu->pidx >= 0) {
        held = PlayerControl[menu->pidx].edges;
        pressed = PlayerControl[menu->pidx].levels;
    } else {
        held = JoyAnyEdge;
        pressed = JoyAnyLevel;
    }
    if (menu->nentries == 0) {
        for (n = 0; menu->entries[n].desc != 0; n++) {
        }
        menu->nentries = n;
    }
    while (menu->entries[menu->choice].sel < 0) {
        menu->choice++;
    }
    if (menu->choice >= menu->nentries) {
        menu->choice = 0;
    }
    if (menu->pidx >= 0 && !(active_players & (1 << menu->pidx))) {
        optmenu_abortall = 1;
    } else if (menu->mode == 2) {
        if (held & 0x40000) {
            held |= 0x02000000;
        }
        optmenu_abortall = 0;
    } else if (menu->title != 0) {
        if (held & 0x40000) {
            optmenu_abortall = 1;
        }
    } else {
        optmenu_abortall = 0;
    }
    if (optmenu_abortall != 0) {
        return -2;
    }
#ifdef PLATFORM_PC
    {
        s32 r = pc_optmenu_mouse(menu, changeok);
        pc_optmenu_accept_hint(menu, changeok);
        if (r != PC_MOUSE_NONE) {
            return r;
        }
    }
#endif
    if (held & 0x02000000) {
        if (menu->entries[menu->choice].sel >= 0) {
            if (menu->flags & 0x400) {
                AudioCursorSelect();
            }
            return menu->entries[menu->choice].arg;
        }
        AudioBuzzer();
        return 0;
    }
    if (held & 0x08000000) {
        if (menu->flags & 0x800) {
            AudioMenuExit();
        }
        return -1;
    }
    if (held & 0x01000000) {
        return 2;
    }
    if (held & 0x10000003) {
        return 3;
    }
    if (held & 0x2000000C) {
        return 4;
    }
    if (changeok != 0 && menu->entries[0].desc != 0) {
        if (held & 0x800000C0) {
            start = menu->choice;
            do {
                menu->choice++;
                if (menu->choice >= menu->nentries) {
                    menu->choice = 0;
                }
            } while (menu->choice != start && menu->entries[menu->choice].sel < 0);
            AudioCursorV();
            return 1;
        }
        if (held & 0x40000030) {
            start = menu->choice;
            do {
                menu->choice--;
                if (menu->choice < 0) {
                    menu->choice = menu->nentries - 1;
                }
            } while (menu->choice != start && menu->entries[menu->choice].sel < 0);
            AudioCursorV();
            return 1;
        }
    } else {
        if (held & 0x40000030) {
            return 7;
        }
        if (held & 0x800000C0) {
            return 8;
        }
    }
    if (pressed & 0x10000003) {
        return 5;
    }
    if (pressed & 0x2000000C) {
        return 6;
    }
    if (pressed & 0x40000030) {
        return 9;
    }
    if (pressed & 0x800000C0) {
        return 10;
    }
    return 0;
}

#pragma push
/* View of the .data block from audio_options_entries to optmenu_rgb_text
 * (consecutive, as in symbols.txt): show_optmenu addresses the text colour
 * from the audio_options_entries base. */
typedef struct OPTCOLORS {
    OPTMENU_ENTRY audio_options_entries[4]; /* 0x00 */
    s32 titlemenu_rgb_off[3];               /* 0x90 */
    s32 titlemenu_rgb_on[3];                /* 0x9C */
    s32 titlemenu_rgb_hi[3];                /* 0xA8 */
    s32 optmenu_rgb_off[3];                 /* 0xB4 */
    s32 optmenu_rgb_on[3];                  /* 0xC0 */
    s32 optmenu_rgb_hi[3];                  /* 0xCC */
    s32 optmenu_rgb_text[3];                /* 0xD8 */
} OPTCOLORS;

#ifndef PLATFORM_PC
#define PACK_COLOR(c) ((((c)[0] & 0xFF) << 16) | (((c)[1] & 0xFF) << 8) | ((c)[2] & 0xFF))
#endif

static inline s32 PulseLerpR(s32 t, s32 range, s32 r) {
    s32 n = t * range - 1;
    return (r + n) / r;
}

static inline void SetTextSeq(MBTextMsg *obj, s32 seq) {
    if (seq != 0) {
        obj->seq = (s16)seq;
    }
}

static inline void DrawButtonText(s32 x, s32 y, u32 color, char *str, s32 seq) {
    MBTextMsg *obj;

    if (OPTMSG_SHADOW != 0) {
        DrawTextScaled(-(x + OPTMSG_SHADOW), y + OPTMSG_SHADOW, OPTMENU_FONT, 0, msg_scale, str);
    }
    obj = DrawTextScaled(-x, y, OPTMENU_FONT, color, msg_scale, str);
    SetTextSeq(obj, seq);
}

#ifdef PLATFORM_PC
#define PC_PAGE_TITLE 400    /* and its title is no wider than this */
static char *pc_line_name(const OPTMENU_ENTRY *entry, char *out, s32 size);
/* how much smaller a line has to be to end on the scroll (1: as it is) */
static f32 pc_line_fit(const OPTMENU *menu, const OPTMENU_ENTRY *entry) {
    if (menu->blit == NULL || menu->x <= 0 || menu->x >= PC_PAGE_RIGHT || entry->desc1 != NULL || strchr(entry->desc, '\t') != NULL) {
        return 1.0f;
    }
    return pc_fit_scale(entry->desc, OPTMENU_FONT, menu->scale, PC_PAGE_RIGHT - menu->x) / menu->scale;
}
#endif

#ifdef PLATFORM_PC
/* the name of a setting's line, without its value */
static char *pc_line_name(const OPTMENU_ENTRY *entry, char *out, s32 size) {
    const char *tab = strchr(entry->desc, '\t');
    s32 n = tab != NULL ? tab - entry->desc : (s32)strlen(entry->desc);
    if (n >= size) {
        n = size - 1;
    }
    memcpy(out, entry->desc, n);
    out[n] = 0;
    return out;
}
/* where the values stand on this page: past its longest name */
static s32 pc_value_column(const OPTMENU *menu) {
    char name[72];
    s32 i, w = 0, k;
    for (i = 0; menu->entries[i].desc != NULL; i++) {
        if (strchr(menu->entries[i].desc, '\t') != NULL) {
            k = FontStringWidth(pc_line_name(&menu->entries[i], name, sizeof name), OPTMENU_FONT, menu->scale);
            w = k > w ? k : w;
        }
    }
    return menu->x + w + 18;
}
#endif

/* needs opt_propagation off: without it show_optmenu's frame grows from 216 to 256 bytes, operands of several adds swap and the packed text colours trade registers (r25/r26) ; no pragma-free source found */
#pragma opt_propagation off
void show_optmenu(OPTMENU *menu) {
    PBGLOBAL *pbg_p = (PBGLOBAL *)((u8 *)pbg);
#ifdef PLATFORM_PC /* the colour arrays are separate objects on PC: read the one used directly */
    struct { s32 optmenu_rgb_text[3]; } colors_pc, *colors = &colors_pc;
    colors_pc.optmenu_rgb_text[0] = optmenu_rgb_text[0];
    colors_pc.optmenu_rgb_text[1] = optmenu_rgb_text[1];
    colors_pc.optmenu_rgb_text[2] = optmenu_rgb_text[2];
#else
    OPTCOLORS *colors = (OPTCOLORS *)audio_options_entries;
#endif
    s32 idx = 0;
    s32 choice;
    s32 texidx = 0;
    s32 alttex = 0;
    s32 sel = 0;
    s32 alpha = 0;
    s32 y;
    s32 oldflags;
    s32 dh;
    s32 baseZ;

    if (menu->icon != NULL) {
        MBTreeClearFlags(menu->icon, 2, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetHide(menu->burn, 0);
    }
    if (menu->blit != NULL) {
        MBBlitSetHide(menu->blit, 0);
    }
    if (menu->flags & 0x40) {
        alttex = MBOX_FindTexture(sFontParch, 0);
    }
#ifdef PLATFORM_PC
    if (menu->finish != 0 && menu->entries == pc_on_entries) {
        return;   /* the Online pages share their lines: they are the page's by now that opened over this one */
    }
#endif
    if (menu->flags & 0x20) {
        if (menu->finish != 0) {
            alpha = menu->finish * 0xFF / OPTMENU_FINISH_FRAMES;
        } else if (menu->timer < OPTMENU_FINISH_FRAMES) {
            alpha = (OPTMENU_FINISH_FRAMES - menu->timer) * 0xFF / OPTMENU_FINISH_FRAMES;
        }
    } else if (menu->finish != 0) {
        return;
    }
    baseZ = menu->texidx;
    if (baseZ != 0) {
        s32 step;

        if (menu->finish != 0) {
            step = 6 - menu->finish * 6 / OPTMENU_FINISH_FRAMES;
        } else {
            step = (menu->timer - 10) / 2;
        }
        if (step < 0) {
            texidx = baseZ;
        } else if (step < 6) {
            texidx = baseZ + step;
        }
    }
    if (menu->title != NULL && menu->blit != NULL) {
        s32 tx = -(menu->blitx + menu->blitw / 2);
        s32 ty = menu->blity + OPTMENU_MARGIN_TITLE;
        MBTextMsg *obj;
        u32 c;
#ifdef PLATFORM_PC
        f32 titlescale = pc_fit_scale(menu->title, OPTMENU_FONT, menu->titlescale, PC_PAGE_TITLE);
        ty += (s32)(FontHeight(OPTMENU_FONT, menu->titlescale) - FontHeight(OPTMENU_FONT, titlescale)) / 2;
#else
#define titlescale menu->titlescale
#endif

        if (OPTMENU_SHADOW != 0) {
            DrawTextScaled(tx + OPTMENU_SHADOW, ty + OPTMENU_SHADOW, OPTMENU_FONT, 0, titlescale, menu->title);
        }
        c = PACK_COLOR(colors->optmenu_rgb_text);
        obj = DrawTextScaled(tx, ty, OPTMENU_FONT, c, titlescale, menu->title);
#ifndef PLATFORM_PC
#undef titlescale
#endif
        SetTextSeq(obj, alttex);
    }
    if (menu->flags & 0x200) {
        alttex = 0;
    }
    oldflags = MBSetFontFlags(0);
    y = menu->y;
    dh = FontHeight(OPTMENU_FONT, menu->scale);
    MBSetFont(OPTMENU_FONT);
    choice = menu->choice;
    while (1) {
        s32 ta = alpha;
        s32 tflags = menu->flags;
        OPTMENU_ENTRY *entry = &menu->entries[idx];
        s32 ttexidx;
        s32 talttex;
        f32 scale;
        s32 hilite;
        s32 rgb[3];
        s32 drgb[3];
        s32 j;
        s32 x;
        s32 tm;
        char *str;
        MBTextMsg *obj;
#ifdef PLATFORM_PC
        f32 fit;
        char name[72];
        const char *value;
        s32 typing;
#endif

        if (entry->desc == NULL) {
            break;
        }
#ifdef PLATFORM_PC
        value = strchr(entry->desc, '\t');
#endif
        ttexidx = texidx;
        scale = menu->scale;
        talttex = alttex;
        hilite = 0;
        if (entry->sel < 0 && alpha < 0x80) {
            ta = 0x80;
#ifdef PLATFORM_PC
            if (menu->entries == pc_on_entries && entry->color != 0) {
                ta = alpha;   /* in a dark window the line's own colour says what it is */
            }
#endif
        }
        MBSetFontFlags(0);
        if (idx == choice && entry->sel >= 0) {
            s32 r = OPTMENU_FADE;
            s32 period = r * 2;
            s32 m = (tm = menu->timer) % (OPTMENU_FADE_HOLD + period);
            s32 frac = m;

            hilite = 1;
            if (m > period) {
                frac = 0;
            } else if (frac > r) {
                frac = period - frac;
            }
            m == 2;
            if (optmenu_choice_twice != 0) {
                ta += 0x7F - PulseLerpR(frac, 0xFF, r) / 2;
                if (ta > 0xFF) {
                    ta = 0xFF;
                }
                if (hilite_tex > 0) {
                    ttexidx = hilite_tex;
                }
                talttex = 0;
                for (j = 0; j < 3; j++) {
                    rgb[j] = menu->rgb_hi[j];
                }
                MBSetFontFlags(0x4000);
            } else {
                for (j = 0; j < 3; j++) {
                    s32 from = menu->rgb_on[j];
                    s32 n;

                    drgb[j] = menu->rgb_hi[j] - from;
                    n = frac * drgb[j] - 1;
                    rgb[j] = from + (r + n) / r;
                    rgb[j] = rgb[j] < 0 ? 0 : rgb[j] > 0xFF ? 0xFF : rgb[j];
                }
                talttex = 0;
                scale *= menu->scale * (1.0 + hilite_scale * ((f32)frac / (f32)r));
            }
            tflags &= ~0x200;
        } else if (-1 - idx == choice && sel == entry->sel) {
            for (j = 0; j < 3; j++) {
                rgb[j] = menu->rgb_on[j];
            }
            talttex = 0;
        } else {
            for (j = 0; j < 3; j++) {
                if (alttex != 0 && texidx == 0) {
                    rgb[j] = 0xFF;
                } else {
                    rgb[j] = menu->rgb_off[j];
                }
            }
#ifdef PLATFORM_PC
            if (menu->entries == pc_on_entries && entry->color != 0) {   /* a line in the match list's dark window */
                talttex = 0;
                rgb[0] = entry->color >> 16 & 0xFF;
                rgb[1] = entry->color >> 8 & 0xFF;
                rgb[2] = entry->color & 0xFF;
            }
#endif
        }
        if ((talttex == 0 || ttexidx != 0) && (tflags & 0x200)) {
            tflags = entry->color;
        } else {
            tflags = PACK_COLOR(rgb);
        }
        MBSetFontAlpha(ta);
        MBSetFontColor(tflags);
#ifdef PLATFORM_PC
        fit = pc_line_fit(menu, entry);
        MBSetFont(OPTMENU_FONT);
        scale *= fit;
        MBSetFontScale(scale, scale);
        MBSetFontScaleSpace(menu->scale * fit, menu->scale * fit);
#else
        MBSetFontScale(scale, scale);
        MBSetFontScaleSpace(menu->scale, menu->scale);
#endif
        if (sel != 0 || (hilite && entry->sel > 0)) {
            x = menu->x + FontStringWidth(entry->desc, OPTMENU_FONT, menu->scale);
            x += FontStringWidth(" ~ ", OPTMENU_FONT, menu->scale);
            str = entry->desc1;
        } else {
            x = menu->x;
            str = entry->desc;
        }
#ifdef PLATFORM_PC
        if (value != NULL) {
            str = pc_line_name(entry, name, sizeof name);
        }
        if (entry->set > 0 && entry->set == sel + 1 && idx != choice && -1 - idx != choice) {
            MBSetFontColor(PC_VALUE_INK);   /* the ticked choice (Audio, Compass); without the burnt letters' brown */
            talttex = 0;
        }
        obj = (void *)MBDrawText(x, y + (s32)((1.0f - fit) * dh / 2), str);
#else
        obj = (void *)MBDrawText(x, y, str);
#endif
#ifdef PLATFORM_PC
        if (obj == NULL) {   /* below the screen, or too much text: the line is not shown */
        } else
#endif
        if (ttexidx != 0) {
            obj->seq = (s16)ttexidx;
        } else if (talttex != 0) {
            obj->seq = (s16)talttex;
        }
#ifdef PLATFORM_PC
        x += FontStringWidth(str, OPTMENU_FONT, menu->scale * fit);
        typing = pc_edit.text != NULL && menu->entries == pc_on_entries && idx == pc_edit.line;
        if (value != NULL && (value[1] != 0 || typing)) {
            MBTextMsg *vobj;
            f32 vfit = 1.0f;
            s32 cursor = 0, wide;
            x = pc_value_column(menu);
            value++;
            if (!typing && pc_bar_row(menu, idx) >= 0) {
                s32 room, on = idx == choice || -1 - idx == choice;
                pc_bar_place(menu, pc_bar_row(menu, idx), &x, &room);
                pc_bar_draw(&pc_gfx_rows[pc_bar_row(menu, idx)], x, y, room, dh, 0x80 * (0xFF - ClampInt(on ? alpha : ta, 0, 0xFF)) / 0xFF, on);
                x += room + PC_BAR_HORN(dh) + PC_BAR_GAP;
            }
            if (typing) {   /* keeps its size and place: what is too long scrolls */
                cursor = FontStringWidth((char *)pc_edit_cursor(), OPTMENU_FONT, menu->scale);
                value += pc_edit_from(value, menu->scale, PC_PAGE_RIGHT - x - cursor);
            } else {
                vfit = pc_fit_scale(value, OPTMENU_FONT, menu->scale, PC_PAGE_RIGHT - x) / menu->scale;
            }
            wide = FontStringWidth((char *)value, OPTMENU_FONT, menu->scale * vfit);
            if (idx != choice && -1 - idx != choice) {
                MBSetFontColor(PC_VALUE_INK);
            }
            MBSetFontScale(scale * vfit, scale * vfit);
            MBSetFontScaleSpace(menu->scale * vfit, menu->scale * vfit);
            vobj = (void *)MBDrawText(x, y + (s32)((1.0f - vfit) * dh / 2), (char *)value);
            if (vobj != NULL && ttexidx != 0) {
                vobj->seq = (s16)ttexidx;
            }
            if (typing && (host_frame_number() / 12) % 2 == 0) {   /* apart from the text, so its blinking moves nothing */
                vobj = (void *)MBDrawText(x + wide, y, pc_edit_cursor());
                if (vobj != NULL && ttexidx != 0) {
                    vobj->seq = (s16)ttexidx;
                }
            }
            x += wide + cursor;
        }
#else
        x += FontStringWidth(str, OPTMENU_FONT, menu->scale);
#endif
        if (entry->set > 0 && entry->set == sel + 1) {
            obj = (void *)MBDrawText(x, y, " ~");
            x += FontStringWidth(" ~", OPTMENU_FONT, menu->scale);
#ifdef PLATFORM_PC
            if (obj == NULL) {
            } else
#endif
            if (ttexidx != 0) {
                obj->seq = (s16)ttexidx;
            } else if (talttex != 0) {
                obj->seq = (s16)talttex;
            }
        }
        entry->y = y;
        entry->xend = x;
        MBSetFontAlpha(0);
        if (idx == choice && optmenu_choice_twice != 0) {
            choice = -1 - choice;
        } else if (entry->desc1 != NULL && sel == 0) {
            sel = 1;
        } else {
            if (obj != NULL) {
                y = dh + entry->dy + y;
            }
            sel = 0;
            idx++;
        }
    }
    MBSetFontScale(1.0f, 1.0f);
    MBSetFontFlags(oldflags);
#ifdef PLATFORM_PC
    pc_optmenu_shown(menu, dh);
#endif
    if (menu->flags & 0x10) {
        s32 player = menu->pidx;

        if (player >= 0) {
            s32 px = player * 100 + 0x6A;
            s32 py = menu->blity + OPTMENU_MARGIN_PLAYER;
            MBTextMsg *obj;

            sprintf(tbuf, "Player %d", player + 1);
            obj = DrawTextScaled(-px, py, OPTMENU_FONT, PackColor(colors->optmenu_rgb_text), optplyr_scale, tbuf);
            SetTextSeq(obj, alttex);
        }
    }
    if (menu->icon != NULL) {
        f32 dpitch = (menu->choice & 1) ? 3.141592654 : 0.0;
        s32 mx = menu->x;
        s32 my;
        s32 oy;
        s32 dy;
        f32 gap1[3];
        f32 pos[4];
        f32 gap2[5];

        if (mx < 0) {
            mx = -(mx + menu->width / 2);
        }
        my = dh / 2 + menu->entries[menu->choice].y;
        if (!menu->icont) {
            oy = menu->icony;
            if (my != oy) {
                menu->icont = 1;
                my = oy;
            }
        } else if (menu->icont < OPTMENU_ICON_TIME) {
            menu->icont += vb_elapsed_menu;
            dy = my - menu->icony;
            my = menu->icony + dy * menu->icont / OPTMENU_ICON_TIME;
            dpitch += 3.141592654 * menu->icont / OPTMENU_ICON_TIME;
        } else {
            menu->icony = my;
            menu->icont = 0;
        }
        pos[0] = mx + menu->icondx;
        pos[1] = my;
        pos[2] = optmenu_icon_z;
        MBScreenToWorld(menu->icon->mat[3], pos);
        menu->icon->scale[2] = menu->icon->scale[1] = menu->icon->scale[0] = menu->iconscale;
        CopyMat3(pbg_p->cwin_p->icamera[0], (f32 *)menu->icon);
        {
            f32 a = dpitch;
            PitchMat3((f32 *)menu->icon, a);
        }
        AnimateATree(&menu->icontree, 0, 0);
    }
    if (menu->burn != NULL) {
        MBBlitSetTex(menu->burn, (u32)menu->burntex, (menu->timer >> 3) % 5);
    }
    if ((menu->flags & 0xF) && menu->finish == 0) {
        s32 step;
        s32 bx;
        s32 k;
        s32 count = 0;
        char *label;
        s32 ix;
        s32 color;
        s32 by;
        s32 bh;
        s32 bw;
        OPTMENU *nv;
        s32 big;
        s32 fl;

        fl = menu->flags;
        for (k = 0; k < 4; k++) {
            if (fl & (1 << k)) {
                count++;
            }
        }
        color = count + 1;
        big = 0x200;
        step = big / color;
        bw = 32.0f * msg_scale;
        bh = 32.0f * msg_scale;
        nv = menu;
        by = nv->msgy;
        color = PACK_COLOR(colors->optmenu_rgb_text);
        bx = 0;
        if (fl & 1) {
            bx += step;
            DrawButtonText(bx, by, color, "Back", alttex);
            ix = bx - FontStringWidth("Back", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_tri_tex, ix, by, bw, bh);
        }
        if (menu->flags & 4) {
            bx += step;
            DrawButtonText(bx, by, color, "Change", alttex);
            ix = bx - FontStringWidth("Change", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_l_tex, ix - bw, by, bw, bh);
            MBNewTempBlit(button_r_tex, ix, by, bw, bh);
        }
        if (menu->flags & 2) {
            label = (menu->flags & 0x102) == 0x102 ? "Accept" : "Select";
            bx += step;
            DrawButtonText(bx, by, color, label, alttex);
            ix = bx - FontStringWidth(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_x_tex, ix, by, bw, bh);
        }
        if (menu->flags & 8) {
            label = "Center";
            bx += step;
            DrawButtonText(bx, by, color, label, alttex);
            ix = bx - FontStringWidth(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_o_tex, ix, by, bw, bh);
        }
    }
}
#pragma pop

/* same as remove_optmenu */
inline void remove_optmenuCopy(OPTMENU *menu) {
    AtreeDelete(&menu->icontree);
    if (menu->icon != NULL) {
        menu->icon = (void *)MBRemoveNode(menu->icon, 1);
    }
    if (menu->blit != NULL) {
        menu->blit = MBRemoveBlit(menu->blit);
    }
    if (menu->burn != NULL) {
        menu->burn = MBRemoveBlit(menu->burn);
    }
    menu->active = 0;
    menu->finish = 0;
}

void end_optmenu(s32 dlevel, s32 now) {
    OPTMENU *obj;
    s32 release = 1;
    OPTMENU *top;
    s32 i;
    void *ret;

    if (options_level < 0 || options_stack[options_level] == NULL) {
        FatalErrorC("end_optmenu called with bad options_level", 0x800000);
    }
    if (now < 0) {
        for (i = 0; i < options_level; i++) {
            if (options_stack[i] != NULL) {
                remove_optmenuCopy(options_stack[i]);
            }
        }
        options_stack[0] = options_stack[options_level];
        options_level = 0;
    }
    obj = options_stack[options_level];
    AtreeDelete(&obj->icontree);
    if (obj->icon != NULL) {
        obj->icon = (void *)MBRemoveNode(obj->icon, 1);
    }
    if (obj->burn != NULL) {
        obj->burn = MBRemoveBlit(obj->burn);
    }
    if (now <= 0 && (obj->flags & 0x20)) {
        obj->finish = 1;
    } else {
        remove_optmenuCopy(obj);
    }
    if (dlevel < 0) {
        options_level--;
        top = options_stack[options_level];
        if (options_level >= 0) {
            optmenu_active = top->mode;
        } else {
            optmenu_active = 1;
        }
        if (now <= 0 && obj->blit != NULL &&
            (now < 0 || options_level < 0 || top->blitdesc == 0)) {
            ret = StartFireScroll(obj->blitdesc, -1, obj->blitx, obj->blity, obj->blitw, obj->blith, 0, 0.0f);
            MBBlitOrder(ret, obj->blit);
            release = 0;
        }
    }
    if (release && obj->blit != NULL) {
        obj->blit = MBRemoveBlit(obj->blit);
    }
}


static inline s32 reset_options_stack(void) {
    s32 i;
    if (optmenu_active == 1) {
        optmenu_active = 0;
        for (i = 0; i < 4; i++) {
            options_stack[i] = NULL;
        }
    }
    return 0;
}

s32 finish_optmenu(OPTMENU *menu, s32 now) {
    if (menu->active == 0 || menu->finish == 0) {
        return reset_options_stack();
    }
    menu->finish += vb_elapsed_menu;
    if (menu->finish > OPTMENU_FINISH_FRAMES || now != 0) {
        AtreeDelete(&menu->icontree);
        if (menu->icon != NULL) {
            menu->icon = (void *)MBRemoveNode(menu->icon, 1);
        }
        if (menu->blit != NULL) {
            menu->blit = MBRemoveBlit(menu->blit);
        }
        if (menu->burn != NULL) {
            menu->burn = MBRemoveBlit(menu->burn);
        }
        menu->active = 0;
        menu->finish = 0;
        {
            s32 ret = reset_options_stack();
            return ret;
        }
    }
    show_optmenu(menu);
    return 1;
}

void remove_optmenu(OPTMENU *menu) {
    AtreeDelete(&menu->icontree);
    if (menu->icon != NULL) {
        menu->icon = (void *)MBRemoveNode(menu->icon, 1);
    }
    if (menu->blit != NULL) {
        menu->blit = MBRemoveBlit(menu->blit);
    }
    if (menu->burn != NULL) {
        menu->burn = MBRemoveBlit(menu->burn);
    }
    menu->active = 0;
    menu->finish = 0;
}


void end_all_optmenus(void) {
    while (options_level >= 0) {
        end_optmenu(-1, 1);
    }
}


void start_optmenu(OPTMENU *menu, s32 pidx) {
    ClearAllPlayerControls(2);
    if (menu != NULL) {
        if (options_level >= 0) {
            end_optmenu(1, 0);
        }
        options_level++;
    } else {
        end_optmenu(-1, 0);
        if (options_level >= 0) {
            menu = options_stack[options_level];
        } else {
            return;
        }
    }
    if (options_level >= 4) {
        FatalErrorC("OPTONS_MAXLEVEL EXCEEDED MAX", 0x800000);
    }
    options_stack[options_level] = menu;
    optmenu_active = menu->mode;
    start_optmenu_nostack(menu, pidx);
    menu->active = options_level + 1;
}


static inline s32 optmenu_line_height(OPTMENU *obj) {
    return FontHeight(OPTMENU_FONT, obj->scale);
}

void start_optmenu_nostack(OPTMENU *menu, s32 pidx) {
    s32 total = 0;
    s32 i;
    s32 h;
    s32 w;
    s32 max;
    s32 n;

    if (pidx >= -1) {
        menu->pidx = pidx;
    }
    menu->texidx = (menu->flags & 0x80) ? MBOX_FindTexture("FONT32GAR0", 0) : 0;
    if (menu->nentries == 0) {
        for (n = 0; menu->entries[n].desc != 0; n++) {
        }
        menu->nentries = n;
    }
    if (menu->icondesc != 0) {
        menu->icon = (void *)MBNewNode(0, 0, 0);
        MBTreeSetFlags(menu->icon, 8, 0);
        menu->icontree.root = AtreeInit(AtreeMatch(powerup_anim, "ICON_ARROW", 0), &menu->icontree, 0, 0);
        if (menu->icontree.root != NULL && menu->icontree.root->node != NULL) {
            MBNodeSetParent(menu->icontree.root->node, menu->icon);
        }
    } else {
        menu->icon = NULL;
    }
    if (menu->icon != NULL) {
        menu->icon->scale[0] = 1.0f;
        menu->icon->scale[1] = 1.0f;
        menu->icon->scale[2] = 1.0f;
    }
    menu->icony = 0;
    menu->icont = OPTMENU_ICON_TIME;
    menu->active = -1;
    menu->finish = 0;
    menu->timer = 0;
    if (menu->height <= 0) {
        h = optmenu_line_height(menu);
        for (i = 0; i < menu->nentries; i++) {
            total += menu->entries[i].dy + h;
        }
        menu->height = total;
    }
    if (menu->width <= 0) {
        max = 0;
        MBSetFont(OPTMENU_FONT);
        MBSetFontScaleSpace(menu->scale, menu->scale);
        for (i = 0; i < menu->nentries; i++) {
            w = MBFontStringWidth(menu->entries[i].desc);
            if (w > max) {
                max = w;
            }
        }
        MBSetFontScaleSpace(1.0f, 1.0f);
        menu->width = max;
    }
    if (menu->y == -1) {
        menu->y = 0xC0 - menu->height / 2;
    } else if (menu->y < 0) {
        menu->y = -(menu->y + menu->height / 2);
    }
    if (menu->blitdesc != 0) {
        if (menu->blitw < 0) {
            menu->blitw = menu->width + OPTMENU_MARGIN_X * 2;
        }
        if (menu->blith < 0) {
            menu->blith = menu->height + OPTMENU_MARGIN_Y * 2;
        }
        if (menu->blitx < 0) {
            menu->blitx = 0x100 - menu->blitw / 2;
        }
        if (menu->blity < 0) {
            menu->blity = 0xC0 - menu->blith / 2;
        }
        menu->blit = MBOX_NewBlitSized(menu->blitdesc, menu->blitx, menu->blity, menu->blitw, menu->blith);
        MBBlitSetZ(menu->blit, OPTMENU_SCROLLZ);
    } else {
        menu->blit = 0;
    }
    if (menu->burndesc != 0) {
        menu->burn = MBOX_NewBlitSized(menu->burndesc, menu->burnx, menu->burny, menu->burnw, menu->burnh);
        menu->burntex = MBBlitGetTex(menu->burn);
        MBBlitSetZ(menu->blit, OPTMENU_SCROLLZ - 1.0);
    } else {
        menu->burn = 0;
    }
}

void next_rune_hint(s32 arg)
{
  s32 ret = 0;
  s32 i;
  s32 k;
  s32 id;
  s32 mask;
  Player *base;
  Player *p;
  if (arg == 0)
  {
    k = -1;
    rune_hint_index = k;
    rune_hint_num = 0;
    return;
  }
  k = rune_hint_index + 1;
  for (;;)
  {
    if (k >= 13)
    {
      k %= 13;
      rune_hint_num = 1;
    }
    for (i = k; i < 13; i++)
    {
      id = rune_idx_table[i] - 1;
      if ((rune_hint_num != 0) || (PlayerHasRune(-1, id) == 0))
      {
        break;
      }
    }

    if (i == 13)
    {
      if (rune_hint_num > 1)
      {
        rune_hint_num = 1;
        rune_hint_index = 0;
        break;
      }
      rune_hint_num++;
      k = 1;
    }
    else
    {
      rune_hint_index = i;
      break;
    }
  }

  id = rune_idx_table[rune_hint_index];
  base = players;
  mask = (unsigned long long) (1 << (--id));
  for (i = 0; i < MAX_PLAYERS; i++)
  {
    p = &base[i];
    if ((ret == 0) && (p->save.stuff[p->character].rune_attempt1 & mask))
    {
      ret = 1;
    }
    if (p->save.stuff[p->character].rune_attempt2 & mask)
    {
      ret = 2;
    }
  }

  rune_hint_pass = ret + 1;
}

void next_legend_hint(s32 arg) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg == 0) {
        legend_hint_index = 0;
        legend_hint_num = 0;
        return;
    }
    next = legend_hint_index + 1;
retry:
    if (next >= 10) {
        next %= 10;
        legend_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 10; i++) {
        id = WorldOrder[i];
        if (WorldOpen(id) != 0 && (legend_hint_num != 0 || PlayerHasLegendItem(-1, id) == 0)) {
            break;
        }
    }
    if (i == 10) {
        if (legend_hint_num > 1) {
            legend_hint_num = 1;
            legend_hint_index = 1;
        } else {
            legend_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        legend_hint_index = i;
    }
    for (j = 0; j < MAX_PLAYERS; j++) {
        Player *p = &players[j];
        s32 mask = (long long)(1 << (id = WorldOrder[legend_hint_index]));
        if (result == 0 && (p->save.stuff[p->character].legend_attempt1 & mask)) {
            result = 1;
        }
        if (p->save.stuff[p->character].legend_attempt2 & mask) {
            result = 2;
        }
    }
    legend_hint_pass = result + 1;
}

void next_boss_hint(s32 arg) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg == 0) {
        boss_hint_index = 0;
        boss_hint_num = 0;
        return;
    }
    next = boss_hint_index + 1;
retry:
    if (next >= 11) {
        next %= 11;
        boss_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 11; i++) {
        id = WorldOrder[i];
        if (WorldOpen(id) != 0 && (boss_hint_num != 0 || PlayerHasShard(-1, id) == 0)) {
            break;
        }
    }
    if (i == 11) {
        if (boss_hint_num > 1) {
            boss_hint_num = 1;
            boss_hint_index = 1;
        } else {
            boss_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        boss_hint_index = i;
    }
    for (j = 0; j < MAX_PLAYERS; j++) {
        Player *p = &players[j];
        s32 mask = (long long)(1 << (id = WorldOrder[boss_hint_index]));
        if (result == 0 && (p->save.stuff[p->character].boss_attempt1 & mask)) {
            result = 1;
        }
        if (p->save.stuff[p->character].boss_attempt2 & mask) {
            result = 2;
        }
    }
    boss_hint_pass = result + 1;
}


void next_general_hint(s32 arg) {
    s32 count;

    if (arg == 0) {
        general_hint_index = -1;
        general_hint_num = -1;
        return;
    }
    for (;;) {
        if (general_hint_index < 0) {
            general_hint_index = 3;
        }
        while (general_hint_index > 0 && !AnyPlayerHasAllGargItems(general_hint_index - 1)) {
            general_hint_num = -1;
            general_hint_index--;
        }
        general_hint_num++;
        count = ScrollTextListNum(1, 3, general_hint_index);
        if (general_hint_num < count) {
            return;
        }
        general_hint_num = -1;
        general_hint_index--;
    }
}

void OptionsSetup(void) {
    AudioSetVolMusic(OPTG.prefs.music_volume);
    AudioSetVolSfx(OPTG.prefs.sfx_volume);
    AudioSetStereo(OPTG.prefs.mono_stereo);
    pbScreenSetAdjust(OPTG.prefs.screen_dx, OPTG.prefs.screen_dy);
}

void init_prefs(void) {
    OPTG.prefs.mono_stereo = 1;
    OPTG.prefs.sfx_volume = 0x80;
    OPTG.prefs.music_volume = 0x80;
    OPTG.prefs.screen_dx = 0;
    OPTG.prefs.screen_dy = 0;
    OPTG.prefs.difficulty = 1;
    OPTG.prefs.compass = 0;
    OPTG.prefs.multiplayer = 0;
#ifdef PLATFORM_PC
    pc_prefs_apply(&GamePrefs);
#endif
}
