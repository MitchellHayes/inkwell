/* home-apps: Settings' Home apps screen. Lists every app in /etc/own/apps,
 * a page at a time. A tap hides one from home or shows it again. Nothing is
 * uninstalled. Arrange shows home's pages: tap an app, turn to another page
 * if it goes there, and tap its new place. Home reads the list again when
 * Settings closes. */
#include "ui.h"
#include "homelist.h"
#include <sys/file.h>

#define PAGE_ROWS 8
#define LIST_Y 240
#define ROW_H 118
#define PAGER_Y 1200
#define MESSAGE_Y (H - 120)

static int list_page;
static rect prev_btn, next_btn, arrange_btn, cancel_btn;
static char message[120];

static void draw_message(void) {
    char fit[120];
    text_fit(&f_ui, 30, message, W - 2 * MARGIN, fit, sizeof fit);
    text(&f_ui, 30, MARGIN, MESSAGE_Y, fit, 0x40);
}

/* next is the next button's label, or 0 for none. */
static void draw_pager(int at, int pages, const char *next) {
    char buf[40];
    prev_btn = next_btn = (rect){0, 0, 0, 0};
    if (at > 1) { prev_btn = (rect){MARGIN, PAGER_Y, 260, 80}; pill(prev_btn, "Previous", 0); }
    if (next) { next_btn = (rect){W - MARGIN - 260, PAGER_Y, 260, 80}; pill(next_btn, next, 0); }
    if (at > pages) snprintf(buf, sizeof buf, "New page");
    else snprintf(buf, sizeof buf, "Page %d of %d", at, pages);
    text_center(&f_ui, 28, W / 2, PAGER_Y + 22, buf, 0x60);
}

/* inkwell-apps's lock, so nothing is installed while the list changes. */
static int lock_list(void) {
    int lock = open(APPS_LOCK, O_CREAT | O_WRONLY, 0600);
    if (lock >= 0 && !flock(lock, LOCK_EX | LOCK_NB)) return lock;
    if (lock >= 0) close(lock);
    snprintf(message, sizeof message, "An app is being installed. Try again in a moment.");
    return -1;
}

static int find(const char *cmd) {
    for (int i = 0; i < nlisted; i++) if (!strcmp(listed[i].cmd, cmd)) return i;
    return -1;
}

/* ---- the list ------------------------------------------------------------------ */

static void draw_list(void) {
    char fit[80];
    int pages = (nlisted + PAGE_ROWS - 1) / PAGE_ROWS;
    if (list_page >= pages) list_page = pages ? pages - 1 : 0;
    header("Home apps");
    arrange_btn = (rect){W - MARGIN - 240, 46, 240, 80};
    pill(arrange_btn, "Arrange", 0);
    text(&f_ui, 28, MARGIN, 180, "Tap an app to hide it or show it. Arrange moves apps between pages.", 0x60);
    for (int i = 0; i < nlisted; i++) listed[i].r = (rect){0, 0, 0, 0};
    for (int i = list_page * PAGE_ROWS; i < nlisted && i < (list_page + 1) * PAGE_ROWS; i++) {
        app *a = &listed[i];
        int y = LIST_Y + (i % PAGE_ROWS) * ROW_H, fixed = !strcmp(a->cmd, SETTINGS_CMD);
        a->r = (rect){MARGIN, y, W - 2 * MARGIN, ROW_H - 12};
        rrect_line(a->r.x, a->r.y, a->r.w, a->r.h, 20, 3, a->hidden ? 0xA0 : BLACK);
        icon(a->icon, MARGIN + 66, y + (ROW_H - 12) / 2, 72);
        text_fit(&f_ui_bold, 36, a->label, W - 2 * MARGIN - 480, fit, sizeof fit);
        text(&f_ui_bold, 36, MARGIN + 130, y + 32, fit, a->hidden ? 0x80 : BLACK);
        if (a->hidden) snprintf(fit, sizeof fit, "Hidden");
        else if (fixed) snprintf(fit, sizeof fit, "Always shown");
        else if (npages > 1) snprintf(fit, sizeof fit, "On page %d", a->page);
        else snprintf(fit, sizeof fit, "Shown");
        text_right(&f_ui_bold, 30, W - MARGIN - 30, y + 36, fit, a->hidden || fixed ? 0x80 : BLACK);
    }
    if (pages > 1) draw_pager(list_page + 1, pages, list_page < pages - 1 ? "Next" : 0);
    else prev_btn = next_btn = (rect){0, 0, 0, 0};
    draw_message();
    flip();
}

