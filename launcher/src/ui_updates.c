/* Gauntlet Launcher: updates and the What's new page (see ui.h). */
#include "ui.h"
#include "../../port/host/notes_text.h"

/* ---- updates (setup\update.ps1): look for a newer release on GitHub, show its notes, swap it in, restart, and run the
 * setup ---- */
UiUpdate ui_update; /* on: 1 looking, 2 installing; again: BetaVersions changed while looking */
int ui_update_have(void) {
    char p[PATHMAX + 64], v[64];
    snprintf(p, sizeof p, "%s/" UPDATE_FILE, ui_root);
    ui_read_line(ui_root, VERSION_FILE, v, sizeof v);
    return v[0] && plat_exists(p);
}
/* beta versions: until the player chooses, a beta copy is offered the next beta and a finished version only finished ones */
int ui_betas_def(void) {
    char v[64];
    ui_read_line(ui_root, VERSION_FILE, v, sizeof v);
    return strchr(v, '-') != NULL;
}
int ui_betas_on(void) {
    int v = ini_geti(ui_cfg, "Launcher", "BetaVersions", -1);
    return v < 0 ? ui_betas_def() : v != 0;
}
int ui_update_run(const char *script, const char *what, char *err, int cap) {
    char cmd[PATHMAX * 3], root[PATHMAX];
    snprintf(root, sizeof root, "%s", ui_root);
#ifdef _WIN32
    for (char *q = root; *q; q++)
        if (*q == '/') *q = '\\';
    snprintf(cmd, sizeof cmd, "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\\%s\\update.ps1\" -Root \"%s\" %s",
             root, script, root, what);
#elif defined LAUNCHER_LINUX
    char a[PATHMAX + 32], q[2][PATHMAX + 64];
    snprintf(a, sizeof a, "%s/%s/update.py", root, script);
    snprintf(cmd, sizeof cmd, "exec python3 -I %s --root %s %s", ui_quoted(q[0], sizeof q[0], a),
             ui_quoted(q[1], sizeof q[1], root), what);
#else
    snprintf(cmd, sizeof cmd, "\"%s/%s/update_test.sh\" %s", root, script, what);
#endif
    return proc_start(cmd, ui_root, err, cap);
}
void ui_update_start(int install,
                     int quiet) { /* quiet: the look at the launcher's start says nothing unless there is a new version */
    char err[256];
    if (proc_running() || (install && hd_downloading())) {
        if (!quiet) ui_status("Wait until the current task is done.", 0);
        return;
    }
    ui_update.pct = 0;
    ui_update.err[0] = 0;
    ui_update.quiet = quiet;
    snprintf(ui_update.msg, sizeof ui_update.msg, "Starting the update...");
    char what[32];
    snprintf(what, sizeof what, "%s -Betas %d", install ? "-Install" : "-Check", ui_betas_on());
    if (!ui_update_run("setup", what, err, sizeof err)) {
        if (!quiet) ui_status("%s", err);
        return;
    }
    ui_update.on = install ? 2 : 1;
    if (install) {
        ui_setup.done = 0;
        ui_setup_open();
    }
}
/* ---- What's new: the release notes of the versions between this one and the one on offer. They come from GitHub with the look
 * for updates (setup/update.ps1 and update.py) as "notes: <version>", then "note: <base64>" lines; notes_text.h, which the game
 * uses too, makes lines of it. ---- */
int ui_news_on(void) { return ui_update.ver[0] && ui_update.on != 2; } /* there is a version to read about */
int ui_news_held(void) { return nw.held; }                             /* a controller scrolls it: draw on */
void ui_news_open(void) {
    ui_scroll[P_NEWS] = 0;
    nw.focus = 1;
    nw.pad = ~0u;
    nw.held = 0;
}
static void news_leave(void) { ui_set_page(ui_from); }
static void news_go(int which) {
    if (which)
        news_leave();
    else
        ui_update_start(1, 0);
} /* 0: Update, 1: Later */
void ui_news_key(int key, int vk) {
    float *s = &ui_scroll[P_NEWS]; /* (the page keeps it in its limits) */
    if (key == K_UP)
        *s -= 90;
    else if (key == K_DOWN)
        *s += 90;
    else if (vk == 33)
        *s -= 560;
    else if (vk == 34)
        *s += 560;
    else if (vk == 36)
        *s = 0;
    else if (vk == 35)
        *s = 1e6f;
    else if (key == K_LEFT)
        nw.focus = 0;
    else if (key == K_RIGHT)
        nw.focus = 1;
    else if (key == K_TAB)
        nw.focus = !nw.focus;
    else if (key == K_ESC)
        news_leave();
    else if (key == K_ENTER)
        news_go(nw.focus);
}
/* a controller, where it doesn't come as keys and a pointer (plat_linux.c does that): only while the window is in front */
static void news_pad(void) {
#ifndef LAUNCHER_LINUX
    unsigned char keys[256];
    long long now = plat_now_ms();
    float dt = now - nw.t > 100 ? .1f : (now - nw.t) / 1000.f;
    nw.t = now;
    if (!plat_keys(keys)) {
        nw.pad = ~0u;
        nw.held = 0;
        return;
    }
    unsigned b = plat_pad_buttons(), fresh = b & ~nw.pad;
    nw.pad = b;
    nw.held = b & 3 ? 1 : 0;
    if (nw.held) ui_scroll[P_NEWS] += (b & 1 ? -900 : 900) * dt;
    if (fresh & 4) nw.focus = 0;
    if (fresh & 8) nw.focus = 1;
    if (fresh & 0x1000)
        news_go(nw.focus);
    else if (fresh & 0x2000)
        news_leave();
#endif
}
static const struct {
    int font;
    float px, lh, above, below;
} n_look[] = { { F_BOLD, 26, 34, 34, 4 },
               { F_SEMI, 20, 28, 22, 4 },
               { F_SEMI, 16.5f, 24, 14, 2 },
               { F_REG, 15.5f, 24, 4, 4 },
               { F_REG, 15.5f, 24, 3, 3 } };
