/* Gauntlet Launcher: the Controls page (see ui.h). */
#include "ui.h"
#include "../../port/host/padart.h"

/* ---- whose controls: they belong to the hero, not to a device or a player's number. Shown is the profile player 1 used last
 * ([Player1] Profile in game.ini, which the game writes; else the one saved last), until another is picked. g_who -1: nothing is
 * saved yet, and what is set goes to the first hero the game saves (controls.ini, [Player1] in game.ini, Cursor in graphics.ini);
 * else the number of a saved hero, whose controls are in an ini file beside the save, hero_NNNN.gdlctl (port/sdk/pad.c): [Hero]
 * settings, [Keyboard] and [Controller] with Own=1 as in controls.ini ---- */
int ui_who = -1, ui_picked;
char *ui_who_file(Game *g, char *out) {
    snprintf(out, PATHMAX + 64, "%s/save/heroes/hero_%04d.gdlctl", g->install, ui_who);
    return out;
}
static const SaveHero *who_hero(void) {
    int n;
    const SaveHero *h = saves_heroes(&n);
    for (int i = 0; i < n; i++)
        if (h[i].num == ui_who && h[i].state == SV_OK) return &h[i];
    return NULL;
}
static int who_own(Game *g, const char *sec) {
    char f[PATHMAX + 64];
    return ui_who >= 0 && ini_geti(ui_who_file(g, f), sec, "Own", 0) == 1;
}
/* one of the settings, by its name in [Hero]; def: from the shared files */
int ui_who_geti(Game *g, const char *key, int def) {
    char f[PATHMAX + 64];
    return ui_who < 0 ? def : ini_geti(ui_who_file(g, f), "Hero", key, def);
}

/* ---- controls: the keys and controller buttons, one kind of device at a time ---- */
UiCapture ui_capture; /* kind 1: waiting for a key, 2: for a controller button */
/* the file with the binds that count: controls.ini, or the hero's when they have their own for this kind of device */
static char *ctl_file(Game *g, const char *sec, char *out) {
    if (who_own(g, sec)) return ui_who_file(g, out);
    snprintf(out, PATHMAX + 64, "%s/controls.ini", g->install);
    return out;
}
/* before a hero's first change: their own copy of all binds of that kind of device */
static void ctl_take(Game *g, const char *sec) {
    if (ui_who < 0 || who_own(g, sec)) return;
    char from[PATHMAX + 64], to[PATHMAX + 64], b[64];
    int pad = !strcmp(sec, "Controller");
    ctl_file(g, sec, from);
    ui_who_file(g, to);
    for (int i = 0; i < (pad ? ctl_npad : ctl_nkeys); i++) {
        const CtlAction *a = ui_ctl_row(pad, i);
        ini_gets(from, sec, a->key, a->def, b, sizeof b);
        ini_set(to, sec, a->key, b);
    }
    if (!pad)
        for (int i = 0; i < 5; i++) ini_set(to, sec, ctl_old_keys[i][0], "");
    ini_set(to, sec, pad ? "Sticks" : "Wheel", pad ? "2" : "1");
    if (!ini_set(to, sec, "Own", "1")) ui_status("Couldn't write %s", to);
}
void ui_ctl_get(Game *g, const char *sec, const CtlAction *a, char v[CTL_SLOTS][24]) {
    char f[PATHMAX + 64], b[64];
    ini_gets(ctl_file(g, sec, f), sec, a->key, a->def, b, sizeof b);
    ctl_split(b, v);
}
static void ctl_put(Game *g, const char *sec, const CtlAction *a, char v[CTL_SLOTS][24]) {
    char f[PATHMAX + 64], b[96] = "";
    for (int i = 0; i < CTL_SLOTS; i++)
        if (v[i][0]) {
            if (b[0]) strcat(b, ",");
            strcat(b, v[i]);
        }
    ctl_take(g, sec);
    ini_set(ctl_file(g, sec, f), sec, a->key, b);
    if (!strcmp(sec, "Controller")) ini_set(f, sec, "Sticks", "2"); /* set as the rows say (ctl_sticks) */
}
/* older controls.ini files bound A/Y/X/B/L and the actions separately: put each button's keys into its action's row
 * (button keys first, then the action's own, three at most) and leave the button empty, so the game sees one bind */
