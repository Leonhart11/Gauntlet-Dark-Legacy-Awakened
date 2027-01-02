/* Gauntlet Launcher: the HQ Extras page and its download (see ui.h). */
#include "ui.h"

/* ---- HQ Extras: the HQ interface art (hdpack.c): its switch, its folder, what is in it, and the download; below it the scenes.
 * The folder is [Graphics] HDAssetsFolder in graphics.ini, which the game reads (port/host/hdart.c); without it, "HQ Assets" in
 * the game folder, or "HD Assets", its older name ---- */
static int extras_dir(Game *g, char *out, int cap) { /* 1: a folder of the player's own */
    char f[PATHMAX + 64];
    snprintf(f, sizeof f, "%s/graphics.ini", g->install);
    ini_gets(f, "Graphics", "HDAssetsFolder", "", out, cap);
    if (out[0]) {
        hd_renamed(out);
        return 1;
    }
    hd_default(g->install, out, cap);
    return 0;
}
static void extras_set(Game *g, const char *dir) {
    char f[PATHMAX + 64], d[PATHMAX + 64];
    snprintf(f, sizeof f, "%s/graphics.ini", g->install);
    hd_default(g->install, d, sizeof d);
    if (!ini_set(f, "Graphics", "HDAssetsFolder", strcmp(d, dir) ? dir : "")) ui_status("Couldn't write %s", f);
    hd_note_clear();
}
/* looks at the folder when the launcher starts, when the game folder or the art's folder changes, and now and then while the page
 * is open */