/* Hides app i, or shows it. The list is read again under the lock, so an
 * install that just ended is seen. */
static void toggle(int i) {
    char cmd[200];
    message[0] = 0;
    snprintf(cmd, sizeof cmd, "%s", listed[i].cmd);
    if (!strcmp(cmd, SETTINGS_CMD)) {
        snprintf(message, sizeof message, "Settings stays, so you can get back here.");
        return;
    }
    int lock = lock_list();
    if (lock < 0) return;
    hidden_load();
    if (hidden_set(cmd, hidden_find(cmd) < 0)) snprintf(message, sizeof message, "Could not save the change.");
    close(lock);
    list_load(); /* what is saved, also after a save that failed */
}

/* ---- arranging the pages --------------------------------------------------------- */

#define GRID_Y 250
#define CELL_H 184
#define COLS 4

static int view = 1;     /* the page on screen, which may be one past the last */
static char held[200];   /* the command of the app picked up, or empty */
static rect slots[MAX_APPS];
static int slot_app[MAX_APPS]; /* index in listed, or -1 */

static void draw_arrange(void) {
    char buf[120], fit[80];
    int n = 0, h = held[0] ? find(held) : -1, cw = (W - 2 * MARGIN) / COLS;
    header("Arrange");
    if (h >= 0) snprintf(buf, sizeof buf, "Tap the new place for %s, here or on another page.", listed[h].label);
    else snprintf(buf, sizeof buf, "Tap an app to move it.");
    text(&f_ui, 28, MARGIN, 180, buf, 0x60);
    for (int i = 0; i < MAX_APPS; i++) {
        slots[i] = (rect){MARGIN + i % COLS * cw, GRID_Y + i / COLS * CELL_H, cw, CELL_H};
        slot_app[i] = -1;
    }
    for (int i = 0; i < nlisted && n < MAX_APPS; i++) {
        if (listed[i].hidden || listed[i].page != view) continue;
        rect r = slots[n];
        int cx = r.x + r.w / 2;
        slot_app[n++] = i;
        ring(cx, r.y + 68, 56, 3, 0x40);
        icon(listed[i].icon, cx, r.y + 68, 92);
        text_fit(&f_ui_bold, 28, listed[i].label, r.w - 12, fit, sizeof fit);
        text_center(&f_ui_bold, 28, cx, r.y + 134, fit, BLACK);
        if (i == h) frame(r.x + 6, r.y + 2, r.w - 12, r.h - 6, 5, BLACK);
    }
    /* The free place at the end, for the app picked up. */
    if (h >= 0 && n < MAX_APPS) rrect_line(slots[n].x + 14, slots[n].y + 8, slots[n].w - 28, slots[n].h - 18, 20, 3, 0x80);
    int more = view < npages, add = h >= 0 && view == npages && npages < MAX_PAGES;
    draw_pager(view, npages, more ? "Next" : add ? "New page" : 0);
    cancel_btn = h >= 0 ? (rect){W - MARGIN - 260, PAGER_Y + 100, 260, 80} : (rect){0, 0, 0, 0};
    if (h >= 0) pill(cancel_btn, "Cancel", 0);
    draw_message();
    flip();
}

/* Puts the held app in a place on the page on screen: an app's, which
 * moves along as in a drag on home, or the end of the page. */
