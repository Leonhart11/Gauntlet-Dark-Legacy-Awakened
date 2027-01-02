/* Gauntlet Launcher: the setup page (see ui.h). */
#include "ui.h"

/* ---- setup: the game put together with the files of the player's own disc (setup\setup.ps1 beside the launcher, in a release)
 * ---- */
#ifdef LAUNCHER_LINUX
#define DISC_WHAT "GameCube disc"
#define SETUP_NOTE "The game folder then holds your disc's files: keep it to yourself and share this release instead."
#else
#define DISC_WHAT "GameCube disc (*.iso, *.gcm, *.ciso) or extracted disc (sys\\main.dol)"
#define SETUP_NOTE "The game folder then holds your disc's files: keep it to yourself and share this release instead."
#endif
UiSetup ui_setup;
int ui_setup_have(void) {
    char p[PATHMAX + 64];
    snprintf(p, sizeof p, "%s/" SETUP_FILE, ui_root);
    return plat_exists(p);
}
void ui_setup_open(void) {
    ui_select_game(0);
    ui_set_page(P_SETUP);
} /* Dark Legacy's, whichever game was selected */
static int setup_made(const char *dir) {
    char p[PATHMAX + 64];
    snprintf(p, sizeof p, "%s/.made-by-setup", dir);
    return dir[0] && plat_exists(p);
}
void ui_read_line(const char *dir, const char *rel, char *out, int cap) {
    char p[PATHMAX + 64];
    snprintf(p, sizeof p, "%s/%s", dir, rel);
    out[0] = 0;
    FILE *f = fopen(p, "rb");
    if (!f) return;
    if (!fgets(out, cap, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
    if (!strncmp(out, "\xEF\xBB\xBF", 3)) memmove(out, out + 3, strlen(out + 3) + 1); /* (PowerShell's byte order mark) */
}
/* the game is from another release than this launcher's (program\ is only in releases) */
int ui_setup_update(Game *g, char *have, char *want, int cap) {
    if (strcmp(g->id, "darklegacy") || g->state != G_READY || !ui_setup_have() || !setup_made(g->install)) return 0;
    ui_read_line(g->install, "version.txt", have, cap);
    ui_read_line(ui_root, VERSION_FILE, want, cap);
    return want[0] && strcmp(have, want);
}
/* the game goes into a folder beside the launcher unless the player picks another */
#ifdef LAUNCHER_MAC /* beside its gldata: the app can be anywhere, also where it can't be written to */
void ui_setup_default_dir(char *out, int cap) {
    snprintf(out, cap, "%.*sGauntletDL-Native", (int)(strrchr(ui_data, '/') + 1 - ui_data), ui_data);
}
#else
void ui_setup_default_dir(char *out, int cap) {
    snprintf(out, cap, "%s%sGauntletDL-Native", ui_root, strchr(ui_root, '/') ? "/" : "\\");
}
#endif
/* Play's folder from now on; the launcher's pictures are taken from the game there again */
static void use_folder(Game *g, const char *dir) {
    char m[PATHMAX + 64];
    snprintf(m, sizeof m, "%s/art/%s/" ART_MARK, ui_data, g->id);
    game_set_install(g, dir);
    if (g->state == G_READY) remove(m);
    ui_select_game((int)(g - g_games));
}
static void setup_dir(Game *g, char *out, int cap) {
    if (g->state == G_READY) {
        snprintf(out, cap, "%s", g->install);
        return;
    }
    ini_gets(ui_cfg, g->id, "SetupFolder", "", out, cap);
    if (!out[0]) ui_setup_default_dir(out, cap);
}
/* progress lines are "[ 42%] text | time left", problems "error: text" */
static void setup_line(const char *l) {
    int p;
    if (!l[0]) return;
    if (!strncmp(l, "error:", 6)) {
        if (!ui_setup.err[0]) snprintf(ui_setup.err, sizeof ui_setup.err, "%s", l + 7);
        return;
    }
    if (l[0] == '[' && sscanf(l + 1, "%d%%", &p) == 1) {
        const char *b = strchr(l, ']');
        ui_setup.pct = p < 0 ? 0 : p > 100 ? 100 : p;
        if (b && b[1]) snprintf(ui_setup.msg, sizeof ui_setup.msg, "%s", b + 2);
        char *e = strstr(ui_setup.msg, " | ");
        ui_setup.left[0] = 0;
        if (e) {
            snprintf(ui_setup.left, sizeof ui_setup.left, "%s", e + 3);
            *e = 0;
        }
    }
}
#ifdef LAUNCHER_LINUX
const char *ui_quoted(char *out, int cap, const char *s) { /* one word for the shell, whatever is in it */
    int n = 0;
    out[n++] = '\'';
    for (; *s && n < cap - 6; s++)
        if (*s == '\'') {
            memcpy(out + n, "'\\''", 4);
            n += 4;
        } else
            out[n++] = *s;
    out[n++] = '\'';
    out[n] = 0;
    return out;
}
#endif
static void setup_start(Game *g, const char *disc, const char *dir) {
    char cmd[PATHMAX * 4], err[256], root[PATHMAX];
    snprintf(root, sizeof root, "%s", ui_root);
#ifdef _WIN32
    for (char *p = root; *p; p++)
        if (*p == '/') *p = '\\';
    snprintf(
        cmd, sizeof cmd,
        "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%s\\setup\\setup.ps1\" -Root \"%s\" -Data \"%s\" -Disc \"%s\"",
        root, root, dir, disc);
#elif defined LAUNCHER_LINUX
    char a[PATHMAX + 32], q[3][PATHMAX + 64];
    snprintf(a, sizeof a, "%s/" SETUP_FILE, root);
    snprintf(cmd, sizeof cmd, "%s -setup %s -disc %s", ui_quoted(q[0], sizeof q[0], a), ui_quoted(q[1], sizeof q[1], dir),
             ui_quoted(q[2], sizeof q[2], disc));
#else
    snprintf(cmd, sizeof cmd, "\"%s/setup/setup_test.sh\" \"%s\" \"%s\"", root, dir, disc);
#endif
    memset(&ui_setup, 0, sizeof ui_setup);
    snprintf(ui_setup.msg, sizeof ui_setup.msg, "Starting the setup...");
    if (!proc_start(cmd, ui_root, err, sizeof err)) {
        ui_status("%s", err);
        return;
    }
    ini_set(ui_cfg, g->id, "SetupFolder", dir);
    ui_setup.on = 1;
}
/* the disc chosen here, or the one the game was made from */
static void setup_disc(Game *g, const char *dir, char *disc, int cap) {
    ini_gets(ui_cfg, g->id, "Disc", "", disc, cap);
    if (!disc[0]) ui_read_line(dir, "setup-files/disc.txt", disc, cap);
#if defined LAUNCHER_LINUX && !defined LAUNCHER_MAC /* (a Mac would ask the player about each folder that is looked in) */
    static char found[PATHMAX];
    static int looked; /* a Steam Deck in Gaming Mode has no window to choose a file */
    if (!disc[0] && !looked) {
        looked = 1;
        if (!plat_find_disc(found, sizeof found)) found[0] = 0;
    }
    if (!disc[0]) snprintf(disc, cap, "%s", found);
#endif
}

void ui_setup_poll(void) {
    if (!ui_setup.on) return;
    int run = proc_running();
    char l[600];
    while (proc_read_line(l, sizeof l)) setup_line(l);
    if (run) return;
    ui_setup.on = 0;
    ui_setup.done = 1;
    ui_setup.code = proc_exit_code();
    Game *g = &g_games[0];
    char dir[PATHMAX];
    setup_dir(g, dir, sizeof dir);
    if (!ui_setup.code) {
        use_folder(g, dir);
        ui_status("%s is ready to play.", g->title);
    } else if (!ui_setup.err[0])
        snprintf(ui_setup.err, sizeof ui_setup.err, "The setup was stopped. Starting it again continues where it can.");
}
void ui_path_box(float x, float y, float w, const char *path, const char *none) {
    ui_rect(x, y, w, 44, 3, C_WELL);
    ui_outline(x, y, w, 44, 3, 1, HEX(0x37333e, 255));
    gfx_clip((int)X(x + 8), (int)X(y), (int)X(w - 16), (int)X(44));
    ui_text(F_MONO, 13, 0, x + 14, y + 13, path[0] ? C_TEXT2 : C_DIM, path[0] ? path : none);
    gfx_noclip(ui_canvas);
}
/* the one game folder: the setup builds there and Play starts the game from there. Picking a folder that holds a game uses it at
 * once; any other gets a GauntletDL-Native folder of its own for the setup to fill */
static void setup_folder(Game *g, float x, float y, float w, const char *dir) {
    int here = g->state == G_READY && !strcmp(dir, g->install);
    ui_eyebrow(x + 24, y, "GAME FOLDER");
    ui_path_box(x + 24, y + 26, w - 184, dir, "");
    ui_text(F_REG, 14, 0, x + 24, y + 80, C_DIM,
            here ? "The game is here, and Play starts it from here."
                 : "The game will go here. Already have it on this PC? Choose its folder instead.");
    if (!ui_button(601, x + w - 144, y + 26, 120, 44, "Change...", 0, !ui_setup.on && ui_update.on != 2)) return;
    char f[PATHMAX - 24], d[PATHMAX];
    if (!plat_pick_folder(f, sizeof f, "Choose the game's folder, or where a new one should go")) return;
    size_t L = strlen(f);
    while (L && (f[L - 1] == '\\' || f[L - 1] == '/')) f[--L] = 0;
    if (g->find_install(f) || setup_made(f) || (L > 17 && !strcmp(f + L - 17, "GauntletDL-Native")))
        snprintf(d, sizeof d, "%s", f);
    else
        snprintf(d, sizeof d, "%s%sGauntletDL-Native", f, strchr(f, '/') ? "/" : "\\");
    ini_set(ui_cfg, g->id, "SetupFolder", d);
    use_folder(g, d);
    ui_status(g->state == G_READY ? "Found %s." : "No game there yet. The setup will put it there.", g->title);
}
void ui_setup_page(void) {
    Game *g = &g_games[ui_sel];
    float x = 276, y = 44, w = LW - 276 - 56;
    char disc[PATHMAX], dir[PATHMAX], v0[64], v1[64];
    ui_eyebrow(x, y, "DARK LEGACY AWAKENED  ·  SETUP");
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Set up the game");
    if (!ui_setup_have()) {
        ui_text_wrap(
            F_REG, 16, 26, x, y + 78, 860, C_TEXT2,
            "The game needs the files of your own disc (USA, GUNE5D). The setup that copies them comes with a release of the "
            "launcher.\n\nUntil then, choose a folder that already holds GauntletDL.exe and the game's files.");
        setup_dir(g, dir, sizeof dir);
        ui_rect(x, y + 270, w, 138, 4, HEX(0x19171c, 225));
        ui_outline(x, y + 270, w, 138, 4, 1, HEX(0x37333e, 255));
        setup_folder(g, x, y + 290, w, dir);
        return;
    }
#ifdef LAUNCHER_LINUX
    ui_text_wrap(
        F_REG, 16, 26, x, y + 78, w, C_TEXT2,
        "The game needs the files of your own disc (USA, Revision 1). The setup copies them out of your disc image, which "
        "takes a minute or so and about 1.2 GB of space, and puts the game together. Saves and settings are kept when you run "
        "it again.");
#else
    ui_text_wrap(
        F_REG, 16, 26, x, y + 78, w, C_TEXT2,
        "The game needs the files of your own disc (USA, Revision 1). The setup copies them out of it, which takes a minute or "
        "so and about 1.2 GB of space, downloads two small helpers (about 12 MB) and puts the game together. Saves and "
        "settings are kept when you run it again.");
#endif
    setup_dir(g, dir, sizeof dir);
    setup_disc(g, dir, disc, sizeof disc);
    float yy = y + 200;
    ui_rect(x, yy, w, 236, 4, HEX(0x19171c, 225));
    ui_outline(x, yy, w, 236, 4, 1, HEX(0x37333e, 255));
#ifdef LAUNCHER_LINUX
    ui_eyebrow(x + 24, yy + 20, "YOUR DISC (.ISO, .GCM OR .CISO)");
#else
    ui_eyebrow(x + 24, yy + 20, "YOUR DISC (.ISO, .GCM, .CISO, OR SYS\\MAIN.DOL OF AN EXTRACTED DISC)");
#endif
    ui_path_box(x + 24, yy + 46, w - 184, disc, "No disc chosen");
    if (ui_button(600, x + w - 144, yy + 46, 120, 44, "Browse...", 0, !ui_setup.on)) {
        char f[PATHMAX];
        if (plat_pick_file(f, sizeof f, "Choose your Gauntlet Dark Legacy (USA, Revision 1) disc", DISC_WHAT, DISC_FILES))
            ini_set(ui_cfg, g->id, "Disc", f);
    }
    setup_folder(g, x, yy + 118, w, dir);
    yy += 256;
    int upd = ui_setup_update(g, v0, v1, sizeof v0);
    if (ui_update.on == 2 || (ui_update.err[0] && !ui_update.on && !ui_setup.on)) {
        char lb[64];
        snprintf(lb, sizeof lb, ui_update.on ? "UPDATING  ·  %d%%" : "UPDATE NOT FINISHED", ui_update.pct);
        ui_eyebrow(x, yy + 4, lb);
        ui_rect(x, yy + 32, w - 220, 8, 4, C_WELL);
        if (ui_update.pct > 0) ui_rect_across(x, yy + 32, (w - 220) * ui_update.pct / 100.f, 8, 4, ui_accent2, ui_accent);
        ui_text_wrap(F_MONO, 12.5f, 20, x, yy + 54, w - 220, ui_update.err[0] ? C_WARN : C_TEXT2,
                     ui_update.err[0] ? ui_update.err : ui_update.msg);
        if (!ui_update.on && ui_button(604, x + w - 190, yy, 190, 54, "OK", 0, 1)) ui_update.err[0] = 0;
        return;
    }
    if (ui_setup.on) {
        if (ui_button(603, x + w - 190, yy, 190, 54, "Stop", 0, 1)) proc_kill();
    } else if (ui_button(602, x + w - 190, yy, 190, 54,
                         upd                                      ? "UPDATE GAME"
                         : setup_made(dir) && g->state == G_READY ? "RUN AGAIN"
                                                                  : "START SETUP",
                         1, (disc[0] || upd) && !proc_running()))
        setup_start(g, disc, dir);
    if (ui_setup.on || ui_setup.done) {
        char lb[64];
        snprintf(lb, sizeof lb, ui_setup.on ? "WORKING  ·  %d%%" : ui_setup.code ? "STOPPED  ·  %d%%" : "FINISHED", ui_setup.pct);
        ui_eyebrow(x, yy + 4, lb);
        if (ui_setup.on && ui_setup.left[0])
            ui_text(F_SEMI, 15, 0, x + w - 220 - ui_text_width(F_SEMI, 15, 0, ui_setup.left), yy + 2, C_PAPER, ui_setup.left);
        ui_rect(x, yy + 32, w - 220, 8, 4, C_WELL);
        if (ui_setup.pct > 0) ui_rect_across(x, yy + 32, (w - 220) * ui_setup.pct / 100.f, 8, 4, ui_accent2, ui_accent);
        float eh = ui_text_wrap(F_MONO, 12.5f, 20, x, yy + 54, w - 220, ui_setup.err[0] ? C_WARN : C_TEXT2,
                                ui_setup.err[0] ? ui_setup.err : ui_setup.msg);
        if (ui_setup.done && ui_setup.code && upd)
            ui_text(F_REG, 14, 0, x, yy + 66 + eh, C_DIM, "Your old version of the game still works.");
    } else if (upd) {
        char t[200];
        snprintf(t, sizeof t, v0[0] ? "This launcher is version %s; your game is %s." : "Your game is older than %s.", v1, v0);
        ui_text(F_MED, 15, 0, x, yy + 18, C_WARN, t);
    } else
        ui_text(F_REG, 14, 0, x, yy + 18, C_DIM, SETUP_NOTE);
}
void ui_first_page(void) {
    Game *g = &g_games[0];
    if (g->state != G_READY && ui_setup_have()) ui_setup_open();
    char v0[64], v1[64], dir[PATHMAX], disc[PATHMAX];
    int after = ini_geti(ui_cfg, "Launcher", "AfterUpdate", 0);
    if (after) ini_seti(ui_cfg, "Launcher", "AfterUpdate", 0);
    if (after && ui_setup_update(g, v0, v1, sizeof v0)) { /* the game follows by itself */
        snprintf(dir, sizeof dir, "%s", g->install);
        setup_disc(g, dir, disc, sizeof disc);
        ui_setup_open();
        setup_start(g, disc, dir);
    } else if (ui_update_have() && ini_geti(ui_cfg, "Launcher", "CheckUpdates", 1))
        ui_update_start(0, 1);
}
