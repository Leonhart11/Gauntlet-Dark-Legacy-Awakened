/* Gauntlet Launcher: the theme, the widgets, the Play page, the sidebar and the frame. Layout is in logical units (1600 x 960)
 * times the window scale. */
#include "ui.h"
#include "../../port/host/awakened_art.h"

/* ---- theme: dark stone, old gold, and the game's own accent ---- */
Color ui_accent, ui_accent2, ui_accent_dark; /* current game's accent (defaults: torch amber) */
static const Color A_DEF = HEX(0xd08a35, 255), A_DEF2 = HEX(0xa96a22, 255), A_DEFD = HEX(0x45301a, 255);

static const char *page_names[P_COUNT] = { "Play",      "Controls", "Audio",      "Graphics", "Coop Rules", "Game Options",
                                           "HQ Extras", "Set up",   "Save files", "Log",      "Launcher",   "What's new" };

char ui_root[PATHMAX], ui_data[PATHMAX], ui_cfg[PATHMAX + 32];
int ui_page, ui_sel, ui_quit, ui_from; /* g_from: the page What's new goes back to */
/* the sidebar belongs to the selected game: a planned one has nothing to set yet, only its Play page and the launcher's own */
static int page_on(const Game *g, int p) { return p == P_NEWS ? ui_news_on() : g->playable || p == P_PLAY || p == P_LAUNCHER; }
float g_lw = 1600;
float ui_scale = 1; /* current scale */
Image *ui_canvas;   /* current canvas */
float ui_mouse_x = -1, ui_mouse_y = -1;
int ui_mouse_down, ui_mouse_click, ui_mouse_press;
float ui_wheel;
int ui_hot_id, ui_active_id; /* widget ids under the mouse / being dragged */
char ui_status_text[256];
static long long g_status_t;
static Image g_default_bg;
static int g_shot = 0;
static long long g_shot_t;
static Image bgcache;
static int bg_key = -1;
float ui_scroll[P_COUNT];

void ui_status(const char *fmt, const char *a) {
    snprintf(ui_status_text, sizeof ui_status_text, fmt, a ? a : "");
    g_status_t = plat_now_ms();
}
void ui_upper(char *s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s -= 32;
}

/* ---- logical drawing helpers ---- */
void ui_rect(float x, float y, float w, float h, float r, Color c) { gfx_rect(ui_canvas, X(x), X(y), X(w), X(h), X(r), c); }
static void RV(float x, float y, float w, float h, float r, Color a, Color b) {
    gfx_rect_vgrad(ui_canvas, X(x), X(y), X(w), X(h), X(r), a, b);
}
void ui_rect_across(float x, float y, float w, float h, float r, Color a, Color b) {
    gfx_rect_hgrad(ui_canvas, X(x), X(y), X(w), X(h), X(r), a, b);
}
void ui_outline(float x, float y, float w, float h, float r, float t, Color c) {
    gfx_frame(ui_canvas, X(x), X(y), X(w), X(h), X(r), X(t) < 1 ? 1 : X(t), c);
}
static void SH(float x, float y, float w, float h, float r, float b, Color c) {
    gfx_shadow(ui_canvas, X(x), X(y), X(w), X(h), X(r), X(b), c);
}
/* Text size (Launcher page): everything under 19 is drawn larger than the layout says, the smallest the most (a 12 becomes
 * 12, 15, 16.5 or 18), and moved up a little so it keeps its middle. */
float ui_grow = .43f;
void ui_text_size_load(void) {
    static const float k[] = { 0, .43f, .64f, .85f };
    int v = ini_geti(ui_cfg, "Launcher", "TextSize", 1);
    ui_grow = k[v < 0 ? 0 : v > 3 ? 3 : v];
}
float ui_text_px(float px) { return px < 19 ? px + (19 - px) * ui_grow : px; }
float ui_text(int f, float px, float sp, float x, float y, Color c, const char *s) {
    y -= (ui_text_px(px) - px) * .6f;
    px = ui_text_px(px);
    return text_draw(ui_canvas, f, X(px), X(sp), X(x), X(y), c, s) / ui_scale;
}
float ui_text_width(int f, float px, float sp, const char *s) {
    px = ui_text_px(px);
    return text_width(f, X(px), X(sp), s) / ui_scale;
}
float ui_text_wrap(int f, float px, float lh, float x, float y, float w, Color c, const char *s) {
    y -= (ui_text_px(px) - px) * .6f;
    lh += (ui_text_px(px) - px) * .8f;
    px = ui_text_px(px);
    return text_wrap(ui_canvas, f, X(px), X(lh), X(x), X(y), X(w), c, s, 1) / ui_scale;
}
Color ui_alpha(Color c, int a) { return (c & 0x00FFFFFF) | ((uint32_t)a << 24); }
int ui_inside(float x, float y, float w, float h) {
    return ui_mouse_x >= x && ui_mouse_x < x + w && ui_mouse_y >= y && ui_mouse_y < y + h;
}

