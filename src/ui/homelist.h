/* homelist.h: the apps on the home screen, for home and for Settings' Home
 * apps page. /etc/own/apps has one "Label|icon|command" per line, and
 * /etc/own/apps.hidden the commands of the ones the owner hid, one per
 * line. A hidden app keeps its line, and so its place, in the apps file,
 * which inkwell-apps and an update match line by line. Settings cannot be
 * hidden, as it is the way back.
 *
 * Home has up to MAX_PAGES pages of MAX_APPS apps, in the order of the apps
 * file. /etc/own/apps.pages has one "page|command" per line, once the owner
 * arranged the pages. Without it the apps fill one page after another. An
 * app it doesn't list, such as a new one, goes on the last page, or the
 * next when that is full. Include it once, after ui.h. */
#ifndef HOMELIST_H
#define HOMELIST_H

#define APPS_FILE "/etc/own/apps"
#define HIDDEN_FILE "/etc/own/apps.hidden"
#define PAGES_FILE "/etc/own/apps.pages"
#define APPS_LOCK "/run/inkwell-apps.lock" /* inkwell-apps holds it while it works */
#define SETTINGS_CMD "/usr/local/bin/settings"
/* Four columns of five rows: more makes the labels touch. */
#define MAX_APPS 20
#define MAX_PAGES 5
#define MAX_LISTED (MAX_PAGES * MAX_APPS)

/* page counts from 1, and 0 is an app without one yet. line is the app's
 * own line, written back as it was. */
typedef struct { char label[32], icon[16], cmd[200], line[300]; int page, hidden; rect r; } app;
static char hidden[MAX_LISTED][200];
static int nhidden;

/* Reads one line of the apps file. 0 when it is a comment or not an app. */
static int app_parse(const char *line, app *p) {
    const char *a = strchr(line, '|'), *b = a ? strchr(a + 1, '|') : 0;
    if (line[0] == '#' || !b) return 0;
    snprintf(p->label, sizeof p->label, "%.*s", (int)(a - line), line);
    snprintf(p->icon, sizeof p->icon, "%.*s", (int)(b - a - 1), a + 1);
    snprintf(p->cmd, sizeof p->cmd, "%s", b + 1);
    snprintf(p->line, sizeof p->line, "%s", line);
    p->page = p->hidden = 0;
    return 1;
}

static int hidden_find(const char *cmd) {
    for (int i = 0; i < nhidden; i++) if (!strcmp(hidden[i], cmd)) return i;
    return -1;
}

static void hidden_load(void) {
    char line[300];
    FILE *f = fopen(HIDDEN_FILE, "r");
    nhidden = 0;
    while (f && fgets(line, sizeof line, f) && nhidden < MAX_LISTED) {
        line[strcspn(line, "\n")] = 0;
        if (!line[0] || line[0] == '#' || !strcmp(line, SETTINGS_CMD) || hidden_find(line) >= 0) continue;
        snprintf(hidden[nhidden++], sizeof hidden[0], "%s", line);
    }
    if (f) fclose(f);
}

/* Hides the app with this command, or shows it again, and saves. */
static int hidden_set(const char *cmd, int hide) {
    int i = hidden_find(cmd);
    if (hide && i < 0) {
        if (nhidden == MAX_LISTED || !strcmp(cmd, SETTINGS_CMD)) return -1;
        snprintf(hidden[nhidden++], sizeof hidden[0], "%s", cmd);
    } else if (!hide && i >= 0) {
        memmove(hidden[i], hidden[i + 1], sizeof hidden[0] * (--nhidden - i));
    }
    FILE *f = save_begin(HIDDEN_FILE);
    if (!f) return -1;
    fputs("# Commands of the apps hidden from home, one per line\n", f);
    for (i = 0; i < nhidden; i++) fprintf(f, "%s\n", hidden[i]);
    return save_end(f, HIDDEN_FILE, 1);
}

/* ---- pages -------------------------------------------------------------------- */

static app listed[MAX_LISTED];
static int nlisted, npages, arranged;

