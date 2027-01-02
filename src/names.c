/* The name a caller plays under.  See names.h. */
#include "names.h"
#include "OpenDoor.h"
#include "term.h"
#include "pad.h"
#include "ui.h"
#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define NM_MKDIR(p) _mkdir(p)
#define NM_RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define NM_MKDIR(p) mkdir((p), 0755)
#define NM_RMDIR(p) rmdir(p)
#endif

#define NAMES_PATH "data/names.dat"
#define NAMES_LOCK "data/names.lock"
#define NAME_MAX_LEN 40

static void nap(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

/* a directory as a lock: mkdir is atomic everywhere; a stale one (crash)
 * is cleared after a minute */
static int lock_names(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        struct stat st;
        if (NM_MKDIR(NAMES_LOCK) == 0) return 1;
        if (stat(NAMES_LOCK, &st) == 0 && time(NULL) - st.st_mtime > 60) NM_RMDIR(NAMES_LOCK);
        nap(50);
    }
    return 0;
}
static void unlock_names(void) { NM_RMDIR(NAMES_LOCK); }

static int ieq(const char *a, const char *b)
{
    while (*a && *b) {
        int x = (unsigned char)*a++, y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* trims spaces and drops characters the data files use as separators */
static void tidy(const char *in, char *out, size_t n)
{
    size_t j = 0;
    while (*in == ' ') in++;
    for (; *in && j + 1 < n && j < NAME_MAX_LEN; in++) {
        unsigned char c = (unsigned char)*in;
        if (c < 32 || c == 127 || c == '\t' || c == '|' || c == '=') continue;
        out[j++] = (char)c;
    }
    while (j > 0 && out[j - 1] == ' ') j--;
    out[j] = 0;
}

/* the list, for reading; bad: it is there and can't be read, and then nobody is
 * asked again or given a name that may be somebody's */
static int s_bad_list;
static FILE *open_names(int *bad)
{
    int i;
    FILE *f;
    for (i = 0; !(f = fopen(NAMES_PATH, "r")) && errno != ENOENT && i < 20; i++) nap(50);
    *bad = !f && errno != ENOENT;
    if (*bad) s_bad_list = 1;
    return f;
}
static void list_busy(void)
{
    od_printf("\r\n\r\n  The list of players can't be opened right now. Please try again in a moment.\r\n");
    nap(1500);
    od_exit(0, FALSE);
}

/* -1: the list can't be read.  Looks up real -> shown; *taken_by_other set if any other caller shows `cand` */
static int lookup(const char *real, char *shown, size_t n, const char *cand, int *taken_by_other)
{
    int found = 0, bad;
    FILE *f = open_names(&bad);
    char line[200];
    if (taken_by_other) *taken_by_other = bad;
    if (!f) return bad ? -1 : 0;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, '\t');
        line[strcspn(line, "\r\n")] = 0;
        if (!tab) continue;
        *tab = 0;
        if (!strcmp(line, real)) { if (shown) snprintf(shown, n, "%s", tab + 1); found = 1; }
        else if (cand && taken_by_other && ieq(tab + 1, cand)) *taken_by_other = 1;
    }
    if (ferror(f)) { found = -1; if (taken_by_other) *taken_by_other = 1; }
    fclose(f);
    return found;
}

static void remember(const char *real, const char *shown)
{
    FILE *f = fopen(NAMES_PATH, "a");
    if (!f) return;
#ifndef _WIN32
    apr_share(fileno(f), NAMES_PATH, fseek(f, 0, SEEK_END) == 0 && ftell(f) == 0);
#endif
    fprintf(f, "%s\t%s\n", real, shown);
    fclose(f);
}

/* free for this caller: nobody else shows it, and no records sit under it
 * (records under the caller's own real name are theirs) */
static int name_free(const NamesHooks *h, const char *real, const char *cand)
{
    int other;
    lookup(real, NULL, 0, cand, &other);
    if (other) return 0;
    if (ieq(cand, real)) return 1;
    return !(h->in_use && h->in_use(cand));
}

