/* Host regression test for the home screen's app list: pages of up to
 * MAX_APPS apps read from /etc/own/apps and laid out inside the grid without
 * overlapping, and the list written back after a move in its new order,
 * with comments and the apps past MAX_LISTED kept. A list that inkwell-apps replaces while
 * home runs is read again; the list home writes itself is not. Hidden apps
 * leave the grid and keep their places in the file. Usage: homeapps <scratch dir> */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static FILE *fixture_fopen(const char *, const char *);
static int fixture_rename(const char *, const char *);
static int fixture_stat(const char *, struct stat *);
#define fopen fixture_fopen
#define rename fixture_rename
#define stat(p, s) fixture_stat(p, s)
#define main home_main
#include "../ui/home.c"
#undef main
#undef stat
#undef rename
#undef fopen

static const char *dir;

/* /etc/own/... is the scratch dir's own/... */
static const char *moved(const char *path, char *out, size_t n) {
    if (strncmp(path, "/etc/own/", 9)) return path;
    snprintf(out, n, "%s/own/%s", dir, path + 9);
    return out;
}
static FILE *fixture_fopen(const char *path, const char *mode) {
    char p[600];
    return fopen(moved(path, p, sizeof p), mode);
}
static int fixture_rename(const char *from, const char *to) {
    char a[600], b[600];
    return rename(moved(from, a, sizeof a), moved(to, b, sizeof b));
}

static int fixture_stat(const char *path, struct stat *s) {
    char p[600];
    return stat(moved(path, p, sizeof p), s);
}

static unsigned checks;
static void check(int ok, const char *what) {
    ++checks;
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); exit(1); }
}

/* An apps file: a comment, a line that is not an app, then n apps named
 * A0, A1, ... */
static void write_apps(int n) {
    char p[600];
    snprintf(p, sizeof p, "%s/own/apps", dir);
    FILE *f = fopen(p, "w");
    if (!f) { perror(p); exit(2); }
    fputs("# Label|icon|command\n", f);
    fputs("Broken|no command\n", f);
    for (int i = 0; i < n; i++) fprintf(f, "A%d|book|/bin/a%d\n", i, i);
    fclose(f);
}

static void load(int n) {
    write_apps(n);
    napps = 0;
    load_config();
    layout();
}

