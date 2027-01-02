/* Graphics settings: graphics.ini beside the program, shared with the Gauntlet Launcher.
 * [Graphics] keys, all whole numbers (see settings.c for ranges):
 *   DisplayMode    0 windowed, 1 fullscreen (borderless)
 *   ResolutionWidth/ResolutionHeight  fullscreen: the resolution the monitor is set to while the game is in front; 0 (default) the
 *                  monitor's own. One the monitor doesn't have counts as 0. Windows only, elsewhere it stays the monitor's own
 *   Monitor        0 the main monitor, 1.. a monitor by number
 *   WindowWidth/WindowHeight  the window's inside size at start
 *   ScaleMode      0 fit 4:3, 1 whole-number steps (pixel perfect), 2 stretch to the window
 *   UpscaleFilter  0 smooth, 1 sharp (nearest)
 *   RenderScale    percent of the on-screen picture the game is drawn at (25-400; above 100 = supersampling)
 *   MSAA           0, 2, 4 or 8 samples
 *   TextureFilter  0 original (as the GameCube), 1 smooth (bilinear), 2 smooth with mipmaps (trilinear)
 *   Anisotropy     1, 2, 4, 8 or 16 (with TextureFilter 2)
 *   SharpText      "HQ Interface": 1 the HQ art (hdart.c) and sharpened font pages, 0 the original glyphs and pictures
 *   HDAssetsFolder a path (UTF-8), read by hdart.c only: where the HQ art is; missing or empty: "HQ Assets" (or the older "HD Assets") beside the program
 *   VSync          0 off, 1 on (default since 1.1.0)
 *   Brightness, Contrast, Saturation  percent (100 = original)
 *   Gamma          percent (100 = original; 120 = brighter mid-tones)
 *   ShowFPS        1: frames per second in the picture's upper right corner
 *   FrameRate      30 (the original), 60, 90, 120, 144, 165, 240, ... 0 unlimited or -1 the screen's own; above 30 the game keeps its
 *                  30 Hz timing and the screen shows blended in-between pictures
 *   Cursor         the gauntlet pointer's finish: 0 steel, 1 gilded, 2 blackened, 3 painted
 *   Arcade         the picture is on a tube (arcade.h): 1 a cabinet in an arcade, always 4:3 (needs arcade.pak), 2 a television in a friend's room, wide with Widescreen on (needs home.pak)
 *   SceneFollowHost  1: as a guest online, the host's scene is shown whenever the host changes it (0)
 *   ArcadeScanlines  the lines of an old screen: 0 never, 1 on the tube of a scene (1), 2 also on the normal picture
 *   ArcadeCurve, ArcadeSound  0 or 1: the tube's bulge, the game's sound as from the cabinet or television
 *   ArcadeNoise, ArcadeButtons  0-100: how loud the room is, and the buttons and sticks
 *   Widescreen     1: the 3D view fills the window's shape, up to 32:9 (more to the sides); HUD and 2D screens stay 4:3 */
