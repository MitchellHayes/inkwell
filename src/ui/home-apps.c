/* home-apps: Settings' Home apps screen. Lists every app in /etc/own/apps,
 * also the ones past home's last place, a page at a time. A tap hides one
 * from home or shows it again. Nothing is uninstalled. Home reads the list
 * again when Settings closes. */
#include "ui.h"
#include "homelist.h"
#include <sys/file.h>

#define PAGE_ROWS 8
#define LIST_Y 240
#define ROW_H 118
#define PAGER_Y 1200
#define MESSAGE_Y (H - 120)

static app rows[MAX_LISTED];
static int nrows, page;
static rect prev_btn, next_btn;
static char message[120];

static void load_rows(void) {
    char line[300];
    hidden_load();
    nrows = 0;
    FILE *f = fopen(APPS_FILE, "r");
    while (f && nrows < MAX_LISTED && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        nrows += app_parse(line, &rows[nrows]);
    }
    if (f) fclose(f);
    int pages = (nrows + PAGE_ROWS - 1) / PAGE_ROWS;
    if (page >= pages) page = pages ? pages - 1 : 0;
}

/* How many apps that are not hidden come before row i. */
static int shown_before(int i) {
    int n = 0;
    while (i-- > 0) n += hidden_find(rows[i].cmd) < 0;
    return n;
}

static void draw_list(void) {
    char buf[80], fit[80];
    int pages = (nrows + PAGE_ROWS - 1) / PAGE_ROWS;
    header("Home apps");
    snprintf(buf, sizeof buf, "Tap an app to hide it or show it. Home has room for %d.", MAX_APPS);
    text(&f_ui, 28, MARGIN, 180, buf, 0x60);
    for (int i = 0; i < nrows; i++) rows[i].r = (rect){0, 0, 0, 0};
    for (int i = page * PAGE_ROWS; i < nrows && i < (page + 1) * PAGE_ROWS; i++) {
        app *a = &rows[i];
        int y = LIST_Y + (i % PAGE_ROWS) * ROW_H, off = hidden_find(a->cmd) >= 0;
        int fixed = !strcmp(a->cmd, SETTINGS_CMD), full = !off && shown_before(i) >= MAX_APPS;
        a->r = (rect){MARGIN, y, W - 2 * MARGIN, ROW_H - 12};
        rrect_line(a->r.x, a->r.y, a->r.w, a->r.h, 20, 3, off ? 0xA0 : BLACK);
        icon(a->icon, MARGIN + 66, y + (ROW_H - 12) / 2, 72);
        text_fit(&f_ui_bold, 36, a->label, W - 2 * MARGIN - 480, fit, sizeof fit);
        text(&f_ui_bold, 36, MARGIN + 130, y + 32, fit, off ? 0x80 : BLACK);
        text_right(&f_ui_bold, 30, W - MARGIN - 30, y + 36,
                   off ? "Hidden" : full ? "No room on home" : fixed ? "Always shown" : "Shown", off || fixed ? 0x80 : BLACK);
    }
    prev_btn = next_btn = (rect){0, 0, 0, 0};
    if (pages > 1) {
        if (page > 0) { prev_btn = (rect){MARGIN, PAGER_Y, 260, 80}; pill(prev_btn, "Previous", 0); }
        if (page < pages - 1) { next_btn = (rect){W - MARGIN - 260, PAGER_Y, 260, 80}; pill(next_btn, "Next", 0); }
        snprintf(buf, sizeof buf, "Page %d of %d", page + 1, pages);
        text_center(&f_ui, 28, W / 2, PAGER_Y + 22, buf, 0x60);
    }
    text_fit(&f_ui, 30, message, W - 2 * MARGIN, fit, sizeof fit);
    text(&f_ui, 30, MARGIN, MESSAGE_Y, fit, 0x40);
    flip();
}

/* Hides row i, or shows it if home has room. The list is read again under
 * inkwell-apps's lock, so an install that just ended is seen. */
static void toggle(int i) {
    char cmd[200];
    message[0] = 0;
    snprintf(cmd, sizeof cmd, "%s", rows[i].cmd);
    if (!strcmp(cmd, SETTINGS_CMD)) {
        snprintf(message, sizeof message, "Settings stays, so you can get back here.");
        return;
    }
    int lock = open(APPS_LOCK, O_CREAT | O_WRONLY, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)) {
        snprintf(message, sizeof message, "An app is being installed. Try again in a moment.");
        if (lock >= 0) close(lock);
        return;
    }
    load_rows();
    int hide = hidden_find(cmd) < 0;
    if (!hide && shown_before(nrows) >= MAX_APPS) snprintf(message, sizeof message, "Home is full. Hide another app first.");
    else if (hidden_set(cmd, hide)) snprintf(message, sizeof message, "Could not save the change.");
    close(lock);
    load_rows(); /* what is saved, also after a save that failed */
}

int main(void) {
    if (fb_open() || fonts_load()) return 1;
    input_open();
    load_rows();
    draw_list();
    for (;;) {
        event e = input_wait(-1);
        if (e.type == EV_POWER) { sleep_now(); load_rows(); draw_list(); continue; }
        if (e.type == EV_DOWN) {
            if (hit(back_btn, e.x, e.y)) press_on(back_btn);
            else if (hit(prev_btn, e.x, e.y)) press_on(prev_btn);
            else if (hit(next_btn, e.x, e.y)) press_on(next_btn);
            else for (int i = 0; i < nrows; i++) if (hit(rows[i].r, e.x, e.y)) press_on(rows[i].r);
            continue;
        }
        if (e.type != EV_TAP) continue;
        if (hit(back_btn, e.x, e.y)) return 0;
        int i = 0;
        while (i < nrows && !hit(rows[i].r, e.x, e.y)) i++;
        if (hit(prev_btn, e.x, e.y)) { page--; message[0] = 0; }
        else if (hit(next_btn, e.x, e.y)) { page++; message[0] = 0; }
        else if (i < nrows) toggle(i);
        else { press_off(); continue; }
        press_forget();
        draw_list();
    }
}