static void ctl_migrate(Game *g) {
    char f[PATHMAX + 64];
    ctl_file(g, "Keyboard", f);
    for (int i = 0; i < 5; i++) {
        char old[64];
        ini_gets(f, "Keyboard", ctl_old_keys[i][0], "\x01", old, sizeof old);
        if (!strcmp(old, "")) continue; /* already one bind */
        const CtlAction *a = NULL;
        for (int k = 0; k < ctl_nkeys; k++)
            if (!strcmp(ctl_keys[k].key, ctl_old_keys[i][1])) a = &ctl_keys[k];
        if (!a) continue;
        if (strcmp(old, "\x01")) { /* the file binds the button: merge */
            char ov[CTL_SLOTS][24], av[CTL_SLOTS][24], nv[CTL_SLOTS][24] = { { 0 } };
            int n = 0;
            ctl_split(old, ov);
            char cur[64];
            ini_gets(f, "Keyboard", a->key, "\x01", cur, sizeof cur);
            if (strcmp(cur, "\x01"))
                ctl_split(cur, av);
            else {
                av[0][0] = av[1][0] = av[2][0] = 0;
                const char *d = strrchr(a->def, ',');
                if (d) snprintf(av[0], 24, "%s", d + 1);
            } /* no action key yet: its mouse button */
            for (int k = 0; k < 2 * CTL_SLOTS && n < CTL_SLOTS; k++) {
                const char *x = k < CTL_SLOTS ? ov[k] : av[k - CTL_SLOTS];
                if (!x[0]) continue;
                int dup = 0;
                for (int m = 0; m < n; m++)
                    if (!strcmp(nv[m], x)) dup = 1;
                if (!dup) snprintf(nv[n++], 24, "%s", x);
            }
            ctl_put(g, "Keyboard", a, nv);
        } else { /* no file entry: the defaults, written out */
            char cur[64];
            ini_gets(f, "Keyboard", a->key, "\x01", cur, sizeof cur);
            if (!strcmp(cur, "\x01")) ini_set(f, "Keyboard", a->key, a->def);
        }
        ini_set(f, "Keyboard", ctl_old_keys[i][0], "");
    }
}
/* files from before the wheel could be bound: it gets its default job, Previous and Next item, beside the keys there, as the
 * game does when it reads such a file (pad.c wheel_key_add). A full row, or a wheel that has a job, stays as it is */
static int ctl_uses(Game *g, int pad, int except, const char *val);
static void ctl_wheel(Game *g) {
    char f[PATHMAX + 64];
    ctl_file(g, "Keyboard", f);
    if (!plat_exists(f) || ini_geti(f, "Keyboard", "Wheel", 0)) return;
    static const char *const job[2][2] = { { "DLeft", "256" }, { "DRight", "257" } };
    for (int j = 0; j < 2; j++) {
        if (ctl_uses(g, 0, -1, job[j][1])) continue;
        for (int i = 0; i < ctl_nkeys; i++)
            if (!strcmp(ctl_keys[i].key, job[j][0])) {
                char v[CTL_SLOTS][24];
                ui_ctl_get(g, "Keyboard", &ctl_keys[i], v);
                for (int k = 0; k < CTL_SLOTS; k++)
                    if (!v[k][0]) {
                        snprintf(v[k], 24, "%s", job[j][1]);
                        ctl_put(g, "Keyboard", &ctl_keys[i], v);
                        break;
                    }
            }
    }
    ini_set(f, "Keyboard", "Wheel", "1");
}
const char *ui_ctl_sec(int pad) { return pad ? "Controller" : "Keyboard"; }
const CtlAction *ui_ctl_row(int pad, int i) { return pad ? &ctl_pad[i] : &ctl_keys[i]; }
static char b_note[160];
static long long b_noted; /* what the last press on the bind screen did */
static void ctl_say(const char *fmt, const char *a, const char *b) {
    snprintf(b_note, sizeof b_note, fmt, a, b);
    b_noted = plat_now_ms();
}
void ui_ctl_assign(Game *g, const char *val) { /* the captured key or button goes to its slot; an empty val clears it */
    int pad = ui_capture.kind == 2, moved = -1;
    const CtlAction *a = ui_ctl_row(pad, ui_capture.idx);
    char v[CTL_SLOTS][24], was[24];
    ui_ctl_get(g, ui_ctl_sec(pad), a, v);
    snprintf(was, sizeof was, "%s", v[ui_capture.slot]);
    for (int k = 0; k < CTL_SLOTS; k++)
        if (k != ui_capture.slot && val[0] && !strcmp(v[k], val)) {
            snprintf(v[k], 24, "%s", was);
            was[0] = 0;
        } /* two boxes of one row trade places */
    snprintf(v[ui_capture.slot], 24, "%s", val);
    ctl_put(g, ui_ctl_sec(pad), a, v);
    ui_capture.kind = 0;
    for (int i = 0; val[0] && i < (pad ? ctl_npad : ctl_nkeys); i++) {
        if (i == ui_capture.idx) continue; /* one job per button: the row that had it gets the old one, as in the game */
        char o[CTL_SLOTS][24];
        int hit = 0;
        ui_ctl_get(g, ui_ctl_sec(pad), ui_ctl_row(pad, i), o);
        for (int k = 0; k < CTL_SLOTS; k++)
            if (!strcmp(o[k], val)) {
                snprintf(o[k], 24, "%s", was);
                was[0] = 0;
                hit = 1;
                moved = i;
            }
        if (hit) ctl_put(g, ui_ctl_sec(pad), ui_ctl_row(pad, i), o);
    }
    if (!val[0])
        ctl_say("%s: that box is empty now.%s", a->label, "");
    else if (moved < 0)
        ctl_say("%s is set.%s", a->label, "");
    else {
        char o[CTL_SLOTS][24];
        ui_ctl_get(g, ui_ctl_sec(pad), ui_ctl_row(pad, moved), o);
        ctl_say(o[0][0] ? "%s is set. %s had it, and has the other one now." : "%s is set. %s had it, and has none now.",
                a->label, ui_ctl_row(pad, moved)->label);
    }
}
static int ctl_uses(Game *g, int pad, int except, const char *val) { /* another row has this input too */
    for (int i = 0; i < (pad ? ctl_npad : ctl_nkeys); i++) {
        if (i == except) continue;
        char v[CTL_SLOTS][24];
        ui_ctl_get(g, ui_ctl_sec(pad), ui_ctl_row(pad, i), v);
        for (int k = 0; k < CTL_SLOTS; k++)
            if (!strcmp(v[k], val)) return 1;
    }
    return 0;
}
static void ctl_reset(Game *g, int pad) {
    char f[PATHMAX + 64];
    ctl_take(g, ui_ctl_sec(pad));
    ctl_file(g, ui_ctl_sec(pad), f);
    for (int i = 0; i < (pad ? ctl_npad : ctl_nkeys); i++)
        ini_set(f, ui_ctl_sec(pad), ui_ctl_row(pad, i)->key, ui_ctl_row(pad, i)->def);
    if (!pad)
        for (int i = 0; i < 5; i++) ini_set(f, "Keyboard", ctl_old_keys[i][0], "");
    else
        ini_set(f, "Controller", "Sticks", "2");
    ctl_say("%s: every action is back on its first button.%s", pad ? "Controllers" : "Keyboard and mouse", "");
}