#ifndef PORT_SETTINGS_H
#define PORT_SETTINGS_H
#ifdef __cplusplus
extern "C" {
#endif

enum { LINES_OFF, LINES_SCENES, LINES_ALWAYS };   /* arcade_lines */
typedef struct GfxSettings {
    int display_mode, monitor, win_w, win_h, scale_mode, upscale_filter, render_scale, msaa;
    int tex_filter, aniso, sharp_text, vsync, brightness, contrast, saturation, gamma, show_fps;
    int widescreen, frame_rate, ui_scale, cursor;
    int arcade, arcade_lines, arcade_curve, arcade_sound, arcade_noise, arcade_buttons;
    int res_w, res_h;
    int scene_follow;
} GfxSettings;

extern GfxSettings g_gfx;

void gfx_settings_load(void);   /* defaults, then graphics.ini, then -gfx "Key=Value,..." */
void gfx_settings_save(void);
void gfx_scene_follow(int scene);   /* a guest: show the host's scene, 0: the player's own again. graphics.ini keeps the player's own */
void gfx_scene_chosen(void);        /* the player has picked one in the menu: that is their own now */
void gfx_settings_text(char* out, int size);   /* those that are not the standard, for a crash report */
void gfx_settings_clamp(GfxSettings* s);
void gfx_settings_defaults(void);
int gfx_monitor_count(void);
void gfx_settings_apply(void);  /* gfx_gl.c: puts changed settings into effect (from the in-game page) */

/* ---- the fullscreen resolution (gfx_gl.c). A new one is only tried: without gfx_resolution_keep the old one comes back after
 * GFX_TRY_SECONDS, so a picture the monitor can't show is never final, and only a kept one is written to graphics.ini ---- */
#define GFX_TRY_SECONDS 15
int gfx_resolutions(const int (**list)[2], int* own);   /* the chosen monitor's, smallest first, and which one is its own */
int gfx_resolution_try(int w, int h);      /* 0, 0: the monitor's own. 0 refused, 1 on trial now, 2 kept at once (nothing to try) */
double gfx_resolution_trying(int* w, int* h);   /* the seconds left, 0: none is on trial */
void gfx_resolution_keep(void);
void gfx_resolution_back(void);
void gfx_desktop_back(void);               /* the desktop as it was: before the game ends or shows a message */
int gfx_render_size(int percent, int* w, int* h);   /* what Render Scale at this percent draws at, in this window; 1: the graphics card's limit */

/* ---- game.ini beside the program, also written by the launcher: the game's own options ----
 *   [Audio]  MusicVolume, SfxVolume 0-255 (128; how loud: ax_pc_set_volume), Stereo 0 or 1 (1)
 *   [Game]   Compass 0 hidden, 1 shown (0);
 *            ShopHelp 1: a small scroll says what the chosen shop item does (1);
 *            ActiveItems 1: small pictures of a hero's items in use above their panel (1);
 *            StreamerMode 1: the Online pages show no invite code, password or address, for who shares their screen (0)
 *            CrashReports 1: after a crash the game shows a small report and asks whether to send it (report.h) (0);
 *   [Chat]   Left, Top, Width, Height: the online chat's window in play, on the 512x384 2D screen (Left: from
 *            the picture's left edge). The game writes them when the window is moved
 *   [Player1]  Profile: the number of the save file player 1 used last, + 1 (0: none): the title and the launcher show and change that hero's
 *            controls. The rest is what counts for a hero who has none of their own (HS_... below; [Player2]-[Player8] were the other players' up to
 *            1.0.0 and are not read any more): Rumble, AutoAim, AutoAttack 0 or 1 (1);
 *            ItemsKeyboard, ItemsController: how special items are picked with that device, 1 a bar, 2 a grid
 *            (1) (itembar.c); ItemSlot1-ItemSlot12: the item kept in that box of the bar and grid, 0 any (0), else its number in
 *            itemicon.c's list
 * Only keys that were changed are written. Multiplayer Mode is in coop.ini, Cursor in graphics.ini. */
typedef struct GamePlayerSettings { int rumble, auto_aim, auto_attack, items_kb, items_pad, slot[12]; } GamePlayerSettings;
typedef struct GameSettings {
    int music, sfx, stereo, compass, shop_help, active_items;
    int chat_x, chat_y, chat_w, chat_h;
    GamePlayerSettings all;
    int profile;              /* from here on 0: settings.c lists the defaults by position, up to `all` */
    int streamer;
    int reports;
} GameSettings;
extern GameSettings g_game;
void game_settings_load(void);                 /* once; the first call reads the file */
void game_settings_save(void);                 /* writes what changed */
int game_setting_known(const int* field);      /* game.ini has this one */

/* ---- the control settings belong to the hero: each saved hero can have their own, with any device and as any player (port/sdk/pad.c,
 * which keeps them beside the save). who: the hero on that player, 0-7; on the title WHO_PLAYER1, the hero player 1 used last;
 * or -1 while nothing is saved: what is set then goes to the first hero that is saved, and the ones after it begin with the standard ---- */
#define WHO_PLAYER1 8
enum { HS_RUMBLE, HS_AUTO_AIM, HS_AUTO_ATTACK, HS_ITEMS_KB, HS_ITEMS_PAD, HS_SLOT,   /* as in GamePlayerSettings */
       HS_CURSOR_AIM = HS_SLOT + 12, HS_POINTER, HS_COUNT };
int pc_hero_who(int port);                     /* the player's hero; on the title WHO_PLAYER1 or -1 */
int pc_hero_setting(int who, int k);
void pc_hero_setting_put(int who, int k, int v);
const int* pc_hero_slots(int who);             /* ItemSlot1-12 */
void pc_hero_slots_put(int who, const int* slot);
int pc_pointer_finish(void);                   /* the mouse pointer's, by the hero who plays with the mouse */

#ifdef __cplusplus
}
#endif
#endif
