/* homelist.h: the apps on the home screen, for home and for Settings' Home
 * apps page. /etc/own/apps has one "Label|icon|command" per line, and
 * /etc/own/apps.hidden the commands of the ones the owner hid, one per
 * line. A hidden app keeps its line, and so its place, in the apps file,
 * which inkwell-apps and an update match line by line. Settings cannot be
 * hidden, as it is the way back. Include it once, after ui.h. */
#ifndef HOMELIST_H
#define HOMELIST_H

#define APPS_FILE "/etc/own/apps"
#define HIDDEN_FILE "/etc/own/apps.hidden"
#define APPS_LOCK "/run/inkwell-apps.lock" /* inkwell-apps holds it while it works */
#define SETTINGS_CMD "/usr/local/bin/settings"
/* Four columns of five rows: more makes the labels touch. */
#define MAX_APPS 20
#define MAX_LISTED 100

typedef struct { char label[32], icon[16], cmd[200]; rect r; } app;
static char hidden[MAX_LISTED][200];
static int nhidden;

/* Reads one line of the apps file. 0 when it is a comment or not an app. */
static int app_parse(const char *line, app *p) {
    const char *a = strchr(line, '|'), *b = a ? strchr(a + 1, '|') : 0;
    if (line[0] == '#' || !b) return 0;
    snprintf(p->label, sizeof p->label, "%.*s", (int)(a - line), line);
    snprintf(p->icon, sizeof p->icon, "%.*s", (int)(b - a - 1), a + 1);
    snprintf(p->cmd, sizeof p->cmd, "%s", b + 1);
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
#endif
