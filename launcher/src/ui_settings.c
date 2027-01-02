/* Gauntlet Launcher: the pages with the game's own settings (see ui.h). */
#include "ui.h"

/* ---- the game's own settings: the same pages as its Options menu, in the files it reads at start (port/host/settings.h,
 * coop.h): game.ini, coop.ini and graphics.ini in the game folder. Keys, ranges and defaults here must stay equal to
 * port/host/settings.c ---- */
static const int gs_sizes[][2] = {
    { 640, 480 },   { 800, 600 },   { 1024, 768 },  { 1280, 720 },  { 1280, 960 },  { 1600, 900 },
    { 2560, 720 },  { 1600, 1200 }, { 1920, 1080 }, { 1920, 1440 }, { 2560, 1080 }, { 2560, 1440 },
    { 3840, 1080 }, { 3440, 1440 }, { 3840, 1600 }, { 5120, 1440 }, { 3840, 2160 }
}; /* smallest to largest; as pc_wsize in the game (options.c) */
static char *gs_file(const GSet *s, char *out) {
    if (!s->file)
        snprintf(out, PATHMAX + 64, "%s", ui_cfg);
    else
        snprintf(out, PATHMAX + 64, "%s/%s", g_games[ui_sel].install, s->file);
    return out;
}
int ui_gs_get(const GSet *s) {
    char f[PATHMAX + 64];
    int v = ini_geti(gs_file(s, f), s->sec, s->key, s->def);
    if (s->own) v = ui_who_geti(&g_games[ui_sel], s->own, v);
    if (!s->file && v < 0) v = s->def; /* -1 from a backup: never chosen */
    if (s->kind == GS_PICK) {
        int i = 0;
        while (i < s->n && s->vals[i] != v) i++;
        if (i == s->n) v = s->def;
    } /* none of the choices: the game takes its default too */
    return v;
}
static void gs_put(const GSet *s, int v) {
    char f[PATHMAX + 64];
    int own = s->own && ui_who >= 0;
    if (own ? !ini_seti(ui_who_file(&g_games[ui_sel], f), "Hero", s->own, v) : !ini_seti(gs_file(s, f), s->sec, s->key, v))
        ui_status("Couldn't write %s", f);
}
static int gs_arrow(int id, float x, float y, int right, int enabled) {
    int hv = enabled && ui_inside(x, y, 32, 32);
    if (hv) ui_hot_id = id;
    ui_rect(x, y, 32, 32, 3, hv ? C_BTN_HOV : C_BTN);
    ui_outline(x, y, 32, 32, 3, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE);
    float cx = x + 16, cy = y + 16, d = right ? 3.5f : -3.5f;
    Color c = enabled ? C_TEXT2 : ui_alpha(C_DIM, 120);
    gfx_line(ui_canvas, X(cx - d), X(cy - 6), X(cx + d), X(cy), 2 * ui_scale, c);
    gfx_line(ui_canvas, X(cx + d), X(cy), X(cx - d), X(cy + 6), 2 * ui_scale, c);
    return hv && ui_mouse_click;
}
int ui_gs_bare;    /* 1: the row is part of a larger panel and draws no box of its own */
int ui_gs_nudge;   /* Left (-1) or Right (1) was pressed: for the bar under the pointer */
static int gs_hit; /* GS_BUTTON: the id of the row whose button was pressed */
/* the resolutions of the monitor picked on the Graphics page (graphics.ini's Monitor), looked up again every few seconds */
static int res_list[96][2], res_n, res_own;
static void res_look(void) {
    static int of = -1;
    static long long at;
    GSet m = { "", NULL, "graphics.ini", "Graphics", "Monitor", GS_STEP, 0 };
    int v = ui_gs_get(&m);
    if (res_n && v == of && plat_now_ms() - at < 3000) return;
    of = v;
    at = plat_now_ms();
    res_n = plat_resolutions(v, res_list, 96, &res_own);
}
static int gfx_get(const char *key, int def) {
    GSet k = { "", NULL, "graphics.ini", "Graphics", key, GS_STEP, def };
    return ui_gs_get(&k);
}
static int res_at(void) { /* the chosen one's place in the list; its own also for one this monitor doesn't have, as in the game */
    int w = gfx_get("ResolutionWidth", 0), h = gfx_get("ResolutionHeight", 0);
    res_look();
    for (int i = 0; w && i < res_n; i++)
        if (res_list[i][0] == w && res_list[i][1] == h) return i;
    return res_own;
}
/* Render scale's number: the percent and what the game draws at with it (pic_rect and fb_size in port/host/gfx_gl.c) */
#define SCALE_MAX 16384
static void scale_text(int percent, char *out, int cap) {
    int w, h, wide = gfx_get("Widescreen", 1), sm = gfx_get("ScaleMode", 0), sc = gfx_get("Arcade", 0);
    const HdInfo *in = hd_info(HD_SCENES);
    if (gfx_get("DisplayMode", 0) == 1) {
        int i = res_at();
        w = res_list[i][0];
        h = res_list[i][1];
    } else {
        w = gfx_get("WindowWidth", 1280);
        h = gfx_get("WindowHeight", 960);
    }
    if (sc && (in->state == HD_VALID || (in->state == HD_PARTIAL && !(in->lack & sc)))) {
        w = sc == 2 && wide ? 1706 : 1280;
        h = 960;
    } /* the tube's own size */
    else if (wide) {
        if (w > h * 32 / 9) w = h * 32 / 9;
        if (w < h * 4 / 3) h = w * 3 / 4;
    } else if (sm == 1 && w >= 640 && h >= 480) {
        int k = w / 640 < h / 480 ? w / 640 : h / 480;
        w = 640 * k;
        h = 480 * k;
    } else if (sm != 2) {
        if (h * 4 / 3 > w)
            h = w * 3 / 4;
        else
            w = h * 4 / 3;
    }
    w = (int)((double)w * percent / 100 + .5);
    h = (int)((double)h * percent / 100 + .5);
    int most = w > SCALE_MAX || h > SCALE_MAX;
    char much[16]; /* today's cards go to 16384 a side; on one that can't, the game draws less and says so */
    if (w > SCALE_MAX) {
        h = (int)((double)h * SCALE_MAX / w);
        w = SCALE_MAX;
    }
    if (h > SCALE_MAX) {
        w = (int)((double)w * SCALE_MAX / h);
        h = SCALE_MAX;
    }
    if (most)
        snprintf(much, sizeof much, "Max");
    else
        snprintf(much, sizeof much, "%d%%", percent);
    snprintf(out, cap, "%s (%d x %d)", much, w, h);
}
static int is_scale(const GSet *s) { return s->kind == GS_SLIDE && !strcmp(s->key, "RenderScale"); }
static float slide_room(const GSet *s) {
    return is_scale(s) ? ui_text_width(F_REG, 14, 0, "400% (16384 x 8640)") + 16 : 62;
} /* a bar's number, right of it */
static float TWH(int f, float px, float lh, float w, const char *s) {
    lh += (ui_text_px(px) - px) * .8f;
    return text_wrap(ui_canvas, f, X(ui_text_px(px)), X(lh), 0, 0, X(w), 0, s, 0) / ui_scale;
} /* how high TWRAP gets */
#define HELP_LH 17
static float help_more(float w, const char *s) {
    float one = HELP_LH + (ui_text_px(12.5f) - 12.5f) * .8f, h = TWH(F_REG, 12.5f, HELP_LH, w, s) - one;
    return h > .5f ? h : 0;
} /* what the lines after the first need */
/* how a setting stands in this width: a long help text wraps, and buttons side by side that leave no room for the words become <
 * value > */