void ui_extras_poll(void) {
    static char was[PATHMAX * 2 + 8];
    static long long at;
    static int page = -1;
    Game *g = &g_games[0];
    hd_poll();
    if (g->state != G_READY) return;
    int open = ui_page == P_EXTRAS, came = open && page != ui_page;
    page = ui_page;
    if (was[0] && !open) return;
    char d[PATHMAX], now[PATHMAX * 2 + 8];
    extras_dir(g, d, sizeof d);
    snprintf(now, sizeof now, "%s|%s", g->install, d);
    if (strcmp(now, was) || came || (open && plat_now_ms() - at > 5000 && hd_phase() == HD_IDLE)) {
        snprintf(was, sizeof was, "%s", now);
        at = plat_now_ms();
        hd_check(d, g->install, 0);
    }
}
int ui_extras_bad(void) {
    const HdInfo *i = hd_info(HD_ART);
    return i->state == HD_PARTIAL || i->state == HD_CHANGED;
}
/* the last line of a download's panel: its button, how it goes, how it ended. have: nothing to download; why: what it does */
static void extras_get(int set, int id, float x, float dy, float w, Game *g, const char *dir, int have, int fix,
                       const char *why) {
    const HdInfo *in = hd_info(set);
    int ph = hd_phase(), dl = hd_downloading(), bad;
    float bx = x + w - 24 - 150;
    char b[400];
    gfx_line(ui_canvas, X(x + 24), X(dy - 11), X(x + w - 24), X(dy - 11), 1, C_LINE);
    if (dl && hd_which() == set) {
        static long long at, had;
        static float rate;
        long long dn, to, now = plat_now_ms();
        hd_progress(&dn, &to);
        if (dn < had || !at || !dn || !had) { /* (what an earlier download left is no speed) */
            at = now;
            had = dn;
            rate = 0;
        } else if (now - at >= 1000) {
            float r = (dn - had) * 1000.f / (now - at);
            rate = rate > 0 && r > 0 ? rate * .7f + r * .3f : r;
            at = now;
            had = dn;
        }
        if (ph == HD_STOPPING)
            snprintf(b, sizeof b, "Stopping...");
        else if (ph == HD_UNPACKING)
            snprintf(b, sizeof b, "Unpacking...");
        else if (ph == HD_VERIFYING)
            snprintf(b, sizeof b, "Putting the files in place...");
        else if (ph == HD_WAITING)
            snprintf(b, sizeof b,
                     "Downloaded. It replaces files the game is using, so it goes in place when you close the game.");
        else if (!dn)
            snprintf(b, sizeof b, "Connecting...");
        else {
            int n = snprintf(b, sizeof b, "Downloading  ·  %.0f of %.0f MB", dn / 1e6, to / 1e6);
            if (rate > 1000) {
                int left = (int)((to - dn) / rate) + 1;
                n += snprintf(b + n, sizeof b - n, "  ·  %.1f MB/s", rate / 1e6);
                snprintf(b + n, sizeof b - n, left > 90 ? "  ·  about %d minutes left" : "  ·  about %d seconds left",
                         left > 90 ? (left + 30) / 60 : left);
            } else if (at && now - at < 900 && rate == 0 && had)
                snprintf(b + n, sizeof b - n, "  ·  waiting for the server");
        }
        ui_text(F_REG, 14, 0, x + 24, dy, C_TEXT2, b);
        float p = ph == HD_DOWNLOADING && to > 0 ? dn / (float)to : ph == HD_STOPPING ? 0 : 1;
        ui_rect(x + 24, dy + 28, w - 48 - 162, 8, 4, C_WELL);
        if (p > .004f) ui_rect_across(x + 24, dy + 28, (w - 48 - 162) * p, 8, 4, ui_accent2, ui_accent);
        if (ui_button(id, bx, dy, 150, 44, "Cancel", 0, ph == HD_DOWNLOADING || ph == HD_WAITING)) hd_cancel();
        return;
    }
    const char *note = hd_note(set, &bad);
    snprintf(b, sizeof b, "%s", why);
    if (!have && in->part > 0)
        snprintf(b, sizeof b, "Part of the download is here already (%.0f of %.0f MB). It goes on from there.", in->part / 1e6,
                 hd_size(set) / 1e6);
    ui_text_wrap(F_REG, 14, 20, x + 24, dy + (note[0] ? 2 : 12), w - 48 - 168, note[0] ? bad ? C_WARN : C_OK : C_TEXT2,
                 note[0] ? note : b);
    if (ui_button(id + 2, bx, dy, 150, 44,
                  !have && in->part > 0 ? "Continue"
                  : fix                 ? "Repair"
                                        : "Download",
                  !have, !have && !dl && in->state != HD_UNKNOWN && ui_update.on != 2)) {
        if (!hd_download(dir, g->install, set)) ui_status("Wait until the current task is done.", 0);
    }
}
void ui_extras_page(void) {
    Game *g = &g_games[ui_sel];
    float x = 276, w = LW - 276 - 56, y;
    char dir[PATHMAX], b[PATHMAX + 200], sz[32];
    if (!ui_gs_head("HQ Extras", "Optional upgrades, kept apart from the game. " GS_APPLY)) return;
    y = ui_scroll_begin(150) + 10;
    int own = extras_dir(g, dir, sizeof dir), ph = hd_phase(), dl = hd_downloading();
    const HdInfo *in = hd_info(HD_ART);
    snprintf(sz, sizeof sz, "%.0f MB", hd_size(HD_ART) / 1e6);
    ui_eyebrow(x, y, "HQ INTERFACE ART");
    y += 26;
    ui_rect(x, y, w, 66 + 212, 4, HEX(0x19171c, 225));
    ui_outline(x, y, w, 66 + 212, 4, 1, C_BOX_LINE); /* one panel: the switch, the folder, the download */
    ui_gs_bare = 1;
    y += ui_gs_row(3500, x + 6, y + 4, w - 12, &hq_sw, 1);
    ui_gs_bare = 0;
    gfx_line(ui_canvas, X(x + 24), X(y), X(x + w - 24), X(y), 1, C_LINE);
    /* where it is */
    ui_eyebrow(x + 24, y + 18, "FOLDER");
    float bx = x + w - 24 - 150, pw = bx - 12 - (x + 24) - (own ? 142 : 0);
    snprintf(b, sizeof b, "%s", dir); /* a long path loses its beginning, not its end */
    for (size_t cut = 0; ui_text_width(F_MONO, 13, 0, b) > pw - 32 && cut + 4 < strlen(dir);) {
        cut += 2;
        while ((dir[cut] & 0xC0) == 0x80) cut++;
        snprintf(b, sizeof b, "...%s", dir + cut);
    }
    ui_path_box(x + 24, y + 42, pw, b, "");
    if (own && ui_button(3511, bx - 142, y + 42, 130, 44, "Use default", 0, !dl)) {
        extras_set(g, "");
        ui_scroll_quit();
        return;
    }
    if (ui_button(3510, bx, y + 42, 150, 44, "Choose folder", 0, !dl)) {
        char f[PATHMAX], d[PATHMAX];
        if (plat_pick_folder(f, sizeof f, "Where is the HQ art, or where should it go?")) {
            hd_resolve(f, d, sizeof d);
            if (strlen(d) > 185)
                ui_status("That folder's path is too long for the game. Choose a shorter one.", 0);
            else
                extras_set(g, d);
        }
        ui_scroll_quit();
        return;
    }
    /* what is in it */
    Color dot = C_DIM;
    const char *head = "Checking...";
    b[0] = 0;
    if (in->state == HD_VALID) {
        dot = C_OK;
        head = "Valid";
        snprintf(b, sizeof b,
                 in->extra ? "All %d files are the original download, and there are %d other packs."
                           : "All %d files are the original download.",
                 in->ok, in->extra);
    } else if (in->state == HD_PARTIAL) {
        dot = C_WARN;
        head = "Incomplete";
        snprintf(b, sizeof b, "%d of %d files are missing. The game shows its original pictures for those.", in->missing,
                 hd_files());
    } else if (in->state == HD_CHANGED) {
        dot = C_WARN;
        head = "Changed";
        char m[48] = "";
        if (in->missing) snprintf(m, sizeof m, ", and %d missing", in->missing);
        snprintf(b, sizeof b,
                 "%d of %d files differ from the download%s. Fine if you changed them yourself: the game still uses them.",
                 in->changed, hd_files(), m);
    } else if (in->state == HD_OWN) {
        dot = C_OK;
        head = "Your own art";
        snprintf(b, sizeof b, "%d packs that aren't from the download. The game uses them.", in->extra);
    } else if (in->state == HD_NONE) {
        dot = C_WARN;
        head = "Not found";
        snprintf(b, sizeof b,
                 own && in->gone ? "This folder isn't there right now. Is its drive connected?"
                                 : "There is no HQ art in this folder yet. Download it below, or choose the folder that has it.");
    }
    if (in->state != HD_NONE && in->where != HD_THERE) {
        char t[300];
        snprintf(t, sizeof t, "%s", b);
        dot = C_WARN;
        snprintf(b, sizeof b,
                 in->where == HD_LOOSE ? "Found beside " GAME_EXE " instead: %s"
                 : in->gone            ? "This folder isn't there right now, so the game uses the art in its own folder: %s"
                                       : "Nothing in this folder, so the game uses the art in its own folder: %s",
                 t);
    }
    if (ph == HD_CHECKING && hd_which() == HD_ART) {
        long long dn, to;
        hd_progress(&dn, &to); /* (reading the files; a look that finds nothing new says nothing) */
        if (to > 0) {
            dot = C_DIM;
            head = "Checking...";
            snprintf(b, sizeof b, "%d%%", (int)(dn * 100 / to));
        }
    }
    float sy = y + 102, hw = ui_text_width(F_SEMI, 15, 0, head);
    gfx_circle(ui_canvas, X(x + 30), X(sy + 10), X(4.5f), dot);
    ui_text(F_SEMI, 15, 0, x + 46, sy, C_PAPER, head);
    ui_text_wrap(F_REG, 14, 20, x + 46 + hw + 16, sy + 1, w - 46 - hw - 16 - 24 - 162, C_TEXT2, b);
    if (ui_button(3512, bx + 20, sy - 6, 130, 34, "Check again", 0, ph == HD_IDLE)) {
        hd_note_clear();
        hd_check(dir, g->install, 1);
    }
    /* the download */
    int have = in->state == HD_VALID && in->where == HD_THERE, fix = ui_extras_bad() && in->where == HD_THERE;
    snprintf(b, sizeof b,
             have  ? "Nothing to download."
             : fix ? "Repair downloads the %s again. Files you changed are kept beside the new ones."
                   : "Downloads the art (%s) from MEGA or the Internet Archive into this folder.",
             sz);
    extras_get(HD_ART, 3520, x, y + 157, w, g, dir, have, fix, b);
    /* the scenes: two files, "Scenes" in the same folder. Versions up to 1.1.0-beta1 brought the Friend's Room with the setup */
    y += 212 + 26;
    in = hd_info(HD_SCENES);
    have = in->state == HD_VALID;
    fix = in->state == HD_CHANGED && in->where == HD_THERE && !in->missing;
    ui_eyebrow(x, y, "SCENES");
    y += 26;
    /* its settings, in the same panel: as in the game, only rooms that are there can be picked, and the rest needs one */
    GSet s[SCENE_N];
    int en[SCENE_N], v[3] = { 0 }, nv = 1,
                     here = in->state == HD_UNKNOWN ? 3
                            : in->state == HD_NONE  ? 0
                                                    : 3 & ~in->lack,
                     cols = ui_gs_cols(w - 12) > 1 ? 2 : 1;
    const char *names[3] = { n_scene[0] };
    for (int i = 1; i < 3; i++)
        if (here & i) {
            v[nv] = i;
            names[nv++] = n_scene[i];
        }
    memcpy(s, scene_set, sizeof s);
    s[0].vals = v;
    s[0].names = names;
    s[0].n = nv;
    en[0] = nv > 1;
    for (int i = 1; i < SCENE_N; i++) en[i] = ui_gs_get(&s[0]) > 0;
    en[SCENE_FOLLOW] = nv > 1;
    en[SCENE_LINES] = 1;
    float gh = ui_gs_grid_h(w - 12, cols, s, SCENE_N), ph2 = 194 + gh + 12;
    ui_rect(x, y, w, ph2, 4, HEX(0x19171c, 225));
    ui_outline(x, y, w, ph2, 4, 1, C_BOX_LINE);
    ui_text(F_SEMI, 17, 0, x + 24, y + 16, C_PAPER, "Arcade and Friend's Room");
    ui_text_wrap(
        F_REG, 14, 20, x + 24, y + 42, w - 48, C_TEXT2,
        "Play on an arcade cabinet, or on a TV in a friend's room. The same settings are in the game: Options > Graphics > "
        "Scene.");
    dot = C_DIM;
    head = "Checking...";
    b[0] = 0;
    if (in->state == HD_VALID) {
        dot = C_OK;
        head = "Valid";
        snprintf(b, sizeof b, "Both rooms are the original download.");
    } else if (in->state == HD_PARTIAL) {
        dot = C_WARN;
        head = "Incomplete";
        snprintf(b, sizeof b,
                 in->lack & 1 ? "The Friend's Room is here, the Arcade isn't yet."
                              : "The Arcade is here, the Friend's Room isn't yet.");
    } else if (in->state == HD_CHANGED) {
        dot = C_WARN;
        head = "Changed";
        snprintf(b, sizeof b,
                 in->changed > 1 ? "Both rooms are damaged or another version."
                 : in->missing   ? "One room is damaged or another version, the other isn't here yet."
                                 : "One room is damaged or another version.");
    } else if (in->state == HD_NONE) {
        dot = C_WARN;
        head = "Not found";
        snprintf(b, sizeof b, "The rooms aren't here yet.");
    }
    if (ph == HD_CHECKING && hd_which() == HD_SCENES) {
        long long dn, to;
        hd_progress(&dn, &to);
        if (to > 0) {
            dot = C_DIM;
            head = "Checking...";
            snprintf(b, sizeof b, "%d%%", (int)(dn * 100 / to));
        }
    }
    sy = y + 92;
    hw = ui_text_width(F_SEMI, 15, 0, head);
    gfx_circle(ui_canvas, X(x + 30), X(sy + 10), X(4.5f), dot);
    ui_text(F_SEMI, 15, 0, x + 46, sy, C_PAPER, head);
    ui_text(F_REG, 14, 0, x + 46 + hw + 16, sy + 1, C_TEXT2, b);
    if (ui_button(3513, bx + 20, sy - 6, 130, 34, "Check again", 0, ph == HD_IDLE)) {
        hd_note_clear();
        hd_check(dir, g->install, 1);
    } /* reads the art again too */
    snprintf(
        b, sizeof b,
        have  ? "Nothing to download."
        : fix ? "Repair downloads the rooms again (%.0f MB). A changed file is kept beside the new one."
              : "Downloads both rooms (%.0f MB) from MEGA or the Internet Archive into the folder above.",
        hd_size(HD_SCENES) / 1e6);
    gfx_line(ui_canvas, X(x + 24), X(y + 128), X(x + w - 24), X(y + 128), 1, C_LINE);
    ui_gs_bare = 1;
    ui_gs_grid(3540, x + 6, y + 134, w - 12, cols, s, SCENE_N, en);
    ui_gs_bare = 0;
    extras_get(HD_SCENES, 3530, x, y + 151 + gh, w, g, dir, have, fix, b);
    ui_scroll_end(y + ph2 + 8);
}