static void place(int slot) {
    char target[200] = "";
    if (slot_app[slot] >= 0) snprintf(target, sizeof target, "%s", listed[slot_app[slot]].cmd);
    if (!strcmp(target, held)) { held[0] = 0; return; }
    int lock = lock_list();
    if (lock < 0) return;
    list_load();
    int i = find(held), to = target[0] ? find(target) : nlisted;
    if (i >= 0 && to >= 0) {
        if (to < nlisted && to > i && listed[to].page == listed[i].page) to++;
        if (list_move(i, view, to) < 0) snprintf(message, sizeof message, "This page is full. Move an app off it first.");
        else {
            if (list_save()) snprintf(message, sizeof message, "Could not save the change.");
            list_load();
            i = find(held);
            if (i >= 0) view = listed[i].page;
            held[0] = 0;
        }
    }
    close(lock);
}

static void arrange(void) {
    held[0] = message[0] = 0;
    view = 1;
    draw_arrange();
    for (;;) {
        event e = input_wait(-1);
        int s = 0;
        if (e.type == EV_POWER) { sleep_now(); held[0] = 0; list_load(); if (view > npages) view = npages; draw_arrange(); continue; }
        if (e.type != EV_DOWN && e.type != EV_TAP) continue;
        while (s < MAX_APPS && !(hit(slots[s], e.x, e.y) && (slot_app[s] >= 0 || held[0]))) s++;
        if (e.type == EV_DOWN) {
            if (hit(back_btn, e.x, e.y)) press_on(back_btn);
            else if (hit(prev_btn, e.x, e.y)) press_on(prev_btn);
            else if (hit(next_btn, e.x, e.y)) press_on(next_btn);
            else if (hit(cancel_btn, e.x, e.y)) press_on(cancel_btn);
            else if (s < MAX_APPS) press_on(slots[s]);
            continue;
        }
        message[0] = 0;
        press_forget();
        if (hit(back_btn, e.x, e.y)) return;
        if (hit(prev_btn, e.x, e.y)) view--;
        else if (hit(next_btn, e.x, e.y)) view++;
        else if (hit(cancel_btn, e.x, e.y)) { held[0] = 0; if (view > npages) view = npages; }
        else if (s < MAX_APPS && held[0]) place(s);
        else if (s < MAX_APPS) snprintf(held, sizeof held, "%s", listed[slot_app[s]].cmd);
        else continue;
        draw_arrange();
    }
}

int main(void) {
    if (fb_open() || fonts_load()) return 1;
    input_open();
    list_load();
    draw_list();
    for (;;) {
        event e = input_wait(-1);
        if (e.type == EV_POWER) { sleep_now(); list_load(); draw_list(); continue; }
        if (e.type == EV_DOWN) {
            if (hit(back_btn, e.x, e.y)) press_on(back_btn);
            else if (hit(arrange_btn, e.x, e.y)) press_on(arrange_btn);
            else if (hit(prev_btn, e.x, e.y)) press_on(prev_btn);
            else if (hit(next_btn, e.x, e.y)) press_on(next_btn);
            else for (int i = 0; i < nlisted; i++) if (hit(listed[i].r, e.x, e.y)) press_on(listed[i].r);
            continue;
        }
        if (e.type != EV_TAP) continue;
        if (hit(back_btn, e.x, e.y)) return 0;
        int i = 0;
        while (i < nlisted && !hit(listed[i].r, e.x, e.y)) i++;
        if (hit(arrange_btn, e.x, e.y)) { press_forget(); arrange(); message[0] = 0; list_load(); }
        else if (hit(prev_btn, e.x, e.y)) { list_page--; message[0] = 0; }
        else if (hit(next_btn, e.x, e.y)) { list_page++; message[0] = 0; }
        else if (i < nlisted) toggle(i);
        else { press_off(); continue; }
        press_forget();
        draw_list();
    }
}