typedef struct {
    int kind;
    float bw, tw, h;
} GFit; /* the control's own width, the words' width, the row's height without the gap */
static GFit gs_fit(const GSet *s, float w) {
    GFit f = { s->kind, 0, 0, 58 };
    for (;;) {
        f.bw = f.kind == GS_SLIDE ? w > 900 ? 420 : w > 560 ? 240 : 170 : w > 560 ? 170 : 130;
        if (is_scale(s)) f.bw = w > 900 ? 360 : w > 560 ? 180 : 110;
        float ctl = f.kind == GS_SWITCH   ? 46
                    : f.kind == GS_BUTTON ? 112
                    : f.kind == GS_PICK   ? s->n * 112 - 6
                    : f.kind == GS_SLIDE  ? f.bw + slide_room(s)
                                          : f.bw + 72;
        f.tw = w - 18 - 16 - ctl - 18;
        float more = s->help ? help_more(f.tw, s->help) : 0;
        if (f.kind == GS_PICK && (ui_text_width(F_MED, 15, 0, s->label) > f.tw || more > 30)) {
            f.kind = GS_STEP;
            continue;
        }
        f.h += more;
        return f;
    }
}
static void gs_draw(int id, float x, float y, float w, float h, const GSet *s, int enabled) {
    GFit ft = gs_fit(s, w);
    int v = s->kind == GS_BUTTON ? 0 : ui_gs_get(s), hov = ui_inside(x, y, w, h);
    float cy = y + h / 2, rx = x + w - 18, ty = y + (h - ft.h) / 2;
    if (hov) ui_hot_id = id;
    if (!ui_gs_bare) {
        ui_rect(x, y, w, h, 4, HEX(0x19171c, 225));
        ui_outline(x, y, w, h, 4, 1, C_BOX_LINE);
    }
    ui_text(F_MED, 15, 0, x + 18, s->help ? ty + 10 : cy - 10, enabled ? C_PAPER : ui_alpha(C_DIM, 150), s->label);
    if (s->help) ui_text_wrap(F_REG, 12.5f, HELP_LH, x + 18, ty + 32, ft.tw, enabled ? C_DIM : ui_alpha(C_DIM, 120), s->help);
    if (s->kind == GS_BUTTON) {
        if (ui_button(id + 1, rx - 112, cy - 16, 112, 32, s->names[0], 0, enabled)) {
            gs_hit = id;
            ui_mouse_click = 0;
        }
    } else if (s->kind == GS_SWITCH) {
        ui_rect_across(rx - 46, cy - 13, 46, 26, 13, v ? ui_accent : HEX(0x38343f, 255), v ? ui_accent2 : HEX(0x2c2a30, 255));
        gfx_circle(ui_canvas, X(v ? rx - 13 : rx - 33), X(cy), X(10), HEX(0xf1eadb, 255));
        if (hov && ui_mouse_click && enabled) gs_put(s, !v);
    } else if (ft.kind == GS_PICK) {
        float bw = 112, bx = rx + 6 - s->n * bw;
        for (int i = 0; i < s->n; i++) {
            int on = v == s->vals[i];
            float px = bx + i * bw;
            int hv = enabled && ui_inside(px, cy - 16, bw - 6, 32);
            ui_rect(px, cy - 16, bw - 6, 32, 3, on && enabled ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
            ui_outline(px, cy - 16, bw - 6, 32, 3, 1, on && enabled ? ui_accent : C_BTN_LINE);
            float tw = ui_text_width(F_REG, 13.5f, 0, s->names[i]);
            ui_text(F_REG, 13.5f, 0, px + (bw - 6 - tw) / 2, cy - 9,
                    !enabled ? ui_alpha(C_DIM, 150)
                    : on     ? HEX(0xffffff, 255)
                             : C_TEXT2,
                    s->names[i]);
            if (hv && ui_mouse_click) gs_put(s, s->vals[i]);
        }
    } else if (s->kind == GS_SLIDE) {
        int step = s->step ? s->step : 1;
        char t[40];
        float bw = ft.bw, bx = rx - slide_room(s) - bw;
        if (enabled && ui_mouse_press && ui_inside(bx - 12, y, bw + 24, h)) ui_active_id = id;
        if (ui_active_id == id || (enabled && ui_mouse_press && ui_inside(bx - 12, y, bw + 24, h))) {
            float p = (ui_mouse_x - bx) / bw;
            p = p < 0 ? 0 : p > 1 ? 1 : p;
            int nv = s->lo + (int)(p * (s->hi - s->lo) / step + .5f) * step;
            if (nv != v) {
                gs_put(s, nv);
                v = nv;
            }
        }
        if (ui_gs_nudge && hov && enabled && !ui_active_id) { /* Left and Right move the bar under the pointer, 5% at a time */
            int st = s->step ? s->step : 13, k = v - s->lo,
                nv = s->lo + (ui_gs_nudge > 0 ? k / st + 1 : (k + st - 1) / st - 1) * st;
            nv = nv < s->lo ? s->lo : nv > s->hi ? s->hi : nv;
            if (nv != v) {
                gs_put(s, nv);
                v = nv;
            }
            ui_gs_nudge = 0;
        }
        float p = (v - s->lo) / (float)(s->hi - s->lo);
        p = p < 0 ? 0 : p > 1 ? 1 : p;
        ui_rect(bx, cy - 4, bw, 8, 4, C_WELL);
        ui_outline(bx, cy - 4, bw, 8, 4, 1, C_BTN_LINE);
        if (p > 0) ui_rect_across(bx, cy - 4, bw * p, 8, 4, ui_accent2, ui_accent);
        if (s->lo < 100 && s->hi > 100 && s->step)
            ui_rect(bx + bw * (100 - s->lo) / (s->hi - s->lo) - 1, cy - 9, 2, 18, 0,
                    enabled ? C_TEXT2 : ui_alpha(C_DIM, 120)); /* 100%, the original's */
        gfx_circle(ui_canvas, X(bx + bw * p), X(cy), X(ui_active_id == id ? 11 : 9.5f), HEX(0xf1eadb, 255));
        if (is_scale(s))
            scale_text(v, t, sizeof t);
        else
            snprintf(t, sizeof t, "%d%%", s->step ? v : (v * 100 + 127) / 255);
        ui_text(F_REG, 14, 0, rx - ui_text_width(F_REG, 14, 0, t), cy - 9, C_TEXT2, t);
    } else { /* GS_STEP, GS_SIZE, and GS_PICK where it is narrow */
        int n = s->n, at = -1;
        char t[32];
        float bw = ft.bw;
        if (s->kind == GS_SIZE) {
            GSet hh = *s;
            hh.key = "WindowHeight";
            hh.def = 960;
            int vh = ui_gs_get(&hh);
            n = sizeof gs_sizes / sizeof gs_sizes[0];
            for (int i = 0; i < n; i++)
                if (gs_sizes[i][0] == v && gs_sizes[i][1] == vh) at = i;
            snprintf(t, sizeof t, "%d x %d", v, vh);
            int go = 0;
            if (gs_arrow(id + 1, rx - bw - 72, cy - 16, 0, enabled && at != 0)) go = -1;
            if (gs_arrow(id + 2, rx - 32, cy - 16, 1, enabled && at != n - 1)) go = 1;
            if (go) {
                if (at < 0) {
                    for (at = 0; at < n - 1 && gs_sizes[at][0] * gs_sizes[at][1] < v * vh; at++) {}
                    if (go < 0 && at > 0) at--;
                } else
                    at += go; /* a size of one's own: the listed one next to it */
                gs_put(s, gs_sizes[at][0]);
                gs_put(&hh, gs_sizes[at][1]);
            }
        } else if (s->kind == GS_RES) { /* 0 in the file: the monitor's own */
            at = res_at();
            n = res_n;
            snprintf(t, sizeof t, at == res_own ? "%d x %d (default)" : "%d x %d", res_list[at][0], res_list[at][1]);
            int go = 0;
            if (gs_arrow(id + 1, rx - bw - 72, cy - 16, 0, enabled && at != 0)) go = -1;
            if (gs_arrow(id + 2, rx - 32, cy - 16, 1, enabled && at != n - 1)) go = 1;
            if (go) {
                GSet hh = *s;
                hh.key = "ResolutionHeight";
                at += go;
                gs_put(s, at == res_own ? 0 : res_list[at][0]);
                gs_put(&hh, at == res_own ? 0 : res_list[at][1]);
            }
        } else {
            for (int i = 0; i < n; i++)
                if (s->vals[i] == v) at = i;
            if (at >= 0 && s->names)
                snprintf(t, sizeof t, "%s", s->names[at]);
            else
                snprintf(t, sizeof t, s->names ? "%d" : "%d%%", v);
            int go = 0;
            if (gs_arrow(id + 1, rx - bw - 72, cy - 16, 0, enabled && at != 0)) go = -1;
            if (gs_arrow(id + 2, rx - 32, cy - 16, 1, enabled && at != n - 1)) go = 1;
            if (go) {
                if (at < 0) {
                    for (at = n - 1; at > 0 && s->vals[at] > v; at--) {}
                    if (go > 0 && at < n - 1) at++;
                } else
                    at += go;
                gs_put(s, s->vals[at]);
            }
        }
        ui_rect(rx - bw - 36, cy - 16, bw, 32, 3, C_WELL);
        ui_outline(rx - bw - 36, cy - 16, bw, 32, 3, 1, C_BTN_LINE);
        ui_centred(F_REG, 13.5f, rx - 36 - bw + 4, cy, bw - 8, enabled ? C_TEXT2 : ui_alpha(C_DIM, 150), t);
    }
}
float ui_gs_row(int id, float x, float y, float w, const GSet *s, int enabled) {
    float h = gs_fit(s, w).h;
    gs_draw(id, x, y, w, h, s, enabled);
    return h + 8;
}
/* settings side by side: as many columns as this width has room for, fewer with larger text. A line is as high as its highest
 * setting */
#define COL_GAP 16
int ui_gs_cols(float w) {
    int n = (int)((w + COL_GAP) / (430 + 90 * ui_grow + COL_GAP));
    return n < 1 ? 1 : n > 3 ? 3 : n;
}
float ui_gs_grid(int id, float x, float y, float w, int cols, const GSet *s, int n,
                 const int *en) { /* ids go up by 4; en NULL: all can be changed */
    if (cols > n) cols = n;
    float cw = (w - (cols - 1) * COL_GAP) / cols, y0 = y;
    for (int i = 0; i < n; i += cols) {
        float h = 0;
        for (int k = i; k < n && k < i + cols; k++) {
            float o = gs_fit(&s[k], cw).h;
            if (o > h) h = o;
        }
        for (int k = i; k < n && k < i + cols; k++)
            gs_draw(id + k * 4, x + (k - i) * (cw + COL_GAP), y, cw, h, &s[k], en ? en[k] : 1);
        y += h + 8;
    }
    return y - y0;
}
float ui_gs_grid_h(float w, int cols, const GSet *s, int n) { /* how high gs_grid gets */
    if (cols > n) cols = n;
    float cw = (w - (cols - 1) * COL_GAP) / cols, y = 0;
    for (int i = 0; i < n; i += cols) {
        float h = 0;
        for (int k = i; k < n && k < i + cols; k++) {
            float o = gs_fit(&s[k], cw).h;
            if (o > h) h = o;
        }
        y += h + 8;
    }
    return y;
}
/* the part of a page below its title: it scrolls, with a bar beside it, when it is higher than the window. sc_begin gives the y
 * to draw from */
static struct {
    float top, total[P_COUNT];
    int click, press;
} sc;
float ui_scroll_begin(float top) {
    float x = 276, w = LW - 276 - 56, view = LH - top - 24, full = sc.total[ui_page], maxs = full - view,
          *s = &ui_scroll[ui_page];
    if (maxs < 0) maxs = 0;
    if (ui_inside(x, top, LW - x, view) && ui_wheel != 0) {
        *s -= ui_wheel * 60;
        ui_wheel = 0;
    }
    float bx = LW - 36, bh = full > 0 ? view * view / full : view;
    if (bh < 40) bh = 40;
    if (maxs > 0 && ui_mouse_press && ui_inside(bx - 10, top, 26, view)) ui_active_id = 3960;
    if (maxs > 0 && ui_active_id == 3960) *s = (ui_mouse_y - top - bh / 2) / (view - bh) * maxs;
    if (*s > maxs) *s = maxs;
    if (*s < 0) *s = 0;
    if (maxs > 0) {
        ui_rect(bx, top, 6, view, 3, C_WELL);
        ui_rect(bx, top + (view - bh) * *s / maxs, 6, bh, 3, ui_active_id == 3960 ? ui_accent : C_BTN_LINE_HOV);
    }
    sc.top = top;
    sc.click = ui_mouse_click;
    sc.press = ui_mouse_press;
    if (!ui_inside(x, top, w, view)) ui_mouse_click = ui_mouse_press = 0;
    gfx_clip((int)X(x - 4), (int)X(top), (int)X(w + 8), (int)X(view));
    return top - *s;
}
void ui_scroll_end(float y) {
    sc.total[ui_page] = y + ui_scroll[ui_page] - sc.top;
    ui_mouse_click = sc.click;
    ui_mouse_press = sc.press;
    gfx_noclip(ui_canvas);
}
void ui_scroll_quit(void) {
    ui_mouse_click = sc.click;
    ui_mouse_press = sc.press;
    gfx_noclip(ui_canvas);
} /* the page isn't drawn to its end this time */
/* the title of a settings page; 0 when there is no game folder yet */
int ui_gs_head(const char *title, const char *text) {
    Game *g = &g_games[ui_sel];
    float x = 276, y = 44;
    char eb[96];
    snprintf(eb, sizeof eb, "%s  ·  %s", g->title, title);
    ui_upper(eb);
    ui_eyebrow(x, y, eb);
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, title);
    if (g->state != G_READY) {
        ui_text(F_REG, 15, 0, x, y + 78, C_WARN, "Choose the game folder on the Set up page first.");
        return 0;
    }
    ui_text(F_REG, 15, 0, x, y + 78, C_TEXT2, text);
    return 1;
}
/* whose settings Controls and Game Options show and change */
float ui_controls_who(int id, float x, float y, float w) {
    int n, k = 0, at = -1;
    const SaveHero *h = saves_heroes(&n), *ok[256];
    char t[96] = "Your first profile";
    for (int i = 0; i < n && k < 256; i++)
        if (h[i].state == SV_OK) {
            if (h[i].num == ui_who) at = k;
            ok[k++] = &h[i];
        }
    if (at >= 0)
        snprintf(t, sizeof t, "%s  ·  Level %d %s %s", ok[at]->name, ok[at]->level, saves_color(ok[at]->color),
                 saves_class(ok[at]->cls));
    const char *help =
        at < 0 ? "No profile is saved yet. What you set here goes to the first one you make."
        : ui_who == ui_who_player1(&g_games[ui_sel])
            ? "Player 1's profile. Its controls are the same with any controller. The arrows go to your other profiles."
            : "Another profile's own controls, the same with any controller and as any player.";
    float bw = 330, rx = x + w - 18, tw = w - 18 - 16 - (bw + 72) - 18, hh = 58 + help_more(tw, help), cy = y + hh / 2;
    ui_rect(x, y, w, hh, 4, HEX(0x19171c, 235));
    ui_outline(x, y, w, hh, 4, 1, ui_accent);
    ui_text(F_MED, 15, 0, x + 18, y + 10, C_PAPER, "Settings for");
    ui_text_wrap(F_REG, 12.5f, HELP_LH, x + 18, y + 32, tw, C_DIM, help);
    int go = 0;
    if (gs_arrow(id, rx - bw - 72, cy - 16, 0, !ui_capture.kind && at > 0)) go = -1;
    if (gs_arrow(id + 1, rx - 32, cy - 16, 1, !ui_capture.kind && at >= 0 && at < k - 1)) go = 1;
    ui_rect(rx - bw - 36, cy - 16, bw, 32, 3, C_WELL);
    ui_outline(rx - bw - 36, cy - 16, bw, 32, 3, 1, C_BTN_LINE);
    ui_centred(F_MED, 14, rx - 36 - bw + 8, cy, bw - 16, C_PAPER, t);
    if (go) {
        at += go;
        ui_who = ok[at]->num;
        ui_picked = 1;
        ui_mouse_click = 0;
    }
    return hh + 8;
}
/* settings that stand on the Controls page, as in the game */
float ui_controls_mouse(float x, float y, float w) { /* the aim mode's key changes the first too, while playing */
    static const char *const n_cur[] = { "Steel", "Gilded", "Blackened", "Painted" };
    static const GSet s[] = {
        { "Cursor Aim", "On: the hero faces and attacks toward the mouse pointer. Off: attacks go where the hero is walking.",
          "controls.ini", "Keyboard", "CursorAim", GS_SWITCH, 1, .own = "CursorAim" },
        { "Mouse Pointer", "The gauntlet pointer's finish; its color follows your hero", "graphics.ini", "Graphics", "Cursor",
          GS_PICK, 0, 0, 0, 0, v0123, n_cur, 4, "MousePointer" }
    };
    int en[2] = { !ui_capture.kind, !ui_capture.kind };
    return ui_gs_grid(3220, x, y, w, ui_gs_cols(w), s, 2, en);
}
float ui_controls_rumble(float x, float y, float w) {
    static const GSet s = {
        "Rumble", "The controller shakes when the hero is hit", "game.ini", "Player1", "Rumble", GS_SWITCH, 1, .own = "Rumble"
    };
    return ui_gs_row(3230, x, y, w, &s, !ui_capture.kind);
}
/* a hero has all twelve slots of their own, or none (pad.c) */
static int slots_own(Game *g) { return ui_who_geti(g, "ItemSlot1", -1) >= 0; }
static void slots_put(Game *g, const int *v) {
    char f[PATHMAX + 64], key[16];
    int own = ui_who >= 0;
    if (own)
        ui_who_file(g, f);
    else
        snprintf(f, sizeof f, "%s/game.ini", g->install);
    for (int i = 0; i < 12; i++) {
        snprintf(key, sizeof key, "ItemSlot%d", i + 1);
        if (ini_geti(f, own ? "Hero" : "Player1", key, own ? -1 : 0) != v[i] &&
            !ini_seti(f, own ? "Hero" : "Player1", key, v[i])) {
            ui_status("Couldn't write %s", f);
            return;
        }
    }
}
/* what the grid is used with: the D-pad's four actions move, Attack uses, Turbo closes (port/host/itembar.c), each on the button
 * this player has it on. The game says the same (pad.c pc_pad_grid_help) */