/* ---- a download that went on after the window was closed and didn't finish: the next start says so, once. gauntlet.ini has it
 * from the moment the window closes ([Launcher] DownloadLeft, the set + 1), so it is also there when the PC was turned off;
 * DownloadNote is how it ended ---- */
static void left_clear(void) {
    ini_seti(ui_cfg, "Launcher", "DownloadLeft", 0);
    ini_set(ui_cfg, "Launcher", "DownloadNote", "");
}
void ui_background(int what) {
    int set = hd_last(), bad = 0;
    const char *note = what == BG_END ? hd_note(set, &bad) : "";
    if (what == BG_SEEN || (what == BG_END && !bad)) {
        left_clear();
        return;
    }
    ini_seti(ui_cfg, "Launcher", "DownloadLeft", set + 1);
    ini_set(ui_cfg, "Launcher", "DownloadNote", note);
}
static int left_set;
static char left_note[400];
void ui_left_poll(void) { /* waits for the first look at the folder: it may all be there by now */
    static int looked;
    Game *g = &g_games[0];
    if (looked || g->state != G_READY) return;
    int set = ini_geti(ui_cfg, "Launcher", "DownloadLeft", 0) - 1;
    if (set < 0 || set >= HD_SETS) {
        looked = 1;
        return;
    }
    if (hd_downloading() && hd_last() == set) {
        looked = 1;
        left_clear();
        return;
    } /* the player was quicker */
    const HdInfo *in = hd_info(set);
    if (in->state == HD_UNKNOWN || hd_phase() != HD_IDLE) return;
    looked = 1;
    ini_gets(ui_cfg, "Launcher", "DownloadNote", "", left_note, sizeof left_note);
    left_clear();
    if (in->state != HD_VALID) {
        left_set = set;
        ui_left_on = 1;
    }
}
void ui_left_go(void) {
    char d[PATHMAX];
    Game *g = &g_games[0];
    ui_left_on = 0;
    if (ui_sel) ui_select_game(0);
    ui_set_page(P_EXTRAS);
    extras_dir(g, d, sizeof d);
    if (ui_update.on == 2 || !hd_download(d, g->install, left_set)) ui_status("Wait until the current task is done.", 0);
}
void ui_left_draw(void) {
    float w = 720, h = 270, x = (LW - w) / 2, y = (LH - h) / 2;
    int part = hd_info(left_set)->part > 0;
    ui_rect(0, 0, LW, LH, 0, HEX(0x0b0a0c, 190));
    ui_rect(x, y, w, h, 6, HEX(0x201e25, 255));
    ui_outline(x, y, w, h, 6, 1, ui_alpha(ui_accent, 200));
    ui_text(F_SEMI, 21, 0, x + 32, y + 28, C_PAPER,
            left_set == HD_SCENES ? "The scenes weren't downloaded" : "The HQ art wasn't downloaded");
    ui_text_wrap(F_REG, 15, 23, x + 32, y + 72, w - 64, C_TEXT2,
                 left_note[0] ? left_note
                 : part       ? "The launcher was closed before the download was done. It can go on from where it was."
                              : "The launcher was closed before the download was done.");
    if (ui_button(3601, x + w - 32 - 170, y + h - 32 - 48, 170, 48, part ? "CONTINUE" : "TRY AGAIN", 1, 1))
        ui_left_go();
    else if (ui_button(3600, x + w - 32 - 170 - 12 - 130, y + h - 32 - 48, 130, 48, "Not now", 0, 1))
        ui_left_on = 0;
}