/* ---- widgets ---- */
int ui_button(int id, float x, float y, float w, float h, const char *label, int primary, int enabled) {
    int hov = enabled && ui_inside(x, y, w, h);
    if (hov) ui_hot_id = id;
    if (primary) {
        if (enabled) SH(x, y + 8, w, h, 3, 24, ui_alpha(ui_accent2, hov ? 110 : 80));
        RV(x, y, w, h, 3, enabled ? ui_accent : HEX(0x37343c, 255), enabled ? ui_accent2 : HEX(0x2b2930, 255));
        ui_outline(x, y, w, h, 3, 1, enabled ? ui_alpha(ui_accent, 255) : HEX(0x45414c, 255));
        if (hov) ui_rect(x, y, w, h, 3, HEX(0xffffff, 18));
        float tw = ui_text_width(F_SEMI, 17, 1.5f, label);
        ui_text(F_SEMI, 17, 1.5f, x + (w - tw) / 2, y + (h - 21) / 2, enabled ? HEX(0xffffff, 255) : C_DIM, label);
    } else {
        ui_rect(x, y, w, h, 3, hov ? C_BTN_HOV : C_BTN);
        ui_outline(x, y, w, h, 3, 1, hov ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = ui_text_width(F_REG, 15, 0, label);
        ui_text(F_REG, 15, 0, x + (w - tw) / 2, y + (h - 19) / 2, enabled ? HEX(0xdcd4c4, 255) : C_DIM, label);
    }
    return enabled && hov && ui_mouse_click;
}

static void chip(float *x, float y, const char *label, Color dot) {
    float w = ui_text_width(F_REG, 12.5f, .3f, label) + 32;
    ui_rect(*x, y, w, 30, 2, HEX(0x000000, 90));
    ui_outline(*x, y, w, 30, 2, 1, C_BTN_LINE);
    gfx_circle(ui_canvas, X(*x + 14), X(y + 15), X(3.5f), dot);
    ui_text(F_REG, 12.5f, .3f, *x + 24, y + 7, HEX(0xd2cabb, 255), label);
    *x += w + 10;
}

static const char *short_title(const Game *g) { return g->short_title ? g->short_title : g->title; }
void ui_eyebrow(float x, float y, const char *s) { ui_text(F_MONO, 12, 2, x, y, C_GOLD, s); }

/* ---- default (game-less) background: an original rune circle on a stone floor, drawn once ---- */
static void make_default_bg(void) {
    int w = 1380, h = 960;
    g_default_bg = img_new(w, h);
    Image *sv = ui_canvas;
    float ss = ui_scale;
    ui_canvas = &g_default_bg;
    ui_scale = 1;
    gfx_noclip(ui_canvas);
    gfx_clear(ui_canvas, HEX(0x1c1a1f, 255));
    srand(11);
    for (int y = 0, row = 0; y < h; y += 96, row++) /* flagstones */
        for (int x = (row & 1) ? -70 : 0; x < w; x += 140) {
            int t = rand() % 14;
            gfx_rect(ui_canvas, x + 3, y + 3, 134, 90, 6, RGBA(0x24 + t, 0x22 + t, 0x28 + t, 255));
        }
    float cx = 960, cy = 470;
    for (int k = 0; k < 4; k++)
        gfx_frame(ui_canvas, cx - (180 + k * 70), cy - (180 + k * 70), 2 * (180 + k * 70), 2 * (180 + k * 70), 180 + k * 70,
                  k == 1 ? 3 : 1.5f, HEX(0x4a4338, 255));
    for (int i = 0; i < 24; i++) { /* the ring's marks */
        float a = i * 6.28318f / 24, c = cosf(a), s = sinf(a);
        gfx_line(ui_canvas, cx + c * 250, cy + s * 250, cx + c * 320, cy + s * 320, i % 3 ? 1.5f : 3, HEX(0x4a4338, 255));
        if (i % 3 == 0) gfx_frame(ui_canvas, cx + c * 285 - 12, cy + s * 285 - 12, 24, 24, 4, 1.5f, HEX(0x5a5140, 255));
    }
    for (int k = 0; k < 3; k++) { /* a three-pointed knot in the middle */
        float a = -1.5708f + k * 2.0944f;
        gfx_line(ui_canvas, cx, cy, cx + cosf(a) * 120, cy + sinf(a) * 120, 4, HEX(0x5d7a3c, 220));
        gfx_frame(ui_canvas, cx + cosf(a) * 120 - 18, cy + sinf(a) * 120 - 18, 36, 36, 18, 3, HEX(0x5d7a3c, 220));
    }
    gfx_frame(ui_canvas, cx - 40, cy - 40, 80, 80, 40, 3, HEX(0x5d7a3c, 220));
    for (int i = 0; i < w * h; i++) {
        int n = (rand() & 31) - 16;
        uint32_t p = g_default_bg.px[i];
        int r = ((p >> 16) & 255) + n, g = ((p >> 8) & 255) + n, b = (p & 255) + n;
        r = r < 0 ? 0 : r > 255 ? 255 : r;
        g = g < 0 ? 0 : g > 255 ? 255 : g;
        b = b < 0 ? 0 : b > 255 ? 255 : b;
        g_default_bg.px[i] = RGBA(r, g, b, 255);
    }
    ui_canvas = sv;
    ui_scale = ss;
}

/* the original tome card, used when there's no art */
static void tome(float x, float y, Game *g) {
    float cx = x + 160, cy = y + 200;
    gfx_shadow(ui_canvas, X(x + 14), X(y + 30), X(300), X(380), X(6), X(50), HEX(0x000000, 160));
    gfx_rect_rot(ui_canvas, X(cx), X(cy), X(300), X(390), -2, HEX(0x3a2a22, 255)); /* leather cover */
    gfx_rect_rot(ui_canvas, X(cx), X(cy), X(270), X(360), -2, HEX(0x4a362b, 255));
    gfx_rect_rot(ui_canvas, X(cx), X(cy), X(250), X(340), -2, ui_alpha(C_GOLD, 60));
    gfx_rect_rot(ui_canvas, X(cx), X(cy), X(244), X(334), -2, HEX(0x4a362b, 255));
    gfx_frame(ui_canvas, X(cx - 52), X(cy - 132), X(104), X(104), X(52), X(3), ui_alpha(C_GOLD, 200)); /* the clasp's ring */
    for (int k = 0; k < 3; k++) {
        float a = -1.5708f + k * 2.0944f;
        gfx_line(ui_canvas, X(cx), X(cy - 80), X(cx + cosf(a) * 38), X(cy - 80 + sinf(a) * 38), X(3), ui_alpha(C_GOLD, 200));
    }
    char up[64];
    snprintf(up, sizeof up, "%s", short_title(g));
    ui_upper(up);
    float tw = ui_text_width(F_BOLD, 24, 2, up);
    ui_text(F_BOLD, 24, 2, cx - tw / 2, cy - 2, C_PAPER, up);
    char l1[96];
    snprintf(l1, sizeof l1, "%s  ·  %s", g->platform, g->year);
    ui_upper(l1);
    tw = ui_text_width(F_MONO, 11.5f, 1, l1);
    ui_text(F_MONO, 11.5f, 1, cx - tw / 2, cy + 36, ui_alpha(C_GOLD, 220), l1);
    const char *stamp = g->state == G_READY ? "READY" : g->state == G_PLANNED ? "SEALED" : "NO FILES";
    float sw = ui_text_width(F_BOLD, 18, 3, stamp) + 28;
    gfx_frame(ui_canvas, X(cx - sw / 2), X(cy + 92), X(sw), X(36), X(2), X(3),
              g->state == G_READY ? ui_alpha(C_OK, 210) : HEX(0xa8452c, 210));
    ui_text(F_BOLD, 18, 3, cx - sw / 2 + 14, cy + 99, g->state == G_READY ? ui_alpha(C_OK, 230) : HEX(0xb8513a, 230), stamp);
}

/* the heroes: one portrait at a time, the next one coming in */
static void heroes(float x, float y, Game *g) {
    long long now = plat_now_ms();
    if (!g_shot_t) g_shot_t = now;
    if (now - g_shot_t > 5000) {
        g_shot = (g_shot + 1) % g->n_shots;
        g_shot_t = now;
    }
    float t = (now - g_shot_t) / 600.f;
    if (t > 1) t = 1;
    int n = g->n_shots, cur = g_shot, prev = (g_shot + n - 1) % n;
    /* the whole picture, its own shape kept, in a plain frame: nothing of it is cut off */
    const Image *im = &g->art_shots[cur];
    float H = 550, W = H * im->w / im->h, fx = x + 155 - W / 2;
    if (W > 290) {
        W = 290;
        H = W * im->h / im->w;
        fx = x + 10;
    }
    gfx_shadow(ui_canvas, X(fx), X(y + 10), X(W), X(H), X(4), X(40), HEX(0x000000, 140));
    ui_rect(fx, y, W, H, 0, HEX(0x110f12, 230));
    if (t < 1) gfx_image(ui_canvas, &g->art_shots[prev], X(fx), X(y), X(W), X(H), 1);
    gfx_image(ui_canvas, im, X(fx), X(y), X(W), X(H), t);
    ui_outline(fx - 2, y - 2, W + 4, H + 4, 3, 1.5f, ui_alpha(ui_accent, 150));
    const char *cap = g->shot_caps[cur] && g->shot_caps[cur][0] ? g->shot_caps[cur] : "";
    if (cap[0]) {
        char up[64];
        snprintf(up, sizeof up, "%s", cap);
        ui_upper(up);
        float cw = ui_text_width(F_MONO, 13, 3, up) + 28, cx = x + 155 - cw / 2;
        ui_text(F_MONO, 13, 3, cx + 14, y + H + 12, C_PAPER, up);
    }
    /* which hero: a dot each */
    for (int i = 0; i < n; i++)
        gfx_circle(ui_canvas, X(x + 155 + (i - (n - 1) / 2.f) * 16), X(y + H + 42), X(i == cur ? 4 : 3),
                   i == cur ? ui_accent : ui_alpha(C_DIM, 120));
}

/* ---- pages ---- */
/* what the game is started with: its log, and this launcher's folder, for the updates in its own menus (port/host/updater.c) */
static char *game_args(char *out, int cap) {
    const char *log = ini_geti(ui_cfg, "Launcher", "Logs", 1) ? "-log" : "-nolog";
#ifdef LAUNCHER_LINUX
    char q[PATHMAX + 64];
    snprintf(out, cap, "%s -launcher %s", log, ui_quoted(q, sizeof q, ui_root));
#else
    snprintf(out, cap, "%s -launcher \"%s\"", log, ui_root);
#endif
    return out;
}
/* the port's own word under the original's name, as on the game's title screen; x, y: the letters' top left corner */
static struct {
    Image violet, white, under;
    float at;
    int x, y, on, beats;
    float lit;
} aw = { .lit = 1 }; /* under: the page without the word */
static void aw_lay(void) {
    if (aw.beats) aw.lit = awakened_pulse((unsigned)(plat_now_ms() * 3 / 50));
    gfx_image(ui_canvas, &aw.violet, aw.x, aw.y, aw.violet.w, aw.violet.h, aw.lit);
    gfx_image(ui_canvas, &aw.white, aw.x, aw.y, aw.white.w, aw.white.h, 1);
}
static void aw_copy(int back) { /* from the page into `under`, or back */
    for (int i = 0; i < aw.under.h; i++) {
        int y = aw.y + i, x0 = aw.x < 0 ? -aw.x : 0, n = aw.under.w;
        if (aw.x + n > ui_canvas->w) n = ui_canvas->w - aw.x;
        if (y < 0 || y >= ui_canvas->h || n <= x0) continue;
        uint32_t *p = ui_canvas->px + (size_t)y * ui_canvas->w + aw.x + x0, *u = aw.under.px + (size_t)i * aw.under.w + x0;
        memcpy(back ? p : u, back ? u : p, (size_t)(n - x0) * 4);
    }
}
/* last on its page: ui_beat puts back what was under it */
static void awakened(float x, float y) {
    const float cap = 40.5f, wide = 549, room = 36;
    if (aw.at != ui_scale) {
        int w = (int)X(wide + 2 * room), h = (int)X(cap + 2 * room), n = w * h;
        unsigned char *p = malloc((size_t)n * 8);
        img_free(&aw.violet);
        img_free(&aw.white);
        img_free(&aw.under);
        aw.violet = img_new(w, h);
        aw.white = img_new(w, h);
        aw.under = img_new(w, h);
        aw.at = ui_scale;
        if (p && awakened_draw(w, h, X(room), X(room), X(cap), X(wide), p, p + (size_t)n * 4))
            for (int i = 0; i < 2 * n; i++)
                (i < n ? aw.violet.px : aw.white.px - n)[i] = RGBA(p[i * 4], p[i * 4 + 1], p[i * 4 + 2], p[i * 4 + 3]);
        free(p);
    }
    if (!aw.violet.w || !aw.white.w || !aw.under.w) return;
    aw.x = (int)X(x - room);
    aw.y = (int)X(y - room);
    aw.on = 1;
    aw_copy(0);
    aw_lay();
}
int ui_left_on; /* the notice of left_draw is up: nothing else moves */
int ui_beats(int may) {
    aw.beats = may;
    return may && aw.on && !ui_left_on;
}
void ui_beat(int part[4]) {
    aw_copy(1);
    aw_lay();
    part[0] = aw.x;
    part[1] = aw.y;
    part[2] = aw.under.w;
    part[3] = aw.under.h;
}
static void play_page(void) {
    Game *g = &g_games[ui_sel];
    int art = g->art_logo.w > 0;
    char eb[128];
    snprintf(eb, sizeof eb, "%s %02d  ·  %s%s%s%s", g->series, ui_sel + 1, g->platform, g->disc_id[0] ? "  ·  USA (" : "",
             g->disc_id, g->disc_id[0] ? ")" : "");
    ui_upper(eb);
    ui_eyebrow(276, 44, eb);
    float ix;
    if (art && g->n_shots) {
        heroes(276, 92, g);
        ix = 656;
    } else {
        tome(276, 92, g);
        ix = 656;
    }

    float y = 92, ax = 0, ay = 0; /* where the port's own word goes */
    if (art) {
        float lw = 600, lh = lw * g->art_logo.h / g->art_logo.w;
        gfx_image(ui_canvas, &g->art_logo, X(ix - 16), X(y - 6), X(lw), X(lh), 1);
        y += lh + 10;
        /* the picture is the original game's: the rest of the port's own name goes under it */
        size_t k = strlen(short_title(g));
        if (g->title[k]) {
            ax = ix + 11.5f;
            ay = y - 14;
            y += 50;
        }
    } else {
        char sub[96];
        snprintf(sub, sizeof sub, "%s", g->series);
        ui_upper(sub);
        ui_text(F_REG, 20, 4, ix, y + 6, C_GOLD, sub);
        ui_text(F_BOLD, 56, 1, ix, y + 34, C_PAPER, short_title(g));
        y += 120;
        if (g->title[strlen(short_title(g))]) {
            ax = ix;
            ay = y + 6;
            y += 74;
        }
    }
    if (g->tagline) {
        ui_text(F_REG, 16.5f, 0, ix, y, C_PAPER, g->tagline);
        y += 38;
    }
    y += ui_text_wrap(F_REG, 16.5f, 27, ix, y, 640, C_TEXT2, g->blurb) + 18;
    float cx = ix;
    if (g->state == G_READY) {
        chip(&cx, y, "Game files found", C_OK);
        if (!ini_geti(ui_cfg, "Launcher", "Logs", 1)) chip(&cx, y, "Logs are off", C_WARN);
        char a[64], b[64];
        if (ui_setup_update(g, a, b, sizeof a)) chip(&cx, y, "Update not finished: see Set up", C_WARN);
    } else if (g->state == G_NEEDS_FOLDER)
        chip(&cx, y, ui_setup_have() ? "Not set up yet" : "Game folder not set", C_WARN);
    else
        chip(&cx, y, "Not supported yet", C_DIM);

    if (ax) awakened(ax, ay);

    /* facts row */
    float sy = 700;
    gfx_line(ui_canvas, X(276), X(sy), X(LW - 56), X(sy), 1, ui_alpha(C_GOLD, 46));
    char year[48];
    snprintf(year, sizeof year, "%s  ·  %s", g->platform, g->year);
    const char *lab[4] = { "PLAYERS", "HEROES", "ORIGINAL", "EDITION" };
    const char *val[4] = { g->players[0] ? g->players : "-", g->scope[0] ? g->scope : "-", year, g->playable ? "Vanilla" : "-" };
    float colw = (LW - 56 - 276) / 4.f;
    for (int i = 0; i < 4; i++) {
        ui_text(F_REG, 11, 2, 276 + i * colw, sy + 26, C_DIM, lab[i]);
        ui_text(F_REG, 15.5f, 0, 276 + i * colw, sy + 46, HEX(0xe4dccb, 255), val[i]);
    }

    /* shelf */
    float bx = 276, by = 820;
    for (int i = 0; i < g_ngames; i++) {
        Game *s = &g_games[i];
        float x = bx + i * 166;
        int on = i == ui_sel, hov = ui_inside(x, by, 150, 96);
        if (hov) ui_hot_id = 200 + i;
        if (on) SH(x, by + 6, 150, 96, 4, 20, ui_alpha(s->accent, 60));
        ui_rect(x, by, 150, 96, 4, HEX(0x19171c, 220));
        if (s->art_tile.w) {
            gfx_image_cover(ui_canvas, &s->art_tile, X(x), X(by), X(150), X(96), .55f);
            RV(x, by, 150, 96, 4, HEX(0x110f12, 120), HEX(0x110f12, 220));
        }
        ui_outline(x, by, 150, 96, 4, on ? 1.5f : 1, on ? s->accent : hov ? C_BTN_LINE_HOV : HEX(0x37333e, 255));
        Color tc = s->playable ? C_PAPER : ui_alpha(C_PAPER, 200);
        ui_text(F_SEMI, 14.5f, 0, x + 13, by + 12, tc, short_title(s));
        char py[48];
        snprintf(py, sizeof py, "%s · %s", s->platform, s->year);
        ui_text(F_REG, 12, 0, x + 13, by + 33, ui_alpha(HEX(0xd2cabb, 255), s->playable ? 255 : 190), py);
        const char *st = s->state == G_READY ? "INSTALLED" : s->state == G_PLANNED ? "PLANNED" : "SET FOLDER";
        if (s->state == G_READY) gfx_circle(ui_canvas, X(x + 16), X(by + 78.5f), X(3), C_OK);
        ui_text(F_MONO, 10, 1.5f, x + 13 + (s->state == G_READY ? 10 : 0), by + 72,
                s->state == G_READY     ? C_OK
                : s->state == G_PLANNED ? ui_alpha(C_DIM, 210)
                                        : C_WARN,
                st);
        if (hov && ui_mouse_click) ui_select_game(i);
    }
    /* actions */
    if (g->state == G_READY && ui_button(10, LW - 56 - 164 - 12 - 150, 862, 150, 54, "Open folder", 0, 1))
        plat_open_folder(g->install);
    const char *pl = g->state == G_READY          ? "PLAY"
                     : g->state == G_NEEDS_FOLDER ? (ui_setup_have() ? "SET UP" : "SET FOLDER")
                                                  : "PLANNED";
    if (ui_button(11, LW - 56 - 164, 862, 164, 54, pl, 1, g->state != G_PLANNED)) {
        if (g->state == G_READY) {
            char err[256], a[PATHMAX + 96];
            if (game_launch(g, game_args(a, sizeof a), err, sizeof err)) {
                music_game_starts();
                ui_status(hd_downloading() ? "Starting %s... The download goes on." : "Starting %s...", g->title);
            } else
                ui_status("%s", err);
        } else
            ui_set_page(P_SETUP);
    }
    if (g->state == G_READY) {
        char v[40], t[48];
        ui_read_line(g->install, "version.txt", v, sizeof v); /* the installed game's, not the launcher's */
        if (v[0]) {
            snprintf(t, sizeof t, "Version %s", v);
            ui_text(F_REG, 13, 0, LW - 56 - 82 - ui_text_width(F_REG, 13, 0, t) / 2, 926, C_TEXT2, t);
        }
    }
}

/* ---- the music player at the bottom of the sidebar (music.c) ---- */
static int mp_vol = 50, mp_mute, mp_changed;
void ui_mp_load(void) {
    mp_vol = ini_geti(ui_cfg, "Music", "Volume", 50);
    mp_mute = ini_geti(ui_cfg, "Music", "Mute", 0) != 0;
    mp_vol = mp_vol < 0 ? 0 : mp_vol > 100 ? 100 : mp_vol;
    music_volume(mp_vol, mp_mute);
}
int ui_mp_start(void) { return ini_geti(ui_cfg, "Music", "Play", 1); }
static void mp_tri(float x, float y, float w, float h, Color c) { /* points right; left when w < 0 */
    float a = w < 0 ? -w : w;
    int n = (int)(X(a) + .5f);
    if (n < 1) n = 1;
    for (int i = 0; i < n; i++) {
        float k = (i + .5f) / n, hh = h * (w < 0 ? k : 1 - k);
        gfx_rect(ui_canvas, X(x) + i, X(y - hh / 2), 1, X(hh) < 1 ? 1 : X(hh), 0, c);
    }
}
static int mp_button(int id, float x, float y, float w) {
    int hv = ui_inside(x, y, w, 34);
    if (hv) ui_hot_id = id;
    ui_rect(x, y, w, 34, 3, hv ? C_BTN_HOV : C_BTN);
    ui_outline(x, y, w, 34, 3, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE);
    return hv && ui_mouse_click;
}
static void music_player(void) {
    const Song *s = music_song();
    if (!s) return;
    float x = 26, w = 168, y = 696;
    char t[80];
    int at, len;
    gfx_line(ui_canvas, X(22), X(y - 10), X(198), X(y - 10), 1, C_LINE);
    snprintf(t, sizeof t, "%s", s->title);
    ui_sv_fit(F_SEMI, 15, w, t);
    ui_text(F_SEMI, 15, 0, x, y, C_PAPER, t);
    snprintf(t, sizeof t, "%s", music_waiting() ? "Quiet while you play" : s->place);
    ui_sv_fit(F_REG, 12.5f, w, t);
    ui_text(F_REG, 12.5f, 0, x, y + 22, C_DIM, t);
    music_time(&at, &len);
    ui_rect(x, y + 46, w, 4, 2, C_WELL);
    if (len && at) ui_rect_across(x, y + 46, w * at / len, 4, 2, ui_accent2, ui_accent);
    snprintf(t, sizeof t, "%d:%02d", at / 60, at % 60);
    ui_text(F_REG, 11, 0, x, y + 56, C_DIM, t);
    if (len) {
        snprintf(t, sizeof t, "%d:%02d", len / 60, len % 60);
        ui_text(F_REG, 11, 0, x + w - ui_text_width(F_REG, 11, 0, t), y + 56, C_DIM, t);
    }
    float by = y + 78, cy = by + 17;
    Color ink = HEX(0xdcd4c4, 255);
    if (mp_button(MP_PREV, x, by, 50)) music_step(-1);
    ui_rect(x + 18, cy - 6, 2, 12, 0, ink);
    mp_tri(x + 21, cy, -10, 12, ink);
    if (mp_button(MP_PLAY, x + 56, by, 56)) music_play(!music_on());
    if (music_on()) {
        ui_rect(x + 78, cy - 7, 4, 14, 0, ink);
        ui_rect(x + 86, cy - 7, 4, 14, 0, ink);
    } else
        mp_tri(x + 79, cy, 12, 15, ink);
    if (mp_button(MP_NEXT, x + 118, by, 50)) music_step(1);
    mp_tri(x + 137, cy, 10, 12, ink);
    ui_rect(x + 148, cy - 6, 2, 12, 0, ink);
    /* the speaker (mute) and the volume */
    float vy = by + 54, bx = x + 38, bw = w - 46;
    int hv = ui_inside(x - 4, vy - 14, 32, 28), quiet = mp_mute || !mp_vol;
    Color c = hv ? HEX(0xffffff, 255) : quiet ? C_WARN : ink;
    if (hv) ui_hot_id = MP_MUTE;
    ui_rect(x, vy - 3.5f, 5, 7, 0, c);
    mp_tri(x + 3, vy, -8, 15, c);
    if (quiet) {
        gfx_line(ui_canvas, X(x + 15), X(vy - 4), X(x + 23), X(vy + 4), 1.8f * ui_scale, c);
        gfx_line(ui_canvas, X(x + 15), X(vy + 4), X(x + 23), X(vy - 4), 1.8f * ui_scale, c);
    } else {
        ui_rect(x + 15, vy - 3, 2, 6, 1, c);
        if (mp_vol > 40) ui_rect(x + 19, vy - 6, 2, 12, 1, c);
    }
    if (hv && ui_mouse_click) {
        mp_mute = !quiet;
        if (!mp_vol) mp_vol = 50;
        mp_changed = 1;
    }
    if (ui_mouse_press && ui_inside(bx - 8, vy - 14, bw + 16, 28)) ui_active_id = MP_VOL;
    if (ui_active_id == MP_VOL) {
        float p = (ui_mouse_x - bx) / bw;
        int v = (int)((p < 0 ? 0 : p > 1 ? 1 : p) * 100 + .5f);
        if (v != mp_vol || mp_mute) {
            mp_vol = v;
            mp_mute = 0;
            mp_changed = 1;
        }
    }
    if (ui_wheel != 0 && ui_inside(x - 4, vy - 14, w + 8, 28)) {
        mp_vol += ui_wheel > 0 ? 5 : -5;
        mp_vol = mp_vol < 0 ? 0 : mp_vol > 100 ? 100 : mp_vol;
        mp_mute = 0;
        mp_changed = 1;
    }
    float p = mp_mute ? 0 : mp_vol / 100.f;
    ui_rect(bx, vy - 3, bw, 6, 3, C_WELL);
    ui_outline(bx, vy - 3, bw, 6, 3, 1, C_BTN_LINE);
    if (p > 0) ui_rect_across(bx, vy - 3, bw * p, 6, 3, ui_accent2, ui_accent);
    gfx_circle(ui_canvas, X(bx + bw * p), X(vy), X(ui_active_id == MP_VOL ? 8 : 7), HEX(0xf1eadb, 255));
    if (mp_changed) {
        music_volume(mp_vol, mp_mute);
        if (ui_active_id != MP_VOL) {
            ini_seti(ui_cfg, "Music", "Volume", mp_vol);
            ini_seti(ui_cfg, "Music", "Mute", mp_mute);
            mp_changed = 0;
        }
    }
}

/* ---- sidebar and frame ---- */
static void emblem(float ex, float ey) { /* an original sword through a ring */
    gfx_frame(ui_canvas, X(ex + 3), X(ey + 6), X(32), X(32), X(16), 2 * ui_scale, C_GOLD);
    gfx_line(ui_canvas, X(ex + 19), X(ey), X(ex + 19), X(ey + 36), 3.2f * ui_scale, ui_accent);
    gfx_line(ui_canvas, X(ex + 10), X(ey + 30), X(ex + 28), X(ey + 30), 3 * ui_scale, ui_accent);
    gfx_circle(ui_canvas, X(ex + 19), X(ey + 41), X(3), ui_accent);
}
static void sidebar(void) {
    ui_rect(0, 0, 220, LH, 0, C_PANEL);
    gfx_line(ui_canvas, X(220), 0, X(220), X(LH), 1, C_LINE);
    emblem(26, 26);
    ui_text(F_SEMI, 19.5f, .4f, 26, 80, C_PAPER, "Gauntlet Launcher");
    ui_text(F_REG, 12, 0, 26, 108, C_DIM, "version " LAUNCHER_VERSION);
    const Game *g = &g_games[ui_sel];
    char nm[64];
    snprintf(nm, sizeof nm, "%s", g->title);
    ui_upper(nm);
    float over = ui_text_width(F_MONO, 12, 2, nm) - 178, gap = over > 0 ? 2 - over / strlen(nm) : 2;
    ui_text(F_MONO, 12, gap > 0 ? gap : 0, 28, 150, C_GOLD, nm); /* a long name with large text: letters closer together */
    float y = 176;
    for (int i = 0, grp = 0; i < P_COUNT; i++) {
        if (i == P_NEWS || !page_on(g, i)) continue; /* (that one has a button below) */
        int gi = i < P_SETUP ? 0 : i < P_LOG ? 1 : 2;
        if (gi != grp) {
            grp = gi;
            gfx_line(ui_canvas, X(22), X(y + 8), X(198), X(y + 8), 1, C_LINE);
            y += 18;
        }
        int on = i == ui_page, hov = ui_inside(16, y, 188, 39);
        if (on) {
            ui_rect_across(16, y, 188, 39, 4, ui_accent_dark, ui_alpha(ui_accent_dark, 200));
            ui_rect(16, y, 3, 39, 0, ui_accent);
        } else if (hov)
            ui_rect(16, y, 188, 39, 4, HEX(0xffffff, 10));
        ui_text(F_REG, 15, 0, 28, y + 10, on ? HEX(0xffffff, 255) : HEX(0xddd5c6, 255), page_names[i]);
        if (i == P_EXTRAS && ui_extras_bad()) gfx_circle(ui_canvas, X(188), X(y + 19.5f), X(3.5f), C_WARN);
        if (hov) {
            ui_hot_id = 100 + i;
            if (ui_mouse_click) ui_set_page(i);
        }
        y += 42;
    }
    music_player();
    float ty = 902;
    if (ui_update_have()) {
        char lb[64];
        snprintf(lb, sizeof lb,
                 ui_update.on == 2                       ? "Updating..."
                 : ui_update.on == 1 && !ui_update.quiet ? "Checking..."
                 : ui_update.ver[0]                      ? "Get %s"
                                                         : "Check for updates",
                 ui_update.ver);
        int two = ui_news_on();
        float by = two ? 848 : 854;
        if (ui_button(20, 26, by, 166, two ? 34 : 36, lb, ui_update.ver[0] && !ui_update.on, !ui_update.on && !proc_running()))
            ui_update_start(ui_update.ver[0] != 0, 0);
        if (two && ui_button(21, 26, by + 40, 166, 30, "What's new", 0, 1)) ui_set_page(P_NEWS);
        if (two) ty = 922;
    }
    ui_text(F_REG, 12, 0, 26, ty, C_DIM, "Unofficial fan project.");
    ui_text(F_REG, 12, 0, 26, ty + 16, C_DIM, g->playable ? "Your own disc required." : "Your own copy required.");
}

static void background_draw(void) {
    Game *g = &g_games[ui_sel];
    float x = 220, w = LW - 220;
    if (g->art_bg.w) {
        gfx_clip((int)X(x), 0, (int)X(w) + 1, (int)X(LH) + 1);
        gfx_image_cover(ui_canvas, &g->art_bg, X(x), 0, X(w), X(LH), .9f);
        gfx_noclip(ui_canvas);
        ui_rect_across(x, 0, w, LH, 0, HEX(0x110f12, 235), HEX(0x110f12, 64));
        RV(x, LH * .55f, w, LH * .45f, 0, HEX(0x110f12, 0), HEX(0x110f12, 250));
        if (ui_page != P_PLAY) ui_rect(x, 0, w, LH, 0, HEX(0x110f12, 150));
    } else {
        gfx_image_cover(ui_canvas, &g_default_bg, X(x), 0, X(w), X(LH), .55f);
        ui_rect_across(x, 0, w, LH, 0, HEX(0x110f12, 200), HEX(0x110f12, 40));
        RV(x, LH * .5f, w, LH * .5f, 0, HEX(0x110f12, 0), HEX(0x110f12, 252));
        if (ui_page != P_PLAY) ui_rect(x, 0, w, LH, 0, HEX(0x110f12, 150));
    }
}

static void background(void) { /* the background is static: draw it once per game, page kind and size */
    int key = ui_sel * 2 + (ui_page != P_PLAY) + (int)(ui_canvas->w) * 64;
    if (bg_key != key || bgcache.w != ui_canvas->w || bgcache.h != ui_canvas->h) {
        if (bgcache.w != ui_canvas->w || bgcache.h != ui_canvas->h) {
            img_free(&bgcache);
            bgcache = img_new(ui_canvas->w, ui_canvas->h);
        }
        Image *sv = ui_canvas;
        ui_canvas = &bgcache;
        gfx_noclip(ui_canvas);
        gfx_clear(ui_canvas, C_BG);
        background_draw();
        ui_canvas = sv;
        gfx_noclip(ui_canvas);
        bg_key = key;
    }
    memcpy(ui_canvas->px, bgcache.px, (size_t)ui_canvas->w * ui_canvas->h * 4);
}
void ui_invalidate_bg(void) { bg_key = -1; }

/* ---- public ---- */
/* the page is always LH high and as wide as the window allows: a wide window shows more side by side, one narrower than the pages
 * can be gets bars above and below */
float ui_fit(int w, int h) {
    float s = h / (float)LH, lw = w / s;
    if (lw < LW_MIN) {
        lw = LW_MIN;
        s = w / lw;
    }
    g_lw = lw > LW_MAX ? LW_MAX : lw;
    return s;
}
void ui_select_game(int i) {
    if (i < 0 || i >= g_ngames) return;
    ui_bind_close();
    ui_sel = i;
    Game *g = &g_games[i];
    game_load_art(g, ui_data);
    if (!page_on(g, ui_page)) ui_set_page(P_PLAY);
    if (!g->playable || (g->state == G_READY && g->art_bg.w)) {
        ui_accent = g->accent;
        ui_accent2 = g->accent2;
        ui_accent_dark = g->accent_dark;
    } else {
        ui_accent = A_DEF;
        ui_accent2 = A_DEF2;
        ui_accent_dark = A_DEFD;
    }
    g_shot = 0;
    g_shot_t = 0;
    bg_key = -1;
    ini_set(ui_cfg, "Launcher", "LastGame", g->id);
    music_select(g, ui_mp_start());
}
void ui_set_page(int p) {
    if (p >= 0 && p < P_COUNT && page_on(&g_games[ui_sel], p)) {
        if (p == P_NEWS && ui_page != P_NEWS) {
            ui_from = ui_page;
            ui_news_open();
        }
        ui_page = p;
        ui_saves.del = 0;
        ui_saves.ren = 0;
        ui_saves.trash[0] = 0;
    }
    ui_bind_close();
}
int ui_reading(void) { return ui_page == P_NEWS; }
int ui_should_quit(void) { return ui_quit; }
int ui_busy(void) { return ui_update.on != 1; }
int ui_binding(void) { return ui_capture.kind; }
int ui_next_ms(void) { /* how long the window may sleep before the picture changes by itself */
    long long now = plat_now_ms(), best = -1;
    Game *g = &g_games[ui_sel];
    if (ui_page == P_PLAY && g->n_shots > 1 && g_shot_t) best = 5000 - (now - g_shot_t);
    if (ui_status_text[0] && now - g_status_t < 5000) {
        long long s = 5000 - (now - g_status_t);
        if (best < 0 || s < best) best = s;
    }
    if (ui_setup.on || ui_update.on || hd_phase() != HD_IDLE) {
        if (best < 0 || best > 200) best = 200;
    }
    if (ui_page == P_EXTRAS && (best < 0 || best > 5100)) best = 5100; /* it looks at the folder again */
    if (ui_page == P_SAVES && (best < 0 || best > 2000)) best = 2000;  /* and at the saves */
#ifndef LAUNCHER_LINUX
    if (ui_page == P_NEWS && (best < 0 || best > 50)) best = 50; /* a controller */
#endif
    {
        int m = music_next_ms();
        if (m >= 0 && (best < 0 || best > m)) best = m;
    }
    if (best < 0) return -1;
    return best < 1 ? 1 : (int)best;
}

void ui_init(const char *root, const char *data) {
    snprintf(ui_root, sizeof ui_root, "%s", root);
    snprintf(ui_data, sizeof ui_data, "%s", data);
    plat_mkdir(ui_data);
    snprintf(ui_cfg, sizeof ui_cfg, "%s/gauntlet.ini", ui_data);
    {
        char p[PATHMAX + 64], err[256];
        snprintf(p, sizeof p, "%s/update/swap.txt", ui_root); /* an update was cut off: the old files go back first */
        if (plat_exists(p) && ui_update_run("update", "-Recover", err, sizeof err))
            while (proc_running()) plat_sleep(20);
    }
    static const char *fn[F_COUNT] = { "Inter-Regular.ttf", "Inter-Medium.ttf", "Inter-SemiBold.ttf", "Inter-Bold.ttf",
                                       "JetBrainsMono-Regular.ttf" };
    for (int i = 0; i < F_COUNT; i++) {
        char p[PATHMAX + 64];
        snprintf(p, sizeof p, "%s/fonts/%s", ui_root, fn[i]);
        if (!font_load(i, p)) fprintf(stderr, "font missing: %s\n", p);
    }
    ui_text_size_load();
    ui_mp_load();
    games_init(ui_data, ui_cfg);
    hd_init(ui_data);
    saves_init(ui_cfg);
    make_default_bg();
    if (!g_games[0].install[0]) { /* the launcher put in the game folder, or a set-up game beside it: find that game */
        char d[PATHMAX];
        snprintf(d, sizeof d, "%s", ui_root);
        if (!gdl_find_install(d)) ui_setup_default_dir(d, sizeof d);
        if (gdl_find_install(d)) game_set_install(&g_games[0], d);
    }
    char last[64];
    ini_gets(ui_cfg, "Launcher", "LastGame", "darklegacy", last, sizeof last);
    int sel = 0;
    for (int i = 0; i < g_ngames; i++)
        if (!strcmp(g_games[i].id, last)) sel = i;
    ui_select_game(sel);
}

void ui_event(const Event *e) {
    static int eat_up; /* the release of a mouse button that was bound, not a click */
    static long long spun = -1000;
    static float turned; /* when the wheel was bound: the rest of that spin must not scroll the page */
    if (e->type == EV_WHEEL && ui_capture.kind == 1) {
        if (turned * e->wheel < 0) turned = 0;
        turned += e->wheel; /* smooth wheels send parts of a notch */
        if (turned > -1 && turned < 1) return;
        ui_ctl_assign(&g_games[ui_sel], turned > 0 ? "256" : "257");
        turned = 0;
        spun = plat_now_ms();
        return;
    }
    if (e->type == EV_DOWN) turned = 0;
    if (e->type == EV_WHEEL && plat_now_ms() - spun < 250) {
        spun = plat_now_ms();
        return;
    }
    if (e->type == EV_DOWN && ui_capture.kind == 1) { /* the left mouse button (the platform says which physical one) */
        char b[16];
        snprintf(b, sizeof b, "%d", e->vk ? e->vk : 1);
        ui_ctl_assign(&g_games[ui_sel], b);
        eat_up = 1;
        return;
    }
    if (e->type == EV_UP && eat_up) {
        eat_up = 0;
        ui_mouse_down = 0;
        return;
    }
    if (e->type == EV_MOVE || e->type == EV_DOWN || e->type == EV_UP) {
        ui_mouse_x = e->x;
        ui_mouse_y = e->y;
    }
    if (e->type == EV_DOWN) {
        ui_mouse_down = 1;
        ui_mouse_press = 1;
    }
    if (e->type == EV_UP) {
        if (ui_mouse_down) ui_mouse_click = 1;
        ui_mouse_down = 0;
        ui_active_id = 0;
    }
    if (e->type == EV_WHEEL) ui_wheel += e->wheel;
    if (e->type == EV_KEY && ui_capture.kind) { /* the Controls page is waiting for an input */
        Game *g = &g_games[ui_sel];
        char b[16];
        if (e->vk == 27)
            ui_capture.kind = 0;
        else if (e->vk == 8 || e->vk == 46)
            ui_ctl_assign(g, "");
        else if (ui_capture.kind == 1 && e->vk) {
            snprintf(b, sizeof b, "%d", e->vk);
            ui_ctl_assign(g, b);
        }
        return;
    }
    if (e->type == EV_KEY && ui_left_on) {
        if (e->key == K_ESC)
            ui_left_on = 0;
        else if (e->key == K_ENTER)
            ui_left_go();
        return;
    }
    if (e->type == EV_KEY && ui_page == P_NEWS) {
        ui_news_key(e->key, e->vk);
        return;
    }
    if (e->type == EV_KEY && ui_page == P_SAVES && ui_ren_hero()) {
        ui_ren_key(e->key, e->vk);
        return;
    }
    if (e->type == EV_KEY && !e->key) return;
    if (e->type == EV_KEY) {
        if (e->key == K_ESC && ui_b_open && ui_page == P_CONTROLS) {
            ui_bind_close();
            return;
        }
        if (e->key == K_ESC) {
            if ((proc_running() && ui_busy()) || hd_downloading())
                ui_status("Still working: stop it first, or close the window.", 0);
            else
                ui_quit = 1;
        }
        if (e->key == K_DOWN || e->key == K_UP) {
            int p = ui_page;
            do p = (p + (e->key == K_DOWN ? 1 : P_COUNT - 1)) % P_COUNT;
            while (!page_on(&g_games[ui_sel], p));
            ui_set_page(p);
        }
        if (ui_page != P_PLAY && (e->key == K_LEFT || e->key == K_RIGHT)) ui_gs_nudge = e->key == K_LEFT ? -1 : 1;
        if (e->key == K_LEFT && ui_page == P_PLAY) ui_select_game((ui_sel + g_ngames - 1) % g_ngames);
        if (e->key == K_RIGHT && ui_page == P_PLAY) ui_select_game((ui_sel + 1) % g_ngames);
    }
}

int ui_frame(Image *canvas, float scale) {
    ui_canvas = canvas;
    ui_scale = scale;
    gfx_noclip(ui_canvas);
    aw.on = 0;
    gfx_clear(ui_canvas, C_BG);
    ui_hot_id = 0;
    background();
    ui_setup_poll();
    ui_update_poll();
    ui_extras_poll();
    ui_left_poll();
    music_poll();
    int over = ui_left_on, click = ui_mouse_click;
    float at[2] = { ui_mouse_x, ui_mouse_y }; /* under the notice the page is only a picture */
    if (over) {
        ui_mouse_x = ui_mouse_y = -1;
        ui_mouse_click = ui_mouse_press = 0;
        ui_wheel = 0;
    }
    switch (ui_page) {
    case P_PLAY: play_page(); break;
    case P_CONTROLS: ui_controls_page(); break;
    case P_AUDIO: ui_audio_page(); break;
    case P_GRAPHICS: ui_graphics_page(); break;
    case P_RULES: ui_rules_page(); break;
    case P_OPTIONS: ui_options_page(); break;
    case P_EXTRAS: ui_extras_page(); break;
    case P_SAVES: ui_saves_page(); break;
    case P_SETUP: ui_setup_page(); break;
    case P_LOG: ui_log_page(); break;
    case P_NEWS: ui_news_page(); break;
    case P_LAUNCHER: ui_launcher_page(); break;
    }
    sidebar();
    if (over) {
        ui_mouse_x = at[0];
        ui_mouse_y = at[1];
        ui_mouse_click = click;
        ui_left_draw();
    }
    if (ui_status_text[0] && plat_now_ms() - g_status_t < 5000) {
        float w = ui_text_width(F_REG, 14, 0, ui_status_text) + 40;
        ui_rect(LW - 56 - w, 20, w, 40, 4, HEX(0x201e25, 240));
        ui_outline(LW - 56 - w, 20, w, 40, 4, 1, ui_alpha(ui_accent, 200));
        ui_text(F_REG, 14, 0, LW - 56 - w + 20, 31, C_PAPER, ui_status_text);
    }
    ui_mouse_click = 0;
    ui_mouse_press = 0;
    ui_wheel = 0;
    ui_gs_nudge = 0;
    Game *g = &g_games[ui_sel];
    long long now = plat_now_ms();
    return (ui_page == P_PLAY && g->n_shots > 1 && now - g_shot_t < 650) || ui_active_id ||
           (ui_page == P_NEWS && ui_news_held()) || ui_capture.kind == 2;
}