static const char *grid_help(Game *g) {
    static char out[200];
    static const int row[6] = { 0, 1, 8, 9, 10, 11 };
    static const unsigned dpad[6] = { 0, 0, 1, 2, 4, 8 };
    const char *t[6];
    int cross = 1, all = 1;
    char v[CTL_SLOTS][24], open[48];
    for (int i = 0; i < 6; i++) {
        unsigned first = 0;
        int same = 0;
        ui_ctl_get(g, ui_ctl_sec(1), ui_ctl_row(1, row[i]), v);
        for (int s = 0; s < 2; s++) {
            unsigned id = ui_bind_button(1, v[s]);
            if (!first) first = id;
            if (id && id == dpad[i]) same = 1;
        }
        t[i] = first ? ui_button_text(ui_pad_fam(), first) : i == 0 ? "Attack" : i == 1 ? "Turbo" : "";
        if (i > 1) {
            cross &= same;
            all &= first != 0;
        }
    }
    if (cross)
        snprintf(open, sizeof open, "the D-pad opens");
    else if (all)
        snprintf(open, sizeof open, "%s %s %s %s open", t[2], t[3], t[4], t[5]);
    else
        snprintf(open, sizeof open, "the item buttons open");
    snprintf(out, sizeof out, "Bar: a row of slots that turns. Grid: %s the slots, %s uses, %s closes.", open, t[0], t[1]);
    return out;
}
/* special items: how each device picks them, and which item is kept in which box (the game's Item Slots page). The names are in
 * the order of port/host/itemicon.c, whose numbers from 1 are what ItemSlot1-12 hold; by_name is that list sorted, without the
 * second Speed */