static int overlap(rect a, rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static void grid_fits(void) {
    for (int i = 0; i < napps; i++) {
        rect r = apps[i].r;
        check(r.x >= MARGIN && r.x + r.w <= W - MARGIN, "a cell inside the margins");
        check(r.y >= GRID_Y && r.y + r.h <= GRID_BOTTOM, "a cell above the slider");
        for (int j = 0; j < i; j++) check(!overlap(r, apps[j].r), "cells do not overlap");
    }
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    dir = argv[1];
    char p[600];
    snprintf(p, sizeof p, "%s/own", dir);
    mkdir(p, 0755);
    W = 1072; H = 1448;

    check(wifi_use("/usr/local/bin/notes") == WIFI_NO && wifi_use("/usr/local/bin/books --x") == WIFI_NO, "Inkwell's apps bring Wi-Fi back themselves");
    check(wifi_use("/usr/local/bin/browser") == WIFI_AT_START && wifi_use("/usr/local/bin/term") == WIFI_WHILE_OPEN, "the Browser gets it at once, the Terminal keeps it");
    check(wifi_use("/usr/local/apps/verso/verso") == WIFI_WHILE_OPEN && wifi_use("/usr/local/bin/notes2") == WIFI_WHILE_OPEN && wifi_use("cd /x && ./y") == WIFI_WHILE_OPEN,
          "an app that isn't Inkwell's keeps it");

    load(17); /* the stock list, Library and Verso */
    check(napps == 17 && !strcmp(apps[0].label, "A0") && !strcmp(apps[16].label, "A16"), "seventeen apps are all shown, and a line with one | is not an app");
    grid_fits();

    load(MAX_APPS + 2);
    check(napps == MAX_APPS && npages == 2, "the first page stops at MAX_APPS, and the rest get a second");
    grid_fits();
    check(apps[MAX_APPS - 1].r.y + apps[MAX_APPS - 1].r.h > GRID_BOTTOM - apps[0].r.h, "the last row reaches the bottom of the grid");
    check(!prev_page.w && next_page.w && next_page.y >= slider_r.y + slider_r.h && next_page.y + next_page.h <= H, "only an arrow to the next page, clear of the slider");
    page = 2;
    load_page();
    layout();
    check(napps == 2 && !strcmp(apps[0].label, "A20") && prev_page.w && !next_page.w, "the second page has the other two");
    grid_fits();
    page = 1;
    load_page();

    /* A drag of the first app to the end of its page, written back. */
    move_app(0, MAX_APPS - 1);
    check(!strcmp(apps[0].label, "A1") && !strcmp(apps[MAX_APPS - 1].label, "A0") && npages == 2, "a drag moves the app, on its page");
    page = 2;
    load_page();
    check(napps == 2 && !strcmp(apps[0].label, "A20"), "the other page is as it was");
    page = 1;
    snprintf(p, sizeof p, "%s/own/apps", dir);
    FILE *f = fopen(p, "r");
    check(f != 0, "the list is written back");
    char line[300], want[300];
    int k = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        if (k == 0) snprintf(want, sizeof want, "# Label|icon|command");
        else if (k <= MAX_APPS) { int i = k == MAX_APPS ? 0 : k; snprintf(want, sizeof want, "A%d|book|/bin/a%d", i, i); }
        else snprintf(want, sizeof want, "A%d|book|/bin/a%d", k - 1, k - 1);
        if (strcmp(line, want)) fprintf(stderr, "line %d: got \"%s\", want \"%s\"\n", k, line, want);
        check(!strcmp(line, want), "the comment, then the apps in their new order");
        k++;
    }
    fclose(f);
    check(k == 1 + MAX_APPS + 2, "no line lost or added");
    snprintf(p, sizeof p, "%s/own/apps.new", dir);
    check(access(p, F_OK) != 0, "the new list replaced the old one");
    snprintf(p, sizeof p, "%s/own/apps.pages", dir);
    unlink(p);

    /* inkwell-apps adds an app the way it writes: a new file renamed over
     * the old one. Home's own write after a drag is not a change. */
    load(5);
    apps_changed();
    check(!reload_if_changed(), "an unchanged list is not read again");
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s/own/apps.tmp", dir);
    snprintf(p, sizeof p, "%s/own/apps", dir);
    f = fopen(tmp, "w");
    fputs("A0|book|/bin/a0\nNew|terminal|/usr/local/apps/new/run\n", f);
    fclose(f);
    rename(tmp, p);
    check(reload_if_changed() && napps == 2 && !strcmp(apps[1].label, "New"), "a replaced list is read again");
    check(apps[1].r.w > 0 && apps[1].r.y >= GRID_Y, "the new app gets a cell");
    check(!reload_if_changed(), "it is read once");
    move_app(0, 1);
    apps_changed();
    check(!reload_if_changed(), "home's own write is not read again");

    /* Hidden apps leave the grid, free their places, and keep their lines. */
    snprintf(p, sizeof p, "%s/own/apps.hidden", dir);
    write_apps(MAX_APPS + 2);
    hidden_load();
    check(!nhidden, "no file hides nothing");
    check(!hidden_set("/bin/a1", 1) && !hidden_set("/bin/a3", 1) && !hidden_set("/bin/a3", 1), "two apps are hidden");
    check(hidden_set(SETTINGS_CMD, 1) < 0, "Settings cannot be hidden");
    check(reload_if_changed() && !reload_if_changed(), "a changed hidden list is read once");
    check(nhidden == 2 && napps == MAX_APPS && npages == 1, "hiding makes room for the apps past the last place");
    check(!strcmp(apps[1].label, "A2") && !strcmp(apps[2].label, "A4") && !strcmp(apps[MAX_APPS - 1].label, "A21"), "the others close up in order");
    grid_fits();
    move_app(0, 1);
    check(!hidden_set("/bin/a1", 0) && !hidden_set("/bin/a3", 0), "both are shown again");
    load_config();
    check(!strcmp(apps[0].label, "A1") && !strcmp(apps[1].label, "A2") && !strcmp(apps[2].label, "A0") && !strcmp(apps[3].label, "A3") &&
              !strcmp(apps[4].label, "A4") && napps == MAX_APPS,
          "a drag moved the apps on home and left the hidden ones in their places");
    f = fopen(p, "w");
    fprintf(f, "# a comment\n\n%s\n/bin/gone\n/bin/a5\n/bin/a5\n", SETTINGS_CMD);
    fclose(f);
    hidden_load();
    check(nhidden == 2 && hidden_find(SETTINGS_CMD) < 0 && hidden_find("/bin/a5") == 1, "Settings, blanks and repeats in the file are ignored");

    /* Pages the owner arranged. */
    unlink(p);
    load(6);
    check(npages == 1, "six apps are one page");
    check(list_move(4, 2, nlisted) == 5 && !list_save(), "an app moves to a new page");
    load_config();
    check(npages == 2 && napps == 5 && page_count(2) == 1, "the page stays after a reload, though the first has room");
    check(list_move(0, 2, 5) == 4 && !list_save(), "another goes before it");
    page = 2;
    load_config();
    check(napps == 2 && !strcmp(apps[0].label, "A0") && !strcmp(apps[1].label, "A4"), "in that order");
    snprintf(p, sizeof p, "%s/own/apps", dir);
    f = fopen(p, "a");
    fputs("New|book|/bin/new\n", f);
    fclose(f);
    load_config();
    check(napps == 3 && !strcmp(apps[2].label, "New"), "a new app goes on the last page");
    check(!hidden_set("/bin/a0", 1) && !hidden_set("/bin/a4", 1) && !hidden_set("/bin/new", 1), "the second page is hidden");
    load_config();
    check(npages == 1 && page == 1 && napps == 4, "a page with only hidden apps closes, and home goes to one there is");
    check(!hidden_set("/bin/a0", 0), "one is shown again");
    page = 2;
    load_config();
    check(npages == 2 && napps == 1 && !strcmp(apps[0].label, "A0"), "on the page it was on");
    page = 1;
    hidden_set("/bin/a4", 0);
    hidden_set("/bin/new", 0);

    load(MAX_APPS + 3);
    check(!list_save(), "pages that were never arranged are not written down as arranged");
    snprintf(p, sizeof p, "%s/own/apps.pages", dir);
    unlink(p);
    load_config();
    check(list_move(MAX_APPS, 1, 0) < 0 && nlisted == MAX_APPS + 3, "a full page takes no more, and nothing moves");
    check(list_move(0, 1, 3) == 2 && list_move(MAX_APPS, 3, nlisted) == nlisted - 1 && npages == 2 && !list_save() && npages == 3, "a third page");
    load(MAX_LISTED + 4);
    unlink(p);
    load_config();
    check(nlisted == MAX_LISTED && npages == MAX_PAGES, "the pages stop at MAX_PAGES");
    list_move(0, 1, 2);
    check(!list_save(), "a long list is saved");
    snprintf(p, sizeof p, "%s/own/apps", dir);
    f = fopen(p, "r");
    for (k = 0; fgets(line, sizeof line, f); k++);
    fclose(f);
    check(k == 1 + MAX_LISTED + 4, "with the apps past MAX_LISTED");

    printf("PASS home apps: %u checks\n", checks);
    return 0;
}