/* ---- the bind screen: every action with its buttons in one list. The drawings are the game's own (port/host/padart.c) ---- */
int ui_b_open, ui_b_fam = -1;
static unsigned b_ids[2][24][CTL_SLOTS]; /* what every action is on, keyboard and controllers */
void ui_centred(int f, float px, float x, float y, float w, Color c,
                const char *s) { /* in a box this wide, smaller when it has to be */
    float tw = ui_text_width(f, px, 0, s);
    while (tw > w && px > 7) {
        px -= .5f;
        tw = ui_text_width(f, px, 0, s);
    }
    ui_text(f, px, 0, x + (w - tw) / 2, y - px * .62f, c, s);
}
static void img_from_rgba(Image *im, const unsigned char *p) {
    for (int i = 0; i < im->w * im->h; i++, p += 4) im->px[i] = RGBA(p[0], p[1], p[2], p[3]);
}
static const Image *b_picture(int fam, float w) { /* made at the size it is shown in */
    static Image im[2];
    static int of[2] = { -1, -1 }, next;
    int pw = (int)(X(w) + .5f), ph = pw * PADART_H / PADART_W;
    for (int i = 0; i < 2; i++)
        if (of[i] == fam && im[i].w == pw) return &im[i];
    int i = next;
    next ^= 1;
    img_free(&im[i]);
    im[i] = img_new(pw, ph);
    of[i] = fam;
    unsigned char *p = malloc((size_t)pw * ph * 4);
    if (p) {
        padart_draw(fam, pw, ph, p);
        img_from_rgba(&im[i], p);
        free(p);
    }
    return &im[i];
}
static void b_sign(int sign, float x, float y, float size, unsigned rgb) {
    static Image im[SIGN_COUNT];
    static unsigned was[SIGN_COUNT];
    Image *m = &im[sign];
    if (!m->w) {
        unsigned char *p = malloc(64 * 64 * 4);
        if (!p) return;
        *m = img_new(64, 64);
        padart_draw_sign(sign, 64, p);
        img_from_rgba(m, p);
        free(p);
        was[sign] = 0xFFFFFF;
    }
    if (was[sign] != rgb) {
        for (int i = 0; i < 64 * 64; i++) m->px[i] = (m->px[i] & 0xFF000000) | rgb;
        was[sign] = rgb;
    }
    gfx_image(ui_canvas, m, X(x), X(y), X(size), X(size), 1);
}
unsigned ui_bind_button(int pad, const char *v) { return !v[0] ? 0 : pad ? ctl_pad_bit(v) : (unsigned)atoi(v); }
static const char *b_name(int fam, unsigned id, char *room, int cap_) {
    const char *t = padart_label(fam, id);
    return fam == PADART_KEYS && (!t[0] || id < 8 || id > 255) ? ctl_key_name((int)id, room, cap_) : t;
}
static void b_glossy(int fam, unsigned id, float x, float y, int pw,
                     int ph) { /* its picture, in pixels of the window; drawn once for every size */
    static struct {
        Image im;
        int fam, used;
        unsigned id;
    } made[128];
    static int now;
    char room[32];
    const char *t = b_name(fam, id, room, sizeof room);
    int i, old = 0;
    if (pw < 1 || ph < 1) return;
    for (i = 0; i < 128; i++) {
        if (made[i].im.w == pw && made[i].im.h == ph && made[i].fam == fam && made[i].id == id) break;
        if (made[i].used < made[old].used) old = i;
    }
    if (i == 128) {
        unsigned char *p = malloc((size_t)pw * ph * 4);
        if (!p) return;
        i = old;
        img_free(&made[i].im);
        made[i].im = img_new(pw, ph);
        made[i].fam = fam;
        made[i].id = id;
        padart_draw_button(fam, id, t, pw, ph, p);
        img_from_rgba(&made[i].im, p);
        free(p);
    }
    made[i].used = ++now;
    gfx_image(ui_canvas, &made[i].im, floorf(x + .5f), floorf(y + .5f), pw, ph, 1);
}
/* a button inside a text (T, TWRAP): BT gives what stands for it there */
static struct {
    int fam;
    unsigned id;
} b_chars[64];
static int b_nchars;
static float b_char_wide(int c) {
    char room[32];
    c -= '!';
    return c < 0 || c >= b_nchars
               ? 0
               : padart_button_wide(b_chars[c].fam, b_chars[c].id, b_name(b_chars[c].fam, b_chars[c].id, room, sizeof room)) +
                     .12f;
}
static void b_char_draw(Image *cv, int c, float x, float y, float h) {
    (void)cv;
    float w = b_char_wide(c) - .12f;
    c -= '!';
    if (w > 0) b_glossy(b_chars[c].fam, b_chars[c].id, x + h * .06f, y, (int)(h * w + .5f), (int)(h + .5f));
}
const char *ui_button_text(int fam, unsigned id) {
    static char out[8][4];
    static int next;
    char *t = out[next++ & 7];
    int i;
    text_pic_wide = b_char_wide;
    text_pic_draw = b_char_draw;
    for (i = 0; i < b_nchars && (b_chars[i].fam != fam || b_chars[i].id != id); i++) {}
    if (i == 64) return ""; /* a handful is all there is */
    if (i == b_nchars) {
        b_chars[i].fam = fam;
        b_chars[i].id = id;
        b_nchars++;
    }
    t[0] = 1;
    t[1] = (char)('!' + i);
    t[2] = 0;
    return t;
}
int ui_pad_fam(void) { /* whose buttons a text shows: the controller picked on Bind Controls, else the connected one */
    static int picked = -1, maker;
    static long long looked;
    long long now = plat_now_ms();
    if (picked < 0) picked = ini_geti(ui_cfg, "Launcher", "ControlsPicture", PADART_KEYS);
    int f = ui_b_fam >= 0 ? ui_b_fam : picked;
    if (f >= 0 && f < PADART_KEYS) return f;
    if (plat_handheld()) return PADART_DECK;
    if (!looked || now - looked > 2000) {
        maker = plat_pad_vendor();
        looked = now;
    }
    return maker == 0x054C ? PADART_PS : maker == 0x057E ? PADART_SWITCH : PADART_XBOX;
}
#define BT_START ui_button_text(ui_pad_fam(), 0x10)
#define BT_KEY(vk) ui_button_text(PADART_KEYS, vk)
static void b_button(int fam, unsigned id, float x, float y, float w, float h) { /* a button as it looks on that controller */
    char room[32];
    int ph = (int)(X(h) + .5f), pw = (int)(ph * padart_button_wide(fam, id, b_name(fam, id, room, sizeof room)) + .5f);
    if (pw > X(w)) pw = (int)X(w);
    ui_rect(x, y, w, h, 4, C_WELL);
    ui_outline(x, y, w, h, 4, 1, C_BTN_LINE);
    b_glossy(fam, id, X(x) + (X(w) - pw) / 2, X(y), pw, ph);
}
static int b_rows(int pad) { return pad ? ctl_npad : ctl_nkeys; }
static void b_load(Game *g) {
    for (int pad = 0; pad < 2; pad++)
        for (int r = 0; r < b_rows(pad); r++) {
            char v[CTL_SLOTS][24];
            ui_ctl_get(g, ui_ctl_sec(pad), ui_ctl_row(pad, r), v);
            for (int s = 0; s < CTL_SLOTS; s++) b_ids[pad][r][s] = s < (pad ? 2 : CTL_SLOTS) ? ui_bind_button(pad, v[s]) : 0;
        }
}
/* the picture; while a controller's button is waited for, one can be clicked */
static void b_device(Game *g, int fam, float x, float y, float w) {
    PadPart p[PADART_PARTS];
    int pad = fam != PADART_KEYS, n = padart_parts(fam, p), asks = pad && ui_capture.kind == 2;
    float k = w / PADART_W;
    char room[32];
    {
        const Image *im = b_picture(fam, w);
        gfx_image(ui_canvas, im, X(x), X(y), im->w, im->h, 1);
    }
    for (int i = 0; i < n; i++) {
        const PadPart *q = &p[i];
        float px = x + q->x * k, py = y + q->y * k, pw = q->w * k, ph = q->h * k, a = 0;
        int used = 0, sign = padart_sign(fam, q->id), round = q->r >= q->w / 2 - .1f && q->w == q->h,
            stick = pad && (q->id == 0x40 || q->id == 0x80);
        for (int r = 0; r < b_rows(pad); r++)
            for (int s = 0; s < CTL_SLOTS; s++)
                if (b_ids[pad][r][s] && padart_same_key(b_ids[pad][r][s], q->id)) used = 1;
        int hv = asks && ui_inside(px, py, pw, ph);
        if (hv) ui_hot_id = 2700 + i;
        if (asks) a = padart_same_key(b_ids[1][ui_capture.idx][ui_capture.slot], q->id) ? .85f : hv ? .7f : .16f;
        for (int l = 0; l < 2; l++) { /* the keys that do something, the light */
            Color c = l == 0 ? ui_alpha(C_GOLD, 70) : ui_alpha(ui_accent, (int)(a * 255));
            if (l == 0 ? pad || !used : a <= 0) continue;
            if (round)
                gfx_circle(ui_canvas, X(px + pw / 2), X(py + ph / 2), X(pw / 2), c);
            else
                ui_rect(px, py, pw, ph, q->r * k, c);
        }
        unsigned back, ink;
        padart_colours(fam, q->id, &back, &ink);
        if (a > .5f) ink = 0xffffff;
        if (sign >= 0)
            b_sign(sign, px + pw * .2f, py + ph * .2f, pw * .6f, ink);
        else if (!stick && (pad || (q->id >= 8 && q->id < 256)))
            ui_centred(F_SEMI, pad ? 12 : 9, px + 1, py + ph / 2, pw - 2, HEX(ink, !used && !pad && a == 0 ? 150 : 255),
                       b_name(fam, q->id, room, sizeof room));
        if (hv && ui_mouse_click) {
            const char *nm = ctl_pad_name(q->id);
            if (nm) {
                ui_ctl_assign(g, nm);
                ui_mouse_click = 0;
                asks = 0;
            }
        } /* for controllers the launcher can't hear */
    }
}
static void b_row(Game *g, float x, float y, float w, float h, int pad, int i) {
    char v[CTL_SLOTS][24];
    int ns = pad ? 2 : CTL_SLOTS, mine = ui_capture.kind == (pad ? 2 : 1) && ui_capture.idx == i,
        over = !ui_capture.kind && ui_inside(x, y, w, h);
    ui_ctl_get(g, ui_ctl_sec(pad), ui_ctl_row(pad, i), v);
    ui_rect(x, y, w, h, 4, mine ? ui_accent_dark : over ? HEX(0x26232b, 240) : HEX(0x19171c, 235));
    ui_outline(x, y, w, h, 4, 1, mine ? ui_accent : over ? C_BTN_LINE_HOV : C_BOX_LINE);
    ui_text(F_MED, 15, 0, x + 18, y + (h - 19) / 2, C_PAPER, ui_ctl_row(pad, i)->label);
    for (int k = 0; k < ns; k++) {
        float bw = pad ? 170 : 128, bh = h - 10, bx = x + w - 6 - (ns - k) * (bw + 8), by = y + 5;
        int on = mine && ui_capture.slot == k, hv = ui_inside(bx, by, bw, bh);
        if (!v[k][0] && k && !v[k - 1][0] && !on) break; /* one empty box is enough */
        if (hv) ui_hot_id = 2200 + i * 4 + k;
        if (on) {
            ui_rect(bx, by, bw, bh, 4, ui_accent);
            ui_outline(bx, by, bw, bh, 4, 1, HEX(0xffffff, 200));
            ui_centred(F_REG, 13.5f, bx + 4, by + bh / 2, bw - 8, HEX(0xffffff, 255), pad ? "Press a button" : "Press a key");
        } else if (v[k][0]) {
            b_button(ui_b_fam, ui_bind_button(pad, v[k]), bx, by, bw, bh);
            if (hv) ui_outline(bx - 2, by - 2, bw + 4, bh + 4, 5, 2, ui_accent);
        } else {
            ui_rect(bx, by, bw, bh, 4, hv ? C_BTN_HOV : C_WELL);
            ui_outline(bx, by, bw, bh, 4, 1, hv ? C_BTN_LINE_HOV : C_BTN_LINE);
            ui_centred(F_REG, 15, bx, by + bh / 2, bw, C_DIM, "+");
        }
        if (hv && ui_mouse_click && ui_capture.kind != 1) {
            ui_capture.kind = pad ? 2 : 1;
            ui_capture.idx = i;
            ui_capture.slot = k;
            ui_capture.held = plat_pad_buttons();
            ui_mouse_click = 0;
        }
    }
}
/* the two button layouts there are to pick, in the order of ctl_pad; the game has the same two (port/sdk/pad.c s_layouts) */
static const char *const b_layout[2][12] = {
    { "A", "B", "X", "Y", "RB,Back", "LT", "RT", "Start", "DUp", "DDown", "DLeft", "DRight" },
    { "A,RB", "B,LB", "X", "Y,RT", "RS,Back", "LS", "LT", "Start", "DUp", "DDown", "DLeft", "DRight" }
};
static int b_same(const char *a, const char *b) { /* the same buttons, in any order */
    char x[CTL_SLOTS][24], y[CTL_SLOTS][24];
    if (ctl_split(a, x) != ctl_split(b, y)) return 0;
    for (int i = 0; i < CTL_SLOTS && x[i][0]; i++) {
        int hit = 0;
        for (int k = 0; k < CTL_SLOTS; k++)
            if (!strcmp(x[i], y[k])) hit = 1;
        if (!hit) return 0;
    }
    return 1;
}
/* "Thumbs on Sticks" had attack on RT and heavy attack on RB up to beta7. A file that is still exactly that follows once, as the
 * game does when it reads it (pad.c sticks_update); binds that were changed stay as they are */