/* asked on this game's own screen: a click or A/R */
static int ask(const NamesHooks *h, const char *alias, const char *real)
{
    char t[100];
    for (;;) {
        int k;
        scr_clear(ATTR(GRAY, BLACK));
        ui_header("Welcome", NULL, YELLOW);
        ui_buttons_reset();
        snprintf(t, sizeof t, "Welcome to %s!", h->game);
        scr_center(5, t, ATTR(YELLOW, BLACK));
        scr_center(7, "Which name would you like to play under?", ATTR(WHITE, BLACK));
        snprintf(t, sizeof t, " [A] %-32.32s (your alias)     ", alias);
        scr_put(18, 10, t, ATTR(WHITE, BLUE));
        ui_button(18, 10, (int)strlen(t), 'A');
        snprintf(t, sizeof t, " [R] %-32.32s (your real name) ", real);
        scr_put(18, 12, t, ATTR(WHITE, BLUE));
        ui_button(18, 12, (int)strlen(t), 'R');
        scr_center(15, "It's shown on the scores, in the lobby, and to other players.", ATTR(GRAY, BLACK));
        scr_center(16, "You'll only be asked once; your sysop can change it later.", ATTR(DGRAY, BLACK));
        ui_footer(pad_present() ? "~A alias   ~X real name" : "~A alias   ~R real name");
        scr_flush();
        {
            static const PadKey KEYS[] = { { PAD_A, 'A' }, { PAD_X, 'R' }, { 0, 0 } };
            int was = pad_mode(PAD_PLAY);
            pad_play_keys(KEYS);
            k = ui_wait(-1);
            pad_mode(was);
        }
        if (k == KEY_MOUSE) k = ui_button_at(g_mouse.x, g_mouse.y);
        if (k == KEY_HANGUP) return 0;
        if (k == 'a' || k == 'A') return 1;
        if (k == 'r' || k == 'R') return 0;
    }
}

void names_choose(const NamesHooks *h, char *out, size_t outsize)
{
    char real[64], alias[64], shown[64];
    int locked, i;
    tidy(od_control.user_name, real, sizeof real);
    tidy(od_control.user_handle, alias, sizeof alias);
    if (!real[0]) snprintf(real, sizeof real, "%s", alias[0] ? alias : "Player");

    (void)apr_directory("data");
    shown[0] = 0;
    i = lookup(real, shown, sizeof shown, NULL, NULL);
    if (i < 0) { list_busy(); return; }
    if (i && shown[0]) {                                 /* asked before */
        snprintf(out, outsize, "%s", shown);
        return;
    }

    {
        int alias_ok = alias[0] && !ieq(alias, real) && name_free(h, real, alias);
        int real_ok = name_free(h, real, real);
        int use_alias;
        if (alias_ok && real_ok) use_alias = ask(h, alias, real);
        else if (alias_ok) use_alias = 1;                     /* the real name is someone's alias here */
        else use_alias = 0;
        if (use_alias) snprintf(shown, sizeof shown, "%s", alias);
        else if (real_ok) snprintf(shown, sizeof shown, "%s", real);
        else snprintf(shown, sizeof shown, "%.40s-%u", real, (unsigned)od_control.user_num);   /* both taken */
    }

    /* record it, then move any old records over; under a lock so two nodes
     * can't hand out the same name at once */
    locked = lock_names();
    {
        char again[64];
        again[0] = 0;
        i = lookup(real, again, sizeof again, NULL, NULL);
        if (i < 0 || s_bad_list) { if (locked) unlock_names(); list_busy(); return; }
        if (i && again[0]) snprintf(shown, sizeof shown, "%s", again);
        else {
            remember(real, shown);
            if (strcmp(shown, real) && h->in_use && h->in_use(real) && h->migrate) h->migrate(real, shown);
        }
    }
    if (locked) unlock_names();
    snprintf(out, outsize, "%s", shown);
}