static int page_count(int page) {
    int n = 0;
    for (int i = 0; i < nlisted; i++) n += !listed[i].hidden && listed[i].page == page;
    return n;
}

/* Closes up the pages without apps, and counts the rest. A hidden app
 * keeps its page while there is one. */
static void pages_close_up(void) {
    int to[MAX_PAGES + 1] = {0};
    npages = 0;
    for (int p = 1; p <= MAX_PAGES; p++) to[p] = page_count(p) ? ++npages : npages ? npages : 1;
    for (int i = 0; i < nlisted; i++) if (listed[i].page) listed[i].page = to[listed[i].page];
    if (!npages) npages = 1;
}

/* Reads the apps, which are hidden, and the page of each. */
static void list_load(void) {
    char line[300];
    int last = 1;
    hidden_load();
    nlisted = arranged = 0;
    FILE *f = fopen(APPS_FILE, "r");
    while (f && nlisted < MAX_LISTED && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        if (!app_parse(line, &listed[nlisted])) continue;
        listed[nlisted].hidden = hidden_find(listed[nlisted].cmd) >= 0;
        nlisted++;
    }
    if (f) fclose(f);
    f = fopen(PAGES_FILE, "r");
    while (f && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        int page = line[0] - '0';
        if (page < 1 || page > MAX_PAGES || line[1] != '|') continue;
        for (int i = 0; i < nlisted; i++) {
            app *a = &listed[i];
            if (a->page || strcmp(a->cmd, line + 2)) continue;
            if (!a->hidden && page_count(page) >= MAX_APPS) break; /* placed below */
            a->page = page;
            arranged = 1;
            if (!a->hidden && page > last) last = page;
            break;
        }
    }
    if (f) fclose(f);
    for (int i = 0; i < nlisted; i++) {
        if (listed[i].hidden || listed[i].page) continue;
        int p = last;
        while (p <= MAX_PAGES && page_count(p) >= MAX_APPS) p++;
        for (int q = 1; p > MAX_PAGES; q++) if (page_count(q) < MAX_APPS) p = q; /* MAX_LISTED apps always fit */
        listed[i].page = p;
    }
    pages_close_up();
}

/* Moves app i to a page, before app `before`, or to the page's end when
 * that is nlisted. Returns its new index, or -1 when the page is full. */
static int list_move(int i, int page, int before) {
    if (page < 1 || page > MAX_PAGES || (listed[i].page != page && page_count(page) >= MAX_APPS)) return -1;
    app a = listed[i];
    a.page = page;
    memmove(&listed[i], &listed[i + 1], sizeof a * (--nlisted - i));
    if (before > i) before--;
    memmove(&listed[before + 1], &listed[before], sizeof a * (nlisted++ - before));
    listed[before] = a;
    arranged = 1;
    return before;
}

/* Writes the order back, after the comment lines and before any apps past
 * MAX_LISTED, and the pages once the owner arranged more than one. */
static int list_save(void) {
    char line[300];
    int seen = 0;
    app a;
    pages_close_up();
    FILE *f = save_begin(PAGES_FILE);
    if (!f) return -1;
    fputs("# page|command, for the home screen\n", f);
    for (int i = 0; arranged && npages > 1 && i < nlisted; i++) if (listed[i].page) fprintf(f, "%d|%s\n", listed[i].page, listed[i].cmd);
    if (save_end(f, PAGES_FILE, 0)) return -1;
    FILE *in = fopen(APPS_FILE, "r");
    f = in ? save_begin(APPS_FILE) : 0;
    if (!f) { if (in) fclose(in); return -1; }
    while (fgets(line, sizeof line, in)) if (line[0] == '#') fputs(line, f);
    for (int i = 0; i < nlisted; i++) fprintf(f, "%s\n", listed[i].line);
    rewind(in);
    while (fgets(line, sizeof line, in)) {
        line[strcspn(line, "\n")] = 0;
        if (app_parse(line, &a) && ++seen > MAX_LISTED) fprintf(f, "%s\n", line);
    }
    fclose(in);
    return save_end(f, APPS_FILE, 1);
}
#endif