static void ctl_sticks(Game *g) {
    char f[PATHMAX + 64], b[64];
    ctl_file(g, "Controller", f);
    if (!plat_exists(f) || ini_geti(f, "Controller", "Sticks", 0) >= 2) return;
    for (int i = 0; i < ctl_npad; i++) {
        ini_gets(f, "Controller", ctl_pad[i].key, ctl_pad[i].def, b, sizeof b);
        if (!b_same(b, i == 0 ? "A,RT" : i == 3 ? "Y,RB" : b_layout[1][i])) return;
    }
    ini_set(f, "Controller", ctl_pad[0].key, b_layout[1][0]);
    ini_set(f, "Controller", ctl_pad[3].key, b_layout[1][3]);
    ini_set(f, "Controller", "Sticks", "2");
}
/* what a hero's own binds were kept in up to 1.0.0, hero_NNNN.gdlbinds (pad.c HeroBindsFile), becomes the new file, as the game
 * does it */
static void who_convert(Game *g) {
    static const char *const in[23] = { "A",       "B",         "X",         "Y",          "Z",           "L",
                                        "R",       "Start",     "DUp",       "DDown",      "DLeft",       "DRight",
                                        "StickUp", "StickDown", "StickLeft", "StickRight", "QuickAttack", "HeavyAttack",
                                        "Magic",   "Turbo",     "Charge",    "AimMode",    "Chat" };
    static const char *const bt[16] = { "A",    "B",     "X",  "Y",  "LB",  "RB",    "LT",    "RT",
                                        "Back", "Start", "LS", "RS", "DUp", "DDown", "DLeft", "DRight" };
    char f[PATHMAX + 64], old[PATHMAX + 64], t[2048], cb[64], chat[CTL_SLOTS][24];
    int n, o = 0;
    if (ui_who < 0 || plat_exists(ui_who_file(g, f))) return;
    snprintf(old, sizeof old, "%s/save/heroes/hero_%04d.gdlbinds", g->install, ui_who);
    if (!plat_exists(old)) return;
    int d[86];
    unsigned char *raw = plat_read_file(old, 1 << 16, &n);
    int rows = n == 340 ? 23 : n == 328 ? 22 : 0;
    if (raw && rows) memcpy(d, raw, n);
    int ok = raw && rows && !memcmp(raw, "GDLB", 4) && d[1] == 1 && d[2] == n - 12 && d[3];
    free(raw);
    if (!ok) return;
    const int *k = d + 4, *b = k + rows * 3;
    int flags = rows == 23 ? d[3] : 0; /* 2: the wheel has its job; 4: from after the change of Thumbs on Sticks */
    o += snprintf(t + o, sizeof t - o, "[Keyboard]\r\nOwn=1\r\n%s", flags & 2 ? "Wheel=1\r\n" : "");
    for (int i = 0; i < rows; i++) {
        o += snprintf(t + o, sizeof t - o, "%s=", in[i]);
        for (int s = 0, c = 0; s < 3; s++)
            if (k[i * 3 + s]) o += snprintf(t + o, sizeof t - o, "%s%d", c++ ? "," : "", k[i * 3 + s]);
        o += snprintf(t + o, sizeof t - o, "\r\n");
    }
    if (rows == 22) {
        char c[PATHMAX + 64];
        int used = 0;
        snprintf(c, sizeof c, "%s/controls.ini", g->install);
        ini_gets(c, "Keyboard", "Chat", "9", cb, sizeof cb);
        ctl_split(cb, chat);
        for (int i = 0; i < rows * 3; i++)
            if (chat[0][0] && k[i] == atoi(chat[0])) used = 1;
        o += snprintf(t + o, sizeof t - o, "Chat=%s\r\n", used ? "" : cb);
    }
    o += snprintf(t + o, sizeof t - o, "[Controller]\r\nOwn=1\r\n%s", flags & 4 ? "Sticks=2\r\n" : "");
    for (int i = 0; i < 12; i++) {
        o += snprintf(t + o, sizeof t - o, "%s=", in[i]);
        for (int s = 0, c = 0; s < 16; s++)
            if ((unsigned)b[i] & ctl_pad_bit(bt[s])) o += snprintf(t + o, sizeof t - o, "%s%s", c++ ? "," : "", bt[s]);
        o += snprintf(t + o, sizeof t - o, "\r\n");
    }
    plat_write_file(f, t, o, 0);
}
/* the profile player 1 used last; -1: none is saved */
int ui_who_player1(Game *g) {
    char f[PATHMAX + 64];
    snprintf(f, sizeof f, "%s/game.ini", g->install);
    int want = ini_geti(f, "Player1", "Profile", 0) - 1, n, best = -1;
    const SaveHero *h = saves_heroes(&n);
    for (int i = 0; i < n; i++)
        if (h[i].state == SV_OK) {
            if (h[i].num == want) return want;
            if (best < 0 || h[i].time > h[best].time) best = i;
        }
    return best < 0 ? -1 : h[best].num;
}
/* before a page with the hero's settings is drawn: is the hero still there; and files from older versions */
void ui_who_look(Game *g) {
    static long long at;
    static char was[PATHMAX];
    long long now = plat_now_ms();
    if (g->state != G_READY || ui_capture.kind || ui_b_open) return;
    if (!at || now - at >= 2000 || strcmp(was, g->install)) {
        if (strcmp(was, g->install)) ui_picked = 0;
        at = now;
        snprintf(was, sizeof was, "%s", g->install);
        saves_look(g->install, 0);
    }
    if (ui_picked && !who_hero()) ui_picked = 0;
    if (!ui_picked) ui_who = ui_who_player1(g);
    int w = ui_who;
    ui_who = -1;
    ctl_migrate(g);
    ctl_wheel(g);
    ctl_sticks(g);
    ui_who = w; /* one bind per action, the wheel, and the Thumbs on Sticks layout */
    who_convert(g);
    if (who_own(g, "Keyboard")) {
        ctl_migrate(g);
        ctl_wheel(g);
    }
    if (who_own(g, "Controller")) ctl_sticks(g);
}
static int b_layout_now(Game *g) {
    char f[PATHMAX + 64], b[64];
    ctl_file(g, "Controller", f);
    for (int l = 0; l < 2; l++) {
        int same = 1;
        for (int i = 0; i < ctl_npad && same; i++) {
            ini_gets(f, "Controller", ctl_pad[i].key, ctl_pad[i].def, b, sizeof b);
            same = b_same(b, b_layout[l][i]);
        }
        if (same) return l;
    }
    return -1;
}
void ui_bind_close(void) {
    ui_b_open = 0;
    ui_capture.kind = 0;
}