float ui_controls_items(float x, float y, float w, int pad) {
    static const char *const n_it[] = { "Bar", "Grid" };
    static const int v_it[] = { 1, 2 };
    static const char *const names[] = { "Any item",
                                         "Fire Amulet",
                                         "Electric Amulet",
                                         "Light Amulet",
                                         "Acid Amulet",
                                         "Three Way Shot",
                                         "Super Shot",
                                         "Reflective Shot",
                                         "Five Way Shot",
                                         "Thunder Hammer",
                                         "Rapid Fire",
                                         "Gas Mask",
                                         "Invulnerable",
                                         "Reflective Shield",
                                         "Halo",
                                         "Gold Invulnerable",
                                         "Fire Shield",
                                         "Electric Shield",
                                         "Speed",
                                         "Levitation",
                                         "X Ray",
                                         "Invisible",
                                         "Stop Time",
                                         "Fire Breath",
                                         "Acid Breath",
                                         "Electric Breath",
                                         "Phoenix",
                                         "Growth",
                                         "Shrink Enemies",
                                         "Pojo",
                                         "Boss Horns",
                                         "Boss Mask",
                                         "Right Gauntlet",
                                         "Left Gauntlet",
                                         "Speed",
                                         "Turbo",
                                         "Mikey",
                                         "Hand Of Death",
                                         "Health Vampire" };
    static const unsigned char by_name[] = { 0,  4,  24, 30, 31, 2,  25, 17, 1,  23, 16, 8,  11, 15, 27, 14, 37, 38, 21,
                                             12, 33, 19, 3,  36, 26, 29, 10, 13, 7,  32, 28, 18, 22, 6,  5,  9,  35, 20 };
    static const signed char at[12][2] = { { 0, -1 }, { 1, 0 },   { 0, 1 },  { -1, 0 }, { 1, -1 }, { 1, 1 },
                                           { -1, 1 }, { -1, -1 }, { 0, -2 }, { 2, 0 },  { 0, 2 },  { -2, 0 } };
    static int box = -1, whom = -1;
    float y0 = y;
    char key[16], f[PATHMAX + 64];
    const char *sec = "Player1";
    Game *g = &g_games[ui_sel];
    int v[12];
    if (whom != ui_who) {
        whom = ui_who;
        box = -1;
    }
    ui_eyebrow(x, y + 6, "SPECIAL ITEMS");
    y += 30;
    snprintf(f, sizeof f, "%s/game.ini", g_games[ui_sel].install);
    GSet s = { "Special items",
               pad ? grid_help(g) : "Bar: a row of slots that turns. Grid: Previous and Next Item go through the slots.",
               "game.ini",
               sec,
               pad ? "ItemsController" : "ItemsKeyboard",
               GS_PICK,
               ini_geti(f, sec, "Items", 1) == 2 ? 2 : 1,
               0,
               0,
               0,
               v_it,
               n_it,
               2,
               pad ? "ItemsController" : "ItemsKeyboard" };
    static int open; /* closed at first, so that the page stays short: a page of its own in the game */
    int bar = ui_gs_get(&s) == 1,
        en[2] = { !ui_capture.kind, !ui_capture.kind }; /* the bar's slots in a row, the grid's as a diamond */
    const char *press[1] = { open ? "Close" : "Customize" };
    GSet two[2] = { s,
                    { bar ? "Bar slots" : "Grid slots",
                      bar ? "Choose the items on the bar and their order, and keep slots for items you don't have yet"
                          : "Choose which item goes where in the grid, and keep slots for items you don't have yet",
                      .kind = GS_BUTTON, .names = press } };
    gs_hit = 0;
    y += ui_gs_grid(3310, x, y, w, ui_gs_cols(w), two, 2, en);
    if (gs_hit) {
        open = !open;
        box = -1;
        gs_hit = 0;
    }
    if (!open) return y - y0;
    ui_text(F_REG, 13, 0, x, y + 4, C_DIM,
            box < 0
                ? bar ? "The bar from left to right; after 12 comes 1 again. Click a slot to choose its item. The grid uses the "
                        "same slots."
                      : "Click a slot to choose its item. The bar uses the same slots, in the order of their numbers."
                : "Now click the item for the lit slot. One that is in another slot trades places.");
    for (int i = 0; i < 12; i++) {
        snprintf(key, sizeof key, "ItemSlot%d", i + 1);
        v[i] = slots_own(g) ? ui_who_geti(g, key, 0) : ini_geti(f, sec, key, 0);
        if (v[i] < 0 || v[i] > 38) v[i] = 0;
    }
    y += 32;
    float st = w / 5;
    for (int i = 0; bar && i < 12; i++) {
        char t[8];
        snprintf(t, sizeof t, "%d", i + 1);
        float bw = w / 12 - 6, px = x + i * w / 12 + 3;
        int hv = !ui_capture.kind && ui_inside(px, y, bw, 58);
        if (hv) ui_hot_id = 3320 + i;
        ui_rect(px, y, bw, 58, 3, i == box ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
        ui_outline(px, y, bw, 58, 3, 1, i == box ? ui_accent : v[i] ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = ui_text_width(F_MED, 15, 0, t);
        ui_text(F_MED, 15, 0, px + (bw - tw) / 2, y + 8, i == box ? HEX(0xffffff, 255) : C_TEXT2, t);
        float sz = 12.5f;
        tw = ui_text_width(F_REG, sz, 0, names[v[i]]);
        while (tw > bw - 10 && sz > 8) {
            sz -= 0.5f;
            tw = ui_text_width(F_REG, sz, 0, names[v[i]]);
        }
        ui_text(F_REG, sz, 0, px + (bw - tw) / 2, y + 32, i == box ? HEX(0xffffff, 255) : v[i] ? C_PAPER : C_DIM, names[v[i]]);
        if (hv && ui_mouse_click) {
            box = box == i ? -1 : i;
            ui_mouse_click = 0;
        }
    }
    for (int i = 0; !bar && i < 12; i++) {
        char t[48];
        snprintf(t, sizeof t, "%d   %s", i + 1, names[v[i]]);
        float bw = st - 8, px = x + (at[i][0] + 2) * st + 4, py = y + (at[i][1] + 2) * 44;
        int hv = !ui_capture.kind && ui_inside(px, py, bw, 36);
        if (hv) ui_hot_id = 3320 + i;
        ui_rect(px, py, bw, 36, 3, i == box ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
        ui_outline(px, py, bw, 36, 3, 1, i == box ? ui_accent : v[i] ? C_BTN_LINE_HOV : C_BTN_LINE);
        float tw = ui_text_width(F_REG, 13.5f, 0, t);
        ui_text(F_REG, 13.5f, 0, px + (bw - tw) / 2, py + 9, i == box ? HEX(0xffffff, 255) : v[i] ? C_PAPER : C_DIM, t);
        if (hv && ui_mouse_click) {
            box = box == i ? -1 : i;
            ui_mouse_click = 0;
        }
    }
    if (ui_button(3318, bar ? x + 3 : x, y + (bar ? 68 : 4 * 44), st - 8, 36, "Reset slots", 0, !ui_capture.kind)) {
        memset(v, 0, sizeof v);
        slots_put(g, v);
        box = -1;
    }
    y += bar ? 68 + 44 + 10 : 5 * 44 + 10;
    if (box >= 0) {
        int n = (int)sizeof by_name;
        for (int i = 0; i < n; i++) {
            int id = by_name[i];
            float bw = st - 8, px = x + (i % 5) * st + 4, py = y + (i / 5) * 38;
            int on = v[box] == id, hv = !ui_capture.kind && ui_inside(px, py, bw, 32);
            if (hv) ui_hot_id = 3340 + i;
            ui_rect(px, py, bw, 32, 3, on ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
            ui_outline(px, py, bw, 32, 3, 1, on ? ui_accent : C_BTN_LINE);
            float tw = ui_text_width(F_REG, 13.5f, 0, names[id]);
            ui_text(F_REG, 13.5f, 0, px + (bw - tw) / 2, py + 7, on ? HEX(0xffffff, 255) : C_TEXT2, names[id]);
            if (hv && ui_mouse_click) {
                for (int k = 0; id && k < 12; k++)
                    if (k != box && v[k] == id) v[k] = v[box];
                v[box] = id;
                slots_put(g, v);
                box = -1;
                ui_mouse_click = 0;
                break;
            }
        }
        y += (n + 4) / 5 * 38 + 10;
    }
    return y - y0;
}
void ui_audio_page(void) {
    static const char *const n_st[] = { "Mono", "Stereo" };
    static const GSet s[] = { { "Music volume", NULL, "game.ini", "Audio", "MusicVolume", GS_SLIDE, 128, 0, 255, 0 },
                              { "Sfx volume", "Everything but the music", "game.ini", "Audio", "SfxVolume", GS_SLIDE, 128, 0, 255,
                                0 },
                              { "Sound", NULL, "game.ini", "Audio", "Stereo", GS_PICK, 1, 0, 0, 0, v0123, n_st, 2 } };
    if (!ui_gs_head("Audio", GS_APPLY)) return;
    float w = LW - 276 - 56, y = ui_scroll_begin(156);
    ui_scroll_end(y + ui_gs_grid(3000, 276, y, w, ui_gs_cols(w), s, 3, NULL));
}
void ui_rules_page(void) {
    static const char *const n_mp[] = { "Off", "Shots stun", "Shots hurt" };
    static const GSet s[] = {
        { "Party cameras", "Leave the group and get your own window", "coop.ini", "Coop", "PartyCameras", GS_SWITCH, 1 },
        { "Revive", "Bring fallen heroes back, slower each time", "coop.ini", "Coop", "Revive", GS_SWITCH, 0 },
        { "Shared loot", "Gold is split evenly between all heroes", "coop.ini", "Coop", "SharedLoot", GS_SWITCH, 1 },
        { "Shared XP", "XP is split evenly, lower levels catch up", "coop.ini", "Coop", "SharedXP", GS_SWITCH, 1 },
        { "Coop scaling", "More heroes, stronger foes, more gold and XP", "coop.ini", "Coop", "VeteranMode", GS_SWITCH, 1 },
        { "Hero collision", "Off lets heroes walk through each other", "coop.ini", "Coop", "HeroCollision", GS_SWITCH, 0 },
        { "Friendly fire", "What your attacks do to other heroes", "coop.ini", "Coop", "MultiplayerMode", GS_PICK, 0, 0, 0, 0,
          v0123, n_mp, 3 }
    };
    if (!ui_gs_head("Coop Rules", GS_APPLY " Online, the host's rules count.")) return;
    float w = LW - 276 - 56, y = ui_scroll_begin(156);
    ui_scroll_end(y + ui_gs_grid(3100, 276, y, w, ui_gs_cols(w), s, 7, NULL));
}
void ui_options_page(void) {
    static const GSet s[] = { { "Compass", "Shows the way in the levels", "game.ini", "Game", "Compass", GS_SWITCH, 0 },
                              { "Shop descriptions", "Stay on an item in the shop: a small scroll says what it does", "game.ini",
                                "Game", "ShopHelp", GS_SWITCH, 1 },
                              { "Active items", "Shows the items in use above each hero, with the time left", "game.ini", "Game",
                                "ActiveItems", GS_SWITCH, 1 },
                              { "Streamer mode", "Online: hides the invite code, passwords and addresses on screen", "game.ini",
                                "Game", "StreamerMode", GS_SWITCH, 0 } };
    static const GSet p[] = { { "Auto aim", "Shots turn toward the nearest enemy", "game.ini", "Player1", "AutoAim", GS_SWITCH, 1,
                                .own = "AutoAim" },
                              { "Auto attack", "The hero attacks an enemy they walk into", "game.ini", "Player1", "AutoAttack",
                                GS_SWITCH, 1, .own = "AutoAttack" } };
    float x = 276, w = LW - 276 - 56, y;
    int cols = ui_gs_cols(w);
    if (!ui_gs_head("Game Options", GS_APPLY)) return;
    ui_who_look(&g_games[ui_sel]);
    y = ui_scroll_begin(156);
    y += ui_gs_grid(3200, x, y, w, cols, s, 4, NULL);
    y += 16;
    ui_eyebrow(x, y + 8, "EACH PROFILE'S OWN");
    y += 30;
    y += ui_controls_who(3240, x, y, w);
    ui_scroll_end(y + ui_gs_grid(3260, x, y, w, cols, p, 2, NULL));
}
/* on the HQ Extras page (extras_page), and part of the Graphics page's Reset All */
void ui_graphics_page(void) {
    static const char *const n_dm[] = { "Windowed", "Fullscreen" }, *const n_sc[] = { "Fit", "Pixel perfect", "Stretch" },
                             *const n_uf[] = { "Smooth", "Sharp" }, *const n_ms[] = { "Off", "2x", "4x", "8x" },
                             *const n_tx[] = { "Original", "Smooth", "Smooth mipmaps" },
                             *const n_an[] = { "Off", "2x", "4x", "8x", "16x" }, *const n_fr[] = { "30",       "60",
                                                                                                   "90",       "120",
                                                                                                   "144",      "165",
                                                                                                   "240",      "Match monitor",
                                                                                                   "Unlimited" },
                             *const n_mo[] = { "Main", "1",  "2",  "3",  "4",  "5",  "6",  "7", "8",
                                               "9",    "10", "11", "12", "13", "14", "15", "16" };
    static const int v_fr[] = { 30, 60, 90, 120, 144, 165, 240, -1, 0 }, v_ms[] = { 0, 2, 4, 8 }, v_an[] = { 1, 2, 4, 8, 16 },
                     v_mo[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
#define G(label, help, key, kind, def, ...)                                                                                      \
    { label, help, "graphics.ini", "Graphics", key, kind, def, __VA_ARGS__ }
    static GSet s[] = {
        G("Display mode", "Play in a window or on the whole screen", "DisplayMode", GS_PICK, 0, 0, 0, 0, v0123, n_dm, 2),
        G("Monitor", "Which screen the game opens on", "Monitor", GS_STEP, 0, 0, 0, 0, v_mo, n_mo, 1),
        G("Resolution", "The size of the window", "WindowWidth", GS_SIZE, 1280, 0),
        G("Widescreen", "Fills wide and ultra-wide screens with more of the level", "Widescreen", GS_SWITCH, 1, 0),
        G("Scaling", "How the original picture shape fills the screen", "ScaleMode", GS_PICK, 0, 0, 0, 0, v0123, n_sc, 3),
        G("Frame rate", "How many pictures per second. The original ran at 30", "FrameRate", GS_STEP, 60, 0, 0, 0, v_fr, n_fr, 9),
        G("VSync", "Stops the picture from tearing. Can feel slower", "VSync", GS_SWITCH, 1, 0),
        G("Show FPS", "Shows the frame rate in a corner of the picture", "ShowFPS", GS_SWITCH, 0, 0),
        G("UI scale", "Size of the heroes' health and gold panels", "UIScale", GS_SLIDE, 100, 50, 200, 5),
        G("Render scale", "Above 100% is sharper but needs a faster PC", "RenderScale", GS_SLIDE, 100, 50, 400, 5),
        G("Scaling filter", "How a smaller picture is made larger", "UpscaleFilter", GS_PICK, 0, 0, 0, 0, v0123, n_uf, 2),
        G("Anti-aliasing", "Smooths jagged edges", "MSAA", GS_STEP, 0, 0, 0, 0, v_ms, n_ms, 4),
        G("Textures", "How surfaces look up close and far away", "TextureFilter", GS_STEP, 0, 0, 0, 0, v0123, n_tx, 3),
        G("Anisotropic", "Keeps floors sharp in the distance", "Anisotropy", GS_STEP, 1, 0, 0, 0, v_an, n_an, 5),
        G("Brightness", "Makes everything lighter or darker", "Brightness", GS_SLIDE, 100, 50, 150, 5),
        G("Contrast", "Difference between light and dark", "Contrast", GS_SLIDE, 100, 50, 150, 5),
        G("Saturation", "How strong the colors are", "Saturation", GS_SLIDE, 100, 0, 200, 5),
        G("Gamma", "Makes dark places easier to see", "Gamma", GS_SLIDE, 100, 50, 200, 5)
    };
#undef G
    enum { N = sizeof s / sizeof s[0], DISPLAY = 9 };
    float x = 276, w = LW - 276 - 56, cw = (w - COL_GAP) / 2;
    int cols = ui_gs_cols(w), nm = plat_monitor_count();
    if (nm > 16) nm = 16;
    if (!ui_gs_head("Graphics", GS_APPLY)) return;
    s[1].n = nm + 1;
    int full = ui_gs_get(&s[0]) == 1;
    res_look();
    s[2].key = full ? "ResolutionWidth" : "WindowWidth";
    s[2].kind = full ? GS_RES : GS_SIZE;
    s[2].def = full ? 0 : 1280;
    s[2].help =
        full ? "What the monitor is set to while you play" : "The size of the window"; /* the monitor's, or the window's size */
    int en[N];
    for (int i = 0; i < N; i++) en[i] = 1; /* as the game's pages: lines that do nothing with the others are greyed */
    en[1] = nm > 1;
    en[2] = !full || res_n > 1;
    en[4] = !ui_gs_get(&s[3]);
    en[10] = ui_gs_get(&s[9]) < 100;
    en[13] = ui_gs_get(&s[12]) == 2;
    if (ui_button(3399, x + w - 150, 60, 150, 36, "Reset All", 0,
                  1)) { /* the same as Reset All in the game's Graphics menu, the HQ Interface and the scene too */
        for (int i = 0; i < N; i++) gs_put(&s[i], s[i].def);
        gs_put(&hq_sw, hq_sw.def);
        for (int i = 0; i < SCENE_N; i++) gs_put(&scene_set[i], scene_set[i].def);
        static const char *const pair[4] = { "WindowWidth", "WindowHeight", "ResolutionWidth", "ResolutionHeight" };
        for (int i = 0; i < 4; i++) {
            GSet hh = s[2];
            hh.key = pair[i];
            gs_put(&hh, i == 0 ? 1280 : i == 1 ? 960 : 0);
        }
        ui_status("Graphics, the HQ Interface and the scene are back to the defaults.", 0);
    }
    /* two columns: a group in each; else one group below the other */
    static const char *const head[2] = { "DISPLAY", "PICTURE" };
    float y = ui_scroll_begin(152), low = y;
    for (int c = 0; c < 2; c++) {
        int at = c * DISPLAY, n = c ? N - DISPLAY : DISPLAY, side = cols == 2;
        float gx = x + side * c * (cw + COL_GAP), gy = side ? y : low + c * 14;
        ui_eyebrow(gx, gy + 8, head[c]);
        gy += 34;
        gy += ui_gs_grid(3300 + at * 4, gx, gy, side ? cw : w, side ? 1 : cols, &s[at], n, &en[at]);
        if (gy > low) low = gy;
    }
    ui_scroll_end(low);
}