#define NEWS_W (LW - 392 < 1120 ? LW - 392 : 1120.f)
static float news_x(const NewsLine *l) {
    return l->kind == N_BULLET ? 24 + l->level * 24.f : l->kind == N_PARA ? l->level * 24.f : 0;
}
static void news_measure(void) { /* once for each text and size: many words to measure */
    static float wide;
    if (nw.scale == ui_scale && nw.grow == ui_grow && wide == NEWS_W) return;
    wide = NEWS_W;
    nw.scale = ui_scale;
    nw.grow = ui_grow;
    nw.total = 0;
    for (int i = 0; i < nw.n; i++) {
        NewsLine *l = &nw.l[i];
        int k = l->kind;
        float px = ui_text_px(n_look[k].px), lh = n_look[k].lh + (px - n_look[k].px) * .8f;
        l->h = text_wrap(ui_canvas, n_look[k].font, X(px), X(lh), 0, 0, X(NEWS_W - news_x(l)), 0, nw.text + l->at, 0) / ui_scale +
               (i ? n_look[k].above : 0) + n_look[k].below;
        nw.total += l->h;
    }
}
void ui_news_page(void) {
    if (!ui_news_on()) {
        news_leave();
        return;
    }
    news_pad();
    if (ui_page != P_NEWS) return;
    float x = 276, y = 44, w = LW - 276 - 56, top = 158, view = LH - top - 106, pad = 26;
    char t[160], have[64];
    ui_eyebrow(x, y, "UPDATE");
    snprintf(t, sizeof t, nw.versions > 1 ? "What's new up to %s" : "What's new in %s", ui_update.ver);
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, t);
    ui_read_line(ui_root, VERSION_FILE, have, sizeof have);
    snprintf(t, sizeof t, "You have %s. Your saves and settings are kept when you update.", have);
    ui_text(F_REG, 15, 0, x, y + 78, C_TEXT2, t);
    ui_rect(x, top, w, view, 4, HEX(0x131116, 240));
    ui_outline(x, top, w, view, 4, 1, C_BOX_LINE);
    news_measure();
    float in = view - 2, full = nw.total + 2 * pad, maxs = full - in, *s = &ui_scroll[P_NEWS];
    if (maxs < 0) maxs = 0;
    if (ui_wheel != 0 && !ui_inside(0, 690, 220, 156)) {
        *s -= ui_wheel * 60;
        ui_wheel = 0;
    } /* (there: the music's volume) */
    if (maxs > 0) {
        float bx = x + w - 16, bh = in * in / full, by;
        if (bh < 40) bh = 40;
        if (ui_mouse_press && ui_inside(bx - 8, top, 24, view)) ui_active_id = 3950;
        if (ui_active_id == 3950) *s = (ui_mouse_y - top - bh / 2) / (in - bh) * maxs;
        if (*s > maxs) *s = maxs;
        if (*s < 0) *s = 0;
        by = top + 1 + (in - bh) * *s / maxs;
        ui_rect(bx, top + 6, 6, in - 12, 3, C_WELL);
        ui_rect(bx, by + 6, 6, bh - 12, 3, ui_active_id == 3950 ? ui_accent : C_BTN_LINE_HOV);
    } else
        *s = 0;
    gfx_clip((int)X(x + 1), (int)X(top + 1), (int)X(w - 24), (int)X(in));
    float yy = top + 1 + pad - *s, tx = x + 30;
    if (!nw.n) ui_text(F_REG, 15.5f, 0, tx, yy, C_TEXT2, "The release notes couldn't be read. You can still update.");
    for (int i = 0; i < nw.n; i++) {
        const NewsLine *l = &nw.l[i];
        int k = l->kind;
        float ly = yy + (i ? n_look[k].above : 0), lx = tx + news_x(l);
        yy += l->h;
        if (yy < top || ly > top + view) continue;
        if (k == N_BULLET) gfx_circle(ui_canvas, X(lx - 13), X(ly + n_look[k].lh / 2 - 1.5f), X(2.6f), ui_accent);
        ui_text_wrap(n_look[k].font, n_look[k].px, n_look[k].lh, lx, ly, NEWS_W - news_x(l),
                     k == N_VERSION                 ? C_GOLD
                     : k == N_PARA || k == N_BULLET ? C_TEXT2
                                                    : C_PAPER,
                     nw.text + l->at);
    }
    gfx_noclip(ui_canvas);
    float by = LH - 82;
    int can = !ui_update.on && !proc_running();
    if (nw.focus == 0)
        ui_outline(x - 5, by - 5, 200, 64, 5, 2, C_GOLD);
    else
        ui_outline(x + 203, by - 5, 150, 64, 5, 2, C_GOLD);
    int go = ui_button(3951, x, by, 190, 54, "UPDATE", 1, can)      ? 0
             : ui_button(3952, x + 208, by, 140, 54, "Later", 0, 1) ? 1
                                                                    : -1;
    if (go >= 0) {
        ui_mouse_click = 0;
        news_go(go);
    }
}
void ui_betas_changed(void) { /* what was found may not count any more: look again, if the launcher may look by itself */
    if (ui_update.on == 2) return;
    ui_status_text[0] = 0;
    if (ui_update.on) {
        ui_update.again = 1;
        return;
    }
    ui_update.ver[0] = 0;
    news_clear();
    if (ini_geti(ui_cfg, "Launcher", "CheckUpdates", 1)) ui_update_start(0, 1);
}
void ui_update_poll(void) {
    if (!ui_update.on) return;
    int run = proc_running(), p;
    char l[600];
    while (proc_read_line(l, sizeof l)) {
        if (!strncmp(l, "error:", 6)) {
            if (!ui_update.err[0]) snprintf(ui_update.err, sizeof ui_update.err, "%s", l + 7);
        } else if (!strncmp(l, "new: ", 5)) {
            snprintf(ui_update.ver, sizeof ui_update.ver, "%s", l + 5);
            news_clear();
        } else if (!strncmp(l, "notes: ", 7))
            news_version(l + 7);
        else if (!strncmp(l, "note: ", 6))
            news_base64(l + 6);
        else if (!strcmp(l, "notes cut"))
            news_cut();
        else if (!strcmp(l, "none")) {
            ui_update.ver[0] = 0;
            news_clear();
        } else if (l[0] == '[' && sscanf(l + 1, "%d%%", &p) == 1) {
            const char *b = strchr(l, ']');
            ui_update.pct = p < 0 ? 0 : p > 100 ? 100 : p;
            if (b && b[1]) snprintf(ui_update.msg, sizeof ui_update.msg, "%s", b + 2);
        }
    }
    if (run) return;
    int was = ui_update.on, bad = proc_exit_code() || ui_update.err[0];
    ui_update.on = 0;
    if (was == 1 && ui_update.again) {
        ui_update.again = 0;
        ui_update.err[0] = 0;
        ui_update.ver[0] = 0;
        news_clear();
        ui_update_start(0, ui_update.quiet);
        return;
    }
    if (was == 1) {
        news_make();
        if (ui_update.ver[0])
            ui_status("Version %s is available.", ui_update.ver);
        else if (!ui_update.quiet)
            ui_status(!bad ? "You have the newest version." : ui_update.err[0] ? ui_update.err : "Couldn't look for updates.", 0);
        ui_update.err[0] = 0;
        return;
    }
    if (bad) {
        if (!ui_update.err[0]) snprintf(ui_update.err, sizeof ui_update.err, "The update was stopped.");
        return;
    }
    if (ui_update.pct < 100) {
        ui_status("You have the newest version.", 0);
        return;
    } /* (taken back meanwhile) */
    char exe[PATHMAX + 64], err[256];
    snprintf(exe, sizeof exe, "%s/" LAUNCHER_EXE, ui_root);
    ini_seti(ui_cfg, "Launcher", "AfterUpdate", 1);
    if (plat_run(exe, "", ui_root, err, sizeof err))
        ui_quit = 1;
    else
        snprintf(ui_update.err, sizeof ui_update.err, "Updated. Close the launcher and start it again.");
}