static void bind_page(Game *g) {
    float x = 276, y = 44, w = LW - 276 - 56;
    int pad = ui_b_fam != PADART_KEYS;
    const SaveHero *who = who_hero();
    char eb[96];
    snprintf(eb, sizeof eb, "%s  ·  CONTROLS  ·  %s", g->title, who ? who->name : "your first profile");
    ui_upper(eb);
    ui_eyebrow(x, y, eb);
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Bind Controls");
    if (ui_capture.kind == 2) {
        unsigned now = plat_pad_buttons(), fresh = now & ~ui_capture.held;
        ui_capture.held = now;
        const char *nm = ctl_pad_name(fresh);
        if (nm) ui_ctl_assign(g, nm);
    } /* a newly pressed controller button */
    {
        char ask[160];
        const char *t = pad ? "Click a box, then press the controller button for it. What another action had trades places."
                            : "Click a box, then press the key or mouse button for it. What another action had trades places.";
        if (ui_capture.kind == 1)
            snprintf(ask, sizeof ask, "Press the key or mouse button, or turn the wheel, now. %s stops, %s empties the box.",
                     BT_KEY(27), BT_KEY(8)),
                t = ask;
        else if (ui_capture.kind)
            snprintf(ask, sizeof ask,
                     "Press the controller button now, or click it in the picture. %s stops, %s empties the box.", BT_KEY(27),
                     BT_KEY(8)),
                t = ask;
        else if (b_note[0] && plat_now_ms() - b_noted < 6000)
            t = b_note;
        ui_text(F_REG, 15, 0, x, y + 76, ui_capture.kind ? C_WARN : t == b_note ? C_OK : C_TEXT2, t);
    }
    if (ui_button(2100, x + w - 130, y + 20, 130, 40, "Back", 0, 1)) {
        ui_bind_close();
        ui_mouse_click = 0;
        return;
    }
    float ty = y + 108, top = ty + 52, cw = 384, lw = w - cw - 24, cx = x + lw + 24;
    for (int i = 0; i < PADART_FAMILIES; i++) {
        float bw = (lw + 6) / PADART_FAMILIES, bx = x + i * bw;
        int hv = ui_capture.kind != 1 && ui_inside(bx, ty, bw - 6, 38), on = ui_b_fam == i;
        if (hv) ui_hot_id = 2110 + i;
        ui_rect(bx, ty, bw - 6, 38, 3, on ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
        ui_outline(bx, ty, bw - 6, 38, 3, 1, on ? ui_accent : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
        ui_centred(F_MED, 15, bx + 6, ty + 19, bw - 18, on ? HEX(0xffffff, 255) : C_TEXT2, padart_family(i));
        if (hv && ui_mouse_click && !on) {
            ui_b_fam = i;
            pad = i != PADART_KEYS;
            ui_capture.kind = 0;
            b_note[0] = 0;
            ini_seti(ui_cfg, "Launcher", "ControlsPicture", i);
            ui_mouse_click = 0;
        }
    }
    b_load(g);
    /* beside the list: the picture, the two layouts, and back to the first buttons */
    float dw = cw - 40, dh = dw * PADART_H / PADART_W, cy = top;
    ui_rect(cx, cy, cw, dh + 66, 5, HEX(0x19171c, 235));
    ui_outline(cx, cy, cw, dh + 66, 5, 1, ui_capture.kind == 2 ? ui_accent : C_BOX_LINE);
    b_device(g, ui_b_fam, cx + 20, cy + 16, dw);
    ui_centred(F_REG, 14, cx + 16, cy + dh + 40, cw - 32, C_TEXT2,
               ui_capture.kind == 2 ? "Press it now, or click it here."
               : pad                ? padart_family(ui_b_fam)
                                    : "The keys in gold do something.");
    cy += dh + 82;
    if (pad) {
        static const char *const nm[2] = { "Original", "Thumbs on Sticks" };
        int now = b_layout_now(g);
        float bw = (cw - 40 - 8) / 2;
        ui_rect(cx, cy, cw, 98, 5, HEX(0x19171c, 235));
        ui_outline(cx, cy, cw, 98, 5, 1, C_BOX_LINE);
        ui_text(F_MED, 15, 0, cx + 20, cy + 14, C_PAPER, "Layout");
        for (int l = 0; l < 2; l++) {
            float bx = cx + 20 + l * (bw + 8), by = cy + 44;
            int hv = !ui_capture.kind && ui_inside(bx, by, bw, 38), on = now == l;
            if (hv) ui_hot_id = 2120 + l;
            ui_rect(bx, by, bw, 38, 3, on ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
            ui_outline(bx, by, bw, 38, 3, 1, on ? ui_accent : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
            ui_centred(F_REG, 14, bx + 4, by + 19, bw - 8, on ? HEX(0xffffff, 255) : C_TEXT2, nm[l]);
            if (hv && ui_mouse_click && !on) {
                char f[PATHMAX + 64];
                ctl_take(g, "Controller");
                ctl_file(g, "Controller", f);
                for (int i = 0; i < ctl_npad; i++) ini_set(f, "Controller", ctl_pad[i].key, b_layout[l][i]);
                ini_set(f, "Controller", "Sticks", "2");
                ctl_say(l ? "%s: attack is also on the right shoulder button and heavy attack on the right trigger, so both "
                            "thumbs can stay on the sticks.%s"
                          : "%s: the buttons as on the GameCube.%s",
                        nm[l], "");
                ui_mouse_click = 0;
            }
        }
        cy += 114;
    }
    if (ui_button(2102, cx, cy, cw, 42, pad ? "Reset controllers" : "Reset keyboard and mouse", 0, !ui_capture.kind))
        ctl_reset(g, pad);
    /* the actions, in the order of the game's page */
    static const signed char rp[] = { 0, 3, 2, 1, 5, 4, 6, 8, 9, 10, 11, 7 },
                             rk[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 11 };
    const signed char *ord = pad ? rp : rk;
    int n = pad ? (int)sizeof rp : (int)sizeof rk;
    float pitch = pad ? 52 : 40.5f;
    for (int j = 0; j < n; j++) b_row(g, x, top + j * pitch, lw, pitch - 4, pad, ord[j]);
}
static void bind_open(void) {
    if (ui_b_fam < 0) {
        ui_b_fam = ini_geti(ui_cfg, "Launcher", "ControlsPicture", plat_handheld() ? PADART_DECK : PADART_KEYS);
        if (ui_b_fam < 0 || ui_b_fam >= PADART_FAMILIES) ui_b_fam = PADART_KEYS;
    }
    ui_b_open = 1;
    b_note[0] = 0;
    ui_mouse_click = 0;
}
void ui_controls_page(void) {
    Game *g = &g_games[ui_sel];
    float x = 276, y = 44, w = LW - 276 - 56;
    static int pad = -1; /* whose settings are shown */
    if (pad < 0) pad = plat_handheld();
    ui_who_look(g);
    if (ui_b_open && g->state == G_READY) {
        bind_page(g);
        return;
    }
    char eb[96];
    snprintf(eb, sizeof eb, "%s  ·  CONTROLS", g->title);
    ui_upper(eb);
    ui_eyebrow(x, y, eb);
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Controls");
    if (g->state != G_READY) {
        ui_text(F_REG, 15, 0, x, y + 78, C_WARN, "Choose the game folder on the Set up page first.");
        return;
    }
    ui_text(F_REG, 15, 0, x, y + 78, C_TEXT2, "Changes apply the next time the game starts.");
    float yy = ui_scroll_begin(y + 112);
    yy += ui_controls_who(3300, x, yy, w) + 6;
    static const char *const which[2] = { "Keyboard / Mouse", "Controller" };
    for (int i = 0; i < 2; i++) {
        float bw = 220, bx = x + i * bw;
        int hv = ui_inside(bx, yy, bw, 40), on = pad == i;
        if (hv) ui_hot_id = 2110 + i;
        ui_rect(bx, yy, bw, 40, 3, on ? ui_accent_dark : hv ? C_BTN_HOV : C_BTN);
        ui_outline(bx, yy, bw, 40, 3, 1, on ? ui_accent : hv ? C_BTN_LINE_HOV : C_BTN_LINE);
        ui_centred(F_MED, 15, bx, yy + 20, bw, on ? HEX(0xffffff, 255) : C_TEXT2, which[i]);
        if (hv && ui_mouse_click && !on) {
            pad = i;
            ui_mouse_click = 0;
        }
    }
    yy += 50;
    if (!pad) {
        yy += ui_controls_mouse(x, yy, w) + 2;
    } else
        yy += ui_controls_rumble(x, yy, w) + 2;
    yy += ui_controls_items(x, yy, w, pad) + 8;
    {
        char how[320];
        snprintf(how, sizeof how,
                 pad ? "Xbox, PlayStation, Switch Pro and most other controllers work.\nEvery player picks a device in the game: "
                       "press %s on a controller, or %s on the keyboard, to join."
                     : "Every player picks a device in the game: press %s on a controller, or %s on the keyboard, to join. "
                       "Change Input in the pause menu moves a player to another one; there %s picks the keyboard and mouse too.",
                 BT_START, BT_KEY(13), BT_KEY(1));
        yy += ui_text_wrap(F_REG, 13, 19, x, yy, w, C_DIM, how);
    }
    yy += 14;
    {
        int hv = ui_inside(x, yy, w, 176);
        if (hv) ui_hot_id = 2105; /* the way to the bind screen */
        ui_rect(x, yy, w, 176, 5, hv ? HEX(0x211f25, 240) : HEX(0x19171c, 230));
        ui_outline(x, yy, w, 176, 5, 1, hv ? ui_accent : C_BOX_LINE);
        ui_text(F_SEMI, 22, 0, x + 28, yy + 30, C_PAPER, "Bind Controls");
        ui_text_wrap(F_REG, 14, 20, x + 28, yy + 66, 400, C_TEXT2,
                     "Choose the button for every action, for your controller and your keyboard.");
        if (ui_button(2106, x + 28, yy + 122, 190, 40, "Open", 1, 1)) bind_open();
        float pw = 288;
        for (int i = 0; i < 2; i++) {
            int f = i ? ui_pad_fam() : PADART_KEYS;
            const Image *im = b_picture(f, pw);
            gfx_image(ui_canvas, im, X(x + w - (2 - i) * (pw + 24)), X(yy + 13), im->w, im->h, 1);
        }
        if (hv && ui_mouse_click) bind_open();
        yy += 184;
    }
    ui_scroll_end(yy);
    if (ui_b_open) ui_mouse_click = 0;
}
