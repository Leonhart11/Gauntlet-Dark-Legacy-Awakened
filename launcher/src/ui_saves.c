/* Gauntlet Launcher: the Save files page (see ui.h). */
#include "ui.h"

/* ---- Save files: the heroes in the game's save folder, their backups, and putting one back (saves.c) ---- */
UiSaves ui_saves; /* open: the backup whose heroes are listed; del: the hero "Delete" asks about, + 1; trash: the backup it asks
         about; show: scroll to the open one; ren: the hero who gets another name, + 1; ren_name: what is typed; ren_all: all of
         it is marked
       */
static int day_no(const int *v) {
    int y = v[0] - (v[1] <= 2), m = (v[1] + 9) % 12;
    return y * 365 + y / 4 - y / 100 + y / 400 + (m * 153 + 2) / 5 + v[2];
}
static char *sv_when(const int *v, char *out, int cap) {
    static const char *const mon[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    int now[6];
    plat_local_time(0, now);
    int ago = day_no(now) - day_no(v);
    if (ago == 0 || ago == 1)
        snprintf(out, cap, "%s, %02d:%02d", ago ? "Yesterday" : "Today", v[3], v[4]);
    else
        snprintf(out, cap, "%d %s %d, %02d:%02d", v[2], mon[v[1] >= 1 && v[1] <= 12 ? v[1] - 1 : 0], v[0], v[3], v[4]);
    return out;
}
static char *sv_time(const SaveHero *h, char *out, int cap) {
    int v[6];
    plat_local_time(h->time, v);
    return sv_when(v, out, cap);
}
static char *sv_what(const SaveHero *h, char *out, int cap) { /* "Level 14 Teal Valkyrie" */
    if (h->state != SV_OK)
        snprintf(out, cap,
                 h->state == SV_NEWER ? "Saved by a newer version of the game"
                                      : "This file can't be read. The game lists it as Damaged.");
    else
        snprintf(out, cap, "Level %d %s %s", h->level, saves_color(h->color), saves_class(h->cls));
    return out;
}
void ui_sv_fit(int f, float px, float w, char *s) { /* too long: ends in "..." */
    size_t n = strlen(s);
    if (ui_text_width(f, px, 0, s) <= w) return;
    while (n > 3 && ui_text_width(f, px, 0, s) > w) {
        n--;
        snprintf(s + n - 3, 4, "...");
    }
}
static void sv_did(int ok, const char *msg) {
    (void)ok;
    ui_status("%s", msg);
    ui_saves.at = 0;
    ui_text_size_load();
    ui_mp_load();
} /* a restore can change the launcher's own settings */
/* a backup's hero: what it is, what it would replace, and the button. 0: pressed, the lists are new */
static int sv_backup_hero(Game *g, int id, float x, float y, float w, const SaveBackup *b, const SaveHero *h, int *replaces,
                          int *can) {
    char t[160], u[64], line[400], msg[256];
    const SaveHero *now = NULL;
    int num = h->state == SV_OK ? saves_target(h, &now) : -2;
    sv_what(h, t, sizeof t);
    sv_time(h, u, sizeof u);
    if (u[0] > '9') u[0] |= 32; /* saved today, ... */
    if (h->state == SV_OK)
        snprintf(line, sizeof line, "%s  ·  %s  ·  %d gold  ·  saved %s", h->name, t, h->gold, u);
    else
        snprintf(line, sizeof line, "%s", t);
    ui_text(F_REG, 14.5f, 0, x, y + 6, h->state == SV_OK ? C_PAPER : C_DIM, line);
    if (num == -1)
        snprintf(line, sizeof line, "The same as your save now.");
    else if (num >= 0 && now && now->state == SV_OK) {
        sv_what(now, t, sizeof t);
        sv_time(now, u, sizeof u);
        if (u[0] > '9') u[0] |= 32;
        snprintf(line, sizeof line, "Replaces %s, %s, %d gold, saved %s%s%s. A copy of that is kept.", now->name, t, now->gold, u,
                 now->time > h->time ? " (newer)" : "",
                 now->end && !h->end ? ", and its Garm's Seals and rewards (none in this backup)" : "");
        ui_sv_fit(F_REG, 13, w - 262, line);
    } else if (num >= 0 && now)
        snprintf(line, sizeof line, "Replaces a file that can't be read. A copy of that is kept.");
    else if (num >= 0)
        snprintf(line, sizeof line,
                 num == h->num ? "This hero isn't in your saves now." : "Comes back as one more hero. Nothing is replaced.");
    else
        snprintf(line, sizeof line, "It can't be restored.");
    ui_text(F_REG, 13, 0, x, y + 29, now ? C_WARN : C_DIM, line);
    if (num >= 0) {
        ++*can;
        if (now) ++*replaces;
    }
    if (num >= 0 && ui_button(id, x + w - 120, y + 7, 120, 36, now ? "Replace" : "Restore", 0, !saves_game_running())) {
        sv_did(saves_restore(g->install, b->id, h->num, 0, ui_saves.rev, msg, sizeof msg), msg);
        return 0;
    }
    if (now && now->state == SV_OK &&
        ui_button(id + 50000, x + w - 252, y + 7, 120, 36, "Add as new", 0, !saves_game_running())) {
        sv_did(saves_restore(g->install, b->id, h->num, 1, ui_saves.rev, msg, sizeof msg), msg);
        return 0;
    }
    return 1;
}
/* and its settings, as one line like a hero's */
static int sv_backup_settings(Game *g, int id, float x, float y, float w, const SaveBackup *b, int *replaces, int *can) {
    char what[160], line[300], msg[256];
    int n = saves_settings_differ(b, what, sizeof what);
    ui_text(F_REG, 14.5f, 0, x, y + 6, C_PAPER, "Settings of the game and the launcher");
    if (n)
        snprintf(line, sizeof line, "Changes back: %s. A copy of the settings you have now is kept.", what);
    else
        snprintf(line, sizeof line, "The same as your settings now.");
    ui_text(F_REG, 13, 0, x, y + 29, n ? C_WARN : C_DIM, line);
    if (n) {
        ++*can;
        ++*replaces;
    }
    if (n && ui_button(id, x + w - 120, y + 7, 120, 36, "Replace", 0, !saves_game_running())) {
        sv_did(saves_restore(g->install, b->id, SV_SETTINGS, 0, ui_saves.rev, msg, sizeof msg), msg);
        return 0;
    }
    return 1;
}
/* another name for a hero: typed in the hero's row, by the game's rules (saves.h) */
const SaveHero *ui_ren_hero(void) { /* NULL: nobody, or the one it was about changed meanwhile */
    int n;
    const SaveHero *h = saves_heroes(&n);
    for (int i = 0; i < n && ui_saves.ren; i++)
        if (h[i].num == ui_saves.ren - 1 && h[i].sum == ui_saves.ren_sum && h[i].state == SV_OK) return &h[i];
    return NULL;
}
static void ren_open(const SaveHero *h) {
    ui_saves.ren = h->num + 1;
    ui_saves.ren_sum = h->sum;
    ui_saves.del = 0;
    size_t n = strlen(h->name);
    ui_saves.ren_name[0] = 0;
    if (n <= 6 && strspn(h->name, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == n)
        strcpy(ui_saves.ren_name, h->name); /* else it has letters no name can have now ("NoName") */
    ui_saves.ren_all = ui_saves.ren_name[0] != 0;
}
static void ren_go(void) {
    char msg[256], name[8];
    int num = ui_saves.ren - 1;
    const char *bad = saves_name_bad(num, ui_saves.ren_name);
    if (bad && bad[0]) return; /* the row says why */
    snprintf(name, sizeof name, "%s", ui_saves.ren_name);
    ui_saves.ren = 0;
    if (!bad) sv_did(saves_rename(g_games[ui_sel].install, num, ui_saves.rev, name, msg, sizeof msg), msg);
}
void ui_ren_key(int key, int vk) {
    unsigned char down[256];
    size_t n = strlen(ui_saves.ren_name);
    int c = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') ? vk
            : vk >= 96 && vk <= 105                              ? '0' + vk - 96
            : vk == ' ' || vk == 189 || vk == 109                ? '_'
                                                                 : 0;
    if (key == K_ESC)
        ui_saves.ren = 0;
    else if (key == K_ENTER) {
        if (!saves_game_running()) ren_go();
    } else if (key == K_LEFT || key == K_RIGHT)
        ui_saves.ren_all = 0;
    else if (vk == 8 || vk == 46) {
        if (ui_saves.ren_all || !n)
            ui_saves.ren_name[0] = 0;
        else if (vk == 8)
            ui_saves.ren_name[n - 1] = 0;
        ui_saves.ren_all = 0;
    } else if (c && !(plat_keys(down) && down[17])) {
        if (ui_saves.ren_all) n = 0;
        if (n < 6) {
            ui_saves.ren_name[n] = (char)c;
            ui_saves.ren_name[n + 1] = 0;
        }
        ui_saves.ren_all = 0;
    }
}
/* one star for each time the character started over at level 99, as the game shows them */
static void prestige_star(float cx, float cy, float r) {
    static const float px[5] = { 0, .5878f, -.9511f, .9511f, -.5878f },
                       py[5] = { -1, .809f, -.309f, -.309f, .809f }; /* every second corner: a star in one line */
    Color c = HEX(0xb06bff, 255);
    for (int i = 0; i < 5; i++)
        gfx_line(ui_canvas, X(cx + px[i] * r), X(cy + py[i] * r), X(cx + px[(i + 1) % 5] * r), X(cy + py[(i + 1) % 5] * r),
                 2 * ui_scale, c);
    gfx_circle(ui_canvas, X(cx), X(cy), X(r * .42f), c);
}
void ui_saves_page(void) {
    static float total;
    Game *g = &g_games[ui_sel];
    float x = 276, w = LW - 276 - 56, top = 150, view = LH - top - 30;
    char msg[256], p[PATHMAX + 64], t[400], u[64];
    if (!ui_gs_head(
            "Save files",
            "Your heroes, as the game last saved them. \"Back up all\" also keeps the settings of the game and the launcher."))
        return;
    long long tick = plat_now_ms();
    static char was[PATHMAX];
    if (!ui_saves.at || tick - ui_saves.at >= 2000 || strcmp(was, g->install)) {
        ui_saves.rev = saves_look(g->install, 0);
        ui_saves.at = tick;
        snprintf(was, sizeof was, "%s", g->install);
    }
    int nh, nb, run = saves_game_running();
    const SaveHero *hs = saves_heroes(&nh);
    if (ui_button(3600, x + w - 150, 72, 150, 44, "Open folder", 0, 1)) {
        snprintf(p, sizeof p, "%s/save", g->install);
        if (plat_exists(p))
            plat_open_folder(p);
        else
            ui_status("There is no save folder yet. The game makes it when it first saves.", 0);
    }
    if (ui_button(3601, x + w - 312, 72, 150, 44, "Back up all", 0, 1)) {
        sv_did(saves_backup(g->install, SV_ALL, msg, sizeof msg), msg);
        return;
    }
    if (ui_button(3604, x + w - 494, 72, 170, 44, "Import backup...", 0, !run)) {
        char id[64];
        if (plat_pick_folder(p, PATHMAX, "Choose a backup, a folder of backups, or another Gauntlet folder")) {
            sv_did(saves_import(g->install, p, id, msg, sizeof msg), msg);
            ui_saves.trash[0] = 0;
            if (id[0]) {
                snprintf(ui_saves.open, sizeof ui_saves.open, "%s", id);
                ui_saves.show = 1;
            }
        }
        return;
    }

    float maxs = total - view;
    if (maxs < 0) maxs = 0;
    if (ui_inside(x, top, w, view) && ui_wheel != 0) {
        ui_scroll[ui_page] -= ui_wheel * 60;
        ui_wheel = 0;
    }
    if (ui_scroll[ui_page] > maxs) ui_scroll[ui_page] = maxs;
    if (ui_scroll[ui_page] < 0) ui_scroll[ui_page] = 0;
    int click = ui_mouse_click;
    if (!ui_inside(x, top, w, view)) ui_mouse_click = 0;
    gfx_clip((int)X(x - 4), (int)X(top), (int)X(w + 8), (int)X(view));
    float y = top - ui_scroll[ui_page], y0 = y;
    snprintf(t, sizeof t, nh == 1 ? "1 HERO" : "%d HEROES", nh);
    ui_eyebrow(x, y + 8, nh ? t : "HEROES");
    if (run && nh) ui_text(F_REG, 14, 0, x + 130, y + 6, C_WARN, "The game is running. Close it to rename or delete a hero.");
    y += 34;
    if (ui_saves.ren && !ui_ren_hero()) ui_saves.ren = 0;
    if (!nh) {
        ui_rect(x, y, w, 66, 4, HEX(0x19171c, 225));
        ui_outline(x, y, w, 66, 4, 1, C_BOX_LINE);
        ui_text(F_REG, 14.5f, 0, x + 20, y + 22, C_TEXT2, "No saved heroes yet. They appear here once the game has saved one.");
        y += 76;
    }
    for (int i = 0; i < nh; i++) {
        const SaveHero *h = &hs[i];
        if (y > LH || y + 96 < top) {
            y += 96;
            continue;
        }
        int ask = ui_saves.del == h->num + 1 &&
                  ui_saves.del_sum == h->sum; /* (a hero that changed meanwhile isn't the one asked about) */
        int ren = ui_saves.ren == h->num + 1;
        ui_rect(x, y, w, 88, 4, HEX(0x19171c, 225));
        ui_outline(x, y, w, 88, 4, 1, ask ? C_WARN : ren ? ui_alpha(ui_accent, 150) : C_BOX_LINE);
        const Image *im = h->state == SV_OK ? gdl_hero_picture(g->install, h->cls, h->color) : NULL;
        if (im)
            gfx_image(ui_canvas, im, X(x + 1), X(y + 1), X(75), X(86), 1);
        else
            ui_rect(x + 1, y + 1, 75, 86, 3, C_WELL);
        float tx = x + 96, c1 = x + w - 690, c2 = x + w - 540;
        char name[32];
        if (h->state == SV_OK)
            snprintf(name, sizeof name, "%s", h->name);
        else
            snprintf(name, sizeof name, "Hero file %d", h->num);
        if (ask) { /* "Keep" is where "Delete" was, so a double click deletes nothing */
            snprintf(t, sizeof t, "Delete %s?", name);
            ui_text(F_SEMI, 19, 0, tx, y + 11, C_PAPER, t);
            sv_what(h, t, sizeof t);
            if (h->state == SV_OK) {
                size_t n = strlen(t);
                sv_time(h, u, sizeof u);
                if (u[0] > '9') u[0] |= 32;
                snprintf(t + n, sizeof t - n, "  ·  %d gold  ·  saved %s", h->gold, u);
            }
            ui_text(F_REG, 14.5f, 0, tx, y + 38, C_TEXT2, t);
            ui_text(F_REG, 13, 0, tx, y + 61, C_DIM,
                    h->state == SV_OK
                        ? "The hero and their control settings move to the backups below. You can restore them there."
                        : "The file moves to the backups below.");
            if (ui_button(110000 + i, x + w - 272, y + 22, 120, 44, "Delete", 0, !run)) {
                ui_saves.del = 0;
                sv_did(saves_delete(g->install, h->num, ui_saves.rev, msg, sizeof msg), msg);
                goto done;
            }
            if (ui_button(120000 + i, x + w - 140, y + 22, 120, 44, "Keep", 0, 1)) {
                ui_saves.del = 0;
                ui_mouse_click = 0;
            }
            y += 96;
            continue;
        }
        if (ren) { /* "Cancel" is where "Delete..." was */
            const char *bad = saves_name_bad(h->num, ui_saves.ren_name);
            int no = bad && bad[0];
            float bx = tx + 250, nw = ui_text_width(F_SEMI, 19, 1, ui_saves.ren_name);
            ui_text(F_SEMI, 19, 0, tx, y + 14, C_PAPER, "New name for");
            ui_text(F_SEMI, 19, 0, tx, y + 44, ui_accent, h->name);
            ui_rect(bx, y + 11, 180, 38, 3, C_WELL);
            ui_outline(bx, y + 11, 180, 38, 3, 1, no ? C_WARN : ui_alpha(ui_accent, 200));
            if (ui_saves.ren_all)
                ui_rect(bx + 10, y + 17, nw + 6, 26, 2, ui_alpha(ui_accent, 90));
            else
                ui_rect(bx + 14 + nw, y + 18, 2, 24, 0, C_PAPER);
            ui_text(F_SEMI, 19, 1, bx + 13, y + 19, C_PAPER, ui_saves.ren_name);
            ui_text(F_REG, 13, 0, bx, y + 60, no ? C_WARN : C_DIM,
                    no ? bad : "Up to 6 letters and digits. A space is shown as _.");
            if (ui_inside(bx, y + 11, 180, 38) && ui_mouse_click) ui_saves.ren_all = 0;
            if (ui_button(150000 + i, x + w - 272, y + 22, 120, 44, "Rename", 0, !run && !bad)) {
                ren_go();
                goto done;
            }
            if (ui_button(120000 + i, x + w - 140, y + 22, 120, 44, "Cancel", 0, 1)) {
                ui_saves.ren = 0;
                ui_mouse_click = 0;
            }
            y += 96;
            continue;
        }
        int up8 = h->state == SV_OK && h->known ? 8 : 0; /* a third line below gold and date */
        if (h->state == SV_OK) {
            float ty = y + (h->others[0] ? 11 : 19);
            ui_text(F_SEMI, 19, 0, tx, ty, C_PAPER, h->name);
            ui_text(F_REG, 14.5f, 0, tx, ty + 27, C_TEXT2, sv_what(h, t, sizeof t));
            if (h->others[0]) {
                snprintf(t, sizeof t, "Also played: %s", h->others);
                ui_sv_fit(F_REG, 12.5f, c1 - tx - 20, t);
                ui_text(F_REG, 12.5f, 0, tx, y + 61, C_DIM, t);
            }
            for (int k = 0; k < h->stars[h->cls]; k++)
                prestige_star(tx + ui_text_width(F_REG, 14.5f, 0, sv_what(h, t, sizeof t)) + 20 + k * 18, ty + 36, 7.5f);
            ui_text(F_REG, 11, 2, c1, y + 21 - up8, C_DIM, "GOLD");
            snprintf(t, sizeof t, "%d", h->gold);
            ui_text(F_REG, 15.5f, 0, c1, y + 42 - up8 - up8 / 4, HEX(0xe4dccb, 255), t);
            if (up8) {
                snprintf(t, sizeof t, "%d Garm's Seal%s  ·  %d of %d achievements", h->seals, h->seals == 1 ? "" : "s", h->medals,
                         SV_MEDALS);
                ui_text(F_REG, 13, 0, c1, y + 61, C_TEXT2, t);
            }
        } else {
            ui_text(F_SEMI, 19, 0, tx, y + 19, C_WARN, name);
            ui_text(F_REG, 14.5f, 0, tx, y + 47, C_TEXT2, sv_what(h, t, sizeof t));
        }
        ui_text(F_REG, 11, 2, c2, y + 21 - up8, C_DIM, "LAST SAVED");
        ui_text(F_REG, 15.5f, 0, c2, y + 42 - up8 - up8 / 4, HEX(0xe4dccb, 255), sv_time(h, u, sizeof u));
        if (h->state == SV_OK && ui_button(150000 + i, x + w - 336, y + 22, 100, 44, "Rename...", 0, !run)) {
            ren_open(h);
            ui_mouse_click = 0;
        }
        if (h->state == SV_OK && ui_button(3700 + i, x + w - 228, y + 22, 96, 44, "Back up", 0, 1)) {
            sv_did(saves_backup(g->install, h->num, msg, sizeof msg), msg);
            goto done;
        }
        if (ui_button(120000 + i, x + w - 124, y + 22, 104, 44, "Delete...", 0, !run)) {
            ui_saves.del = h->num + 1;
            ui_saves.del_sum = h->sum;
            ui_saves.ren = 0;
            ui_mouse_click = 0;
        }
        y += 96;
    }
    y += 14;
    ui_eyebrow(x, y + 8, "BACKUPS");
    y += 34;
    const SaveBackup *bs = saves_backups(&nb);
    if (run && nb) {
        ui_text(F_REG, 14, 0, x, y, C_WARN, "The game is running. Close it to restore a backup.");
        y += 30;
    }
    if (!nb) {
        ui_text(F_REG, 14.5f, 0, x, y, C_DIM,
                "None yet. A backup is a copy of your heroes and settings that you can put back later. \"Import backup...\" "
                "brings one "
                "in from another folder.");
        y += 30;
    }
    for (int i = 0; i < nb; i++) {
        const SaveBackup *b = &bs[i];
        int ask = !strcmp(ui_saves.trash, b->id), on = !ask && !strcmp(ui_saves.open, b->id), rows = b->n + (b->has != 0),
            many = rows > 1;
        float h = 58 + (on ? rows * 56 + 8 + many * 52 : 0);
        if (ui_saves.show && on) {
            ui_saves.show = 0;
            ui_scroll[ui_page] = y - y0 - 40;
            plat_wake();
        } /* from the next picture on */
        if (y > LH || y + h < top) {
            y += h + 8;
            continue;
        }
        ui_rect(x, y, w, h, 4, HEX(0x19171c, 225));
        ui_outline(x, y, w, h, 4, 1, ask ? C_WARN : on ? ui_alpha(ui_accent, 150) : C_BOX_LINE);
        sv_when(b->when, u, sizeof u);
        size_t n = 0;
        t[0] = 0;
        for (int k = 0; k < b->n && n + 24 < sizeof t; k++)
            n += snprintf(t + n, sizeof t - n, "%s%s", k ? ", " : "",
                          b->h[k].state == SV_OK ? b->h[k].name : "a file that can't be read");
        if (b->has && n + 24 < sizeof t) snprintf(t + n, sizeof t - n, "%s", n ? ", settings" : "Settings");
        if (ask) { /* as with a hero: "Keep" is where "Delete" was */
            char q[96];
            if (u[0] > '9') u[0] |= 32;
            snprintf(q, sizeof q, "Delete the backup from %s?", u);
            ui_text(F_SEMI, 15.5f, 0, x + 20, y + 9, C_PAPER, q);
            ui_sv_fit(F_REG, 13, 560, t);
            n = strlen(t);
            snprintf(t + n, sizeof t - n, ". It moves to the " TRASH_NAME ".");
            ui_text(F_REG, 13, 0, x + 20, y + 33, C_DIM, t);
            if (ui_button(130000 + i, x + w - 272, y + 9, 120, 40, "Delete", 0, 1)) {
                char id[64];
                snprintf(id, sizeof id, "%s", b->id);
                ui_saves.trash[0] = 0;
                sv_did(saves_trash(g->install, id, msg, sizeof msg), msg);
                goto done;
            }
            if (ui_button(140000 + i, x + w - 140, y + 9, 120, 40, "Keep", 0, 1)) {
                ui_saves.trash[0] = 0;
                ui_mouse_click = 0;
            }
            y += h + 8;
            continue;
        }
        ui_text(F_MED, 15.5f, 0, x + 20, y + 19, C_PAPER, u);
        float kx = w < 1172 ? w - 452 : 720;
        ui_sv_fit(F_REG, 14.5f, b->kept ? kx - 270 : w - 272 - 270, t);
        ui_text(F_REG, 14.5f, 0, x + 250, y + 20, C_TEXT2, t);
        if (b->kept)
            ui_text(F_REG, 13, 0, x + kx, y + 21, C_DIM,
                    b->kept == SV_DELETED    ? "Deleted hero"
                    : b->kept == SV_IMPORTED ? "Imported"
                                             : "Replaced by a restore");
        if (ui_button(140000 + i, x + w - 140, y + 9, 120, 40, "Delete...", 0, 1)) {
            snprintf(ui_saves.trash, sizeof ui_saves.trash, "%s", b->id);
            ui_mouse_click = 0;
        }
        if (ui_button(3900 + i, x + w - 272, y + 9, 120, 40, on ? "Close" : "Restore...", 0, 1))
            snprintf(ui_saves.open, sizeof ui_saves.open, "%s", on ? "" : b->id);
        else if (on) {
            int rep = 0, can = 0;
            float yy = y + 58;
            gfx_line(ui_canvas, X(x + 20), X(yy), X(x + w - 20), X(yy), 1, C_LINE);
            yy += 4;
            for (int k = 0; k < b->n; k++) {
                if (!sv_backup_hero(g, 100000 + k, x + 20, yy, w - 40, b, &b->h[k], &rep, &can)) goto done;
                yy += 56;
            }
            if (b->has) {
                if (!sv_backup_settings(g, 3603, x + 20, yy, w - 40, b, &rep, &can)) goto done;
                yy += 56;
            }
            if (many) {
                char id[64];
                snprintf(id, sizeof id, "%s", b->id);
                snprintf(t, sizeof t, rep ? "Restore all, replacing %d" : "Restore all", rep);
                if (ui_button(3602, x + w - 20 - 240, yy + 6, 240, 36, t, 0, can > 0 && !run)) {
                    sv_did(saves_restore(g->install, id, SV_ALL, 0, ui_saves.rev, msg, sizeof msg), msg);
                    goto done;
                }
            }
        }
        y += h + 8;
    }
    total = y - y0 + 10;
done:
    ui_mouse_click = click;
    gfx_noclip(ui_canvas);
}

/* the launcher's own settings */
void ui_launcher_page(void) {
    float x = 276, w = LW - 276 - 56, y = ui_scroll_begin(30);
    int n = 0, was = ui_betas_on(), had = ui_mp_start();
    GSet s[4];
    ui_eyebrow(x, y + 14, "LAUNCHER");
    ui_text(F_BOLD, 40, 0, x, y + 36, C_PAPER, "Launcher");
    y += 92;
    y += ui_text_wrap(
             F_REG, 16, 26, x, y, w < 1100 ? w : 1100, C_TEXT2,
             "Gauntlet Launcher starts the native PC versions of the Gauntlet games. Its own settings and the art pulled from "
             "your game files are kept in " GLDATA_WHERE
             "; the game's saves are in the game folder.\n\nThis is an unofficial fan project, not affiliated with or endorsed "
             "by Warner Bros. Games, Midway or Nintendo. You need your own copy of each game.") +
         22;
    s[n++] = (GSet){
        "Text size", "How large the launcher's text is", NULL, "Launcher", "TextSize", GS_PICK, 1, 0, 0, 0, v0123, n_text, 4
    };
    s[n++] = (GSet){
        "Play music",
        "A random song from your own game files when the launcher opens or you pick a game. It stops while the game runs.",
        NULL,
        "Music",
        "Play",
        GS_SWITCH,
        1
    };
    if (ui_update_have()) {
        s[n++] =
            (GSet){ "Look for updates at start",
                    "Asks GitHub for a newer version when the launcher starts. Nothing is installed until you press the button.",
                    NULL,
                    "Launcher",
                    "CheckUpdates",
                    GS_SWITCH,
                    1 };
        s[n++] = (GSet){
            "Get beta versions",
            "Also offers test versions: newer, but less tried. Off: only finished versions. It never goes back to an older one.",
            NULL,
            "Launcher",
            "BetaVersions",
            GS_SWITCH,
            ui_betas_def()
        };
    }
    ui_scroll_end(y + ui_gs_grid(1300, x, y, w, ui_gs_cols(w), s, n, NULL));
    ui_text_size_load();
    if (ui_betas_on() != was) ui_betas_changed();
    if (ui_mp_start() != had) music_play(!had);
}

void ui_log_page(void) {
    float x = 276, y = 44, w = LW - 276 - 56;
    ui_eyebrow(x, y, "LOG");
    ui_text(F_BOLD, 40, 0, x, y + 22, C_PAPER, "Log");
    Game *g = &g_games[ui_sel];
    static const GSet lg = { "Write log files",
                             "If something goes wrong, send gdl.log from the game folder. After another start of the game it is "
                             "called gdl_previous.log.",
                             NULL,
                             "Launcher",
                             "Logs",
                             GS_SWITCH,
                             1 };
    y += ui_gs_row(1200, x, y + 84, w, &lg, 1) + 4;
#ifdef _WIN32
    if (g->state == G_READY) { /* port/host/report.h; the same switch is in the game's Game Options */
        static const GSet cr = {
            "Crash reports",
            "Off: nothing is ever sent. On: after a crash the game shows you a short report and asks whether to send it.",
            "game.ini",
            "Game",
            "CrashReports",
            GS_SWITCH,
            0
        };
        y += ui_gs_row(1204, x, y + 84, w, &cr, 1);
        y += ui_text_wrap(
                 F_REG, 13, 20, x + 18, y + 86, w - 36, C_DIM,
                 "In a report: the game's version, your Windows version, graphics card and driver, the graphics settings you "
                 "changed, where the game stopped and a few technical lines. "
                 "Never in it: names, chat, internet addresses, match codes, passwords, folders or saves. It goes to the "
                 "port's own server at Cloudflare, which sees your internet address as any website does; the address is not "
                 "kept. Only the port's maker reads the reports, and they are deleted within 30 days.") +
             8;
    }
#endif
    ui_rect(x, y + 90, w, LH - y - 140, 4, HEX(0x0e0d10, 235));
    ui_outline(x, y + 90, w, LH - y - 140, 4, 1, HEX(0x37333e, 255));
    if (g->state != G_READY) {
        ui_text(F_MONO, 13, 0, x + 20, y + 110, C_DIM, "Choose the game folder on the Set up page first.");
        return;
    }
    char p[PATHMAX + 64];
    snprintf(p, sizeof p, "%s/gdl.log", g->install);
    FILE *f = fopen(p, "rb");
    if (!f) {
        ui_text(F_MONO, 13, 0, x + 20, y + 110, C_DIM, "No log yet. The game writes one while the switch above is on.");
        return;
    }
    static char buf[16384];
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    long st = n > 16000 ? n - 16000 : 0;
    fseek(f, st, SEEK_SET);
    size_t got = fread(buf, 1, 16000, f);
    buf[got] = 0;
    fclose(f);
    char *lines[64];
    int nl = 0;
    char *s = buf;
    char *nlp;
    while ((nlp = strchr(s, '\n'))) {
        *nlp = 0;
        if (nl == 64) {
            memmove(lines, lines + 1, sizeof lines[0] * 63);
            nl--;
        }
        lines[nl++] = s;
        s = nlp + 1;
    }
    int show = (int)((LH - y - 180) / 19);
    int from = nl > show ? nl - show : 0;
    gfx_clip((int)X(x), (int)X(y + 90), (int)X(w - 10), (int)X(LH - y - 140));
    for (int i = from; i < nl; i++) {
        char *c = strchr(lines[i], '\r');
        if (c) *c = 0;
        ui_text(F_MONO, 12.5f, 0, x + 20, y + 108 + (i - from) * 19, C_TEXT2, lines[i]);
    }
    gfx_noclip(ui_canvas);
}
