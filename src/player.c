/* ANetPRISM -- player records.  See player.h.
 *
 * A record is a small text file of key=value lines, data/players/<file>.ply,
 * where <file> is the name made filename-safe plus a hash (so "Bob!" and
 * "Bob?" never share one).  Writes go to a temp file and are renamed over. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "player.h"
#include "sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#define MKDIR(p) mkdir((p), 0755)
#define RMDIR(p) rmdir(p)
#endif

#define PDIR "data/players"
#define INDEX "data/scores.tsv"
#define INDEX_LOCK "data/scores.lock"

static void nap(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t; t.tv_sec = 0; t.tv_nsec = (long)ms * 1000000L; nanosleep(&t, NULL);
#endif
}

static void file_for(const char *name, char *out, size_t n, const char *ext)
{
    char base[24], h[65], low[64];
    size_t i, j = 0;
    for (i = 0; name[i] && i < sizeof low - 1; i++) low[i] = (char)((name[i] >= 'A' && name[i] <= 'Z') ? name[i] + 32 : name[i]);
    low[i] = 0;
    for (i = 0; low[i] && j < 16; i++) {
        char c = low[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) base[j++] = c;
        else if (j && base[j - 1] != '_') base[j++] = '_';
    }
    base[j] = 0;
    sha_hex(low, strlen(low), h);               /* case-insensitive: "bob" and "Bob" are one player */
    snprintf(out, n, PDIR "/%s-%.8s.%s", base[0] ? base : "p", h, ext);
}

static void ensure_dirs(void) { MKDIR("data"); MKDIR(PDIR); (void)hmac_hex; }

static int write_atomic(const char *path, const char *text)
{
    char tmp[300];
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) return 0;
    if (fputs(text, f) < 0 || fflush(f)) { fclose(f); remove(tmp); return 0; }
    if (fclose(f)) { remove(tmp); return 0; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { remove(tmp); return 0; }
#else
    if (rename(tmp, path)) { remove(tmp); return 0; }
#endif
    return 1;
}

long today_utc(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    if (!tm) return 20260101L;
    return (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday;
}

void today_text(char *out, int n)
{
    static const char *D[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char *M[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    if (!tm) { snprintf(out, (size_t)n, "today"); return; }
    snprintf(out, (size_t)n, "%s %s %d", D[tm->tm_wday], M[tm->tm_mon], tm->tm_mday);
}

void player_new(Player *p, const char *name)
{
    memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", name);
    p->pref_mouse = p->pref_sound = p->pref_music = p->pref_ticker = 1;
    p->first_seen = p->last_seen = (long)time(NULL);
}

int player_exists(const char *name)
{
    char path[200];
    struct stat st;
    file_for(name, path, sizeof path, "ply");
    return stat(path, &st) == 0;
}

/* key=value; unknown keys are ignored, missing ones keep player_new's values */
int player_load(Player *p, const char *name)
{
    char path[200], line[200];
    FILE *f;
    player_new(p, name);
    file_for(name, path, sizeof path, "ply");
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '='), *v;
        long n;
        if (!eq) continue;
        *eq = 0;
        v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
        n = atol(v);
#define L(k, field) else if (!strcmp(line, k)) p->field = n
#define I(k, field) else if (!strcmp(line, k)) p->field = (int)n
        if (!strcmp(line, "name")) snprintf(p->name, sizeof p->name, "%s", v);
        I("stage", stage); I("tier", tier); L("career", career); L("shards", shards);
        I("up_vitality", up[UP_VITALITY]); I("up_edge", up[UP_EDGE]); I("up_ward", up[UP_WARD]); I("up_well", up[UP_WELL]);
        L("wins", wins); L("losses", losses); L("battles", battles);
        L("gauntlet_best", gauntlet_best); I("gauntlet_wave", gauntlet_wave);
        L("daily_date", daily_date); L("daily_score", daily_score); L("daily_best", daily_best); I("daily_done", daily_done);
        I("pref_mouse", pref_mouse); I("pref_sound", pref_sound); I("pref_music", pref_music); I("pref_ticker", pref_ticker);
        L("first_seen", first_seen); L("last_seen", last_seen);
#undef L
#undef I
    }
    fclose(f);
    /* clamp anything a hand edit could break */
    if (p->stage < 0) p->stage = 0;
    if (p->stage > NSTAGES) p->stage = NSTAGES;
    if (p->tier < 0) p->tier = 0;
    {
        int i;
        for (i = 0; i < NUPGRADES; i++) { if (p->up[i] < 0) p->up[i] = 0; if (p->up[i] > UPGRADES[i].max) p->up[i] = UPGRADES[i].max; }
    }
    if (p->shards < 0) p->shards = 0;
    return 1;
}

static int lock_index(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        struct stat st;
        if (MKDIR(INDEX_LOCK) == 0) return 1;
        if (stat(INDEX_LOCK, &st) == 0 && time(NULL) - st.st_mtime > 60) RMDIR(INDEX_LOCK);
        nap(30);
    }
    return 0;
}

/* rewrites the index with this player's row replaced (or removed, when p is NULL) */
static void index_update(const char *drop, const Player *p)
{
    FILE *f;
    char line[300], *text;
    size_t cap = 1 << 16, used = 0;
    int locked = lock_index();
    text = malloc(cap);
    if (!text) { if (locked) RMDIR(INDEX_LOCK); return; }
    text[0] = 0;
    f = fopen(INDEX, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            char nm[64];
            size_t l = strlen(line);
            snprintf(nm, sizeof nm, "%.*s", (int)strcspn(line, "\t"), line);
            if (!strcmp(nm, drop) || (p && !strcmp(nm, p->name))) continue;
            if (!l || line[l - 1] != '\n') continue;
            if (used + l + 1 >= cap) {
                char *bigger = realloc(text, cap * 2);
                if (!bigger) break;
                text = bigger; cap *= 2;
            }
            memcpy(text + used, line, l + 1);
            used += l;
        }
        fclose(f);
    }
    if (p) {
        int n = snprintf(line, sizeof line, "%s\t%ld\t%ld\t%ld\t%d\t%d\t%ld\n", p->name, p->career, p->daily_score,
                         p->gauntlet_best, p->stage, p->tier, p->daily_date);
        if (n > 0 && used + (size_t)n + 1 < cap) { memcpy(text + used, line, (size_t)n + 1); used += (size_t)n; }
    }
    write_atomic(INDEX, text);
    free(text);
    if (locked) RMDIR(INDEX_LOCK);
}

int player_save(const Player *p)
{
    char path[200], text[2048];
    int ok;
    ensure_dirs();
    file_for(p->name, path, sizeof path, "ply");
    snprintf(text, sizeof text,
             "name=%s\nstage=%d\ntier=%d\ncareer=%ld\nshards=%ld\n"
             "up_vitality=%d\nup_edge=%d\nup_ward=%d\nup_well=%d\n"
             "wins=%ld\nlosses=%ld\nbattles=%ld\ngauntlet_best=%ld\ngauntlet_wave=%d\n"
             "daily_date=%ld\ndaily_score=%ld\ndaily_best=%ld\ndaily_done=%d\n"
             "pref_mouse=%d\npref_sound=%d\npref_music=%d\npref_ticker=%d\n"
             "first_seen=%ld\nlast_seen=%ld\n",
             p->name, p->stage, p->tier, p->career, p->shards,
             p->up[UP_VITALITY], p->up[UP_EDGE], p->up[UP_WARD], p->up[UP_WELL],
             p->wins, p->losses, p->battles, p->gauntlet_best, p->gauntlet_wave,
             p->daily_date, p->daily_score, p->daily_best, p->daily_done,
             p->pref_mouse, p->pref_sound, p->pref_music, p->pref_ticker,
             p->first_seen, (long)time(NULL));
    ok = write_atomic(path, text);
    if (ok) index_update("", p);
    return ok;
}

void player_rename(const char *from, const char *to)
{
    Player p;
    char a[200], b[200];
    if (!player_load(&p, from)) return;
    snprintf(p.name, sizeof p.name, "%s", to);
    file_for(from, a, sizeof a, "ply");
    file_for(to, b, sizeof b, "ply");
    if (player_save(&p)) {
        if (strcmp(a, b)) remove(a);
        index_update(from, &p);
    }
}

/* ------------------------------------------------------------------ */
static char g_lock[200], g_lock_pid[220];

/* the lock directory holds a "pid" file naming the process that owns it */
static int owner_alive(const char *pidfile)
{
    FILE *f = fopen(pidfile, "r");
    long pid = 0;
    if (!f) return 1;                    /* still being written, or an old lock: trust it (the age check covers it) */
    if (fscanf(f, "%ld", &pid) != 1) pid = 0;
    fclose(f);
    if (pid <= 0) return 1;
#ifdef _WIN32
    {
        HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
        int alive;
        if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
        alive = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
        CloseHandle(h);
        return alive;
    }
#else
    return kill((pid_t)pid, 0) == 0 || errno == EPERM;
#endif
}

static void drop_lock(const char *dir, const char *pidfile)
{
    remove(pidfile);
    RMDIR(dir);
}

int player_lock(const char *name)
{
    struct stat st;
    FILE *f;
    ensure_dirs();
    file_for(name, g_lock, sizeof g_lock, "lock");
    snprintf(g_lock_pid, sizeof g_lock_pid, "%s/pid", g_lock);
    if (MKDIR(g_lock) != 0) {
        /* left behind by a session that died: its process is gone, or it's very old */
        if (stat(g_lock, &st) == 0 && (!owner_alive(g_lock_pid) || time(NULL) - st.st_mtime > 6 * 3600)) {
            drop_lock(g_lock, g_lock_pid);
            if (MKDIR(g_lock) != 0) { g_lock[0] = 0; return 0; }
        } else { g_lock[0] = 0; return 0; }
    }
    f = fopen(g_lock_pid, "w");
    if (f) {
#ifdef _WIN32
        fprintf(f, "%ld\n", (long)GetCurrentProcessId());
#else
        fprintf(f, "%ld\n", (long)getpid());
#endif
        fclose(f);
    }
    return 1;
}

/* async-signal-safe: remove() and rmdir() only */
void player_unlock(void)
{
    if (g_lock[0]) drop_lock(g_lock, g_lock_pid);
    g_lock[0] = 0;
}

/* ------------------------------------------------------------------ */
static int g_by;
static long key_of(const ScoreRow *r) { return g_by == 0 ? r->career : g_by == 1 ? r->daily : r->gauntlet; }
static int cmp_rows(const void *a, const void *b)
{
    long x = key_of(a), y = key_of(b);
    return x < y ? 1 : x > y ? -1 : strcmp(((const ScoreRow *)a)->name, ((const ScoreRow *)b)->name);
}

int scores_load(ScoreRow *rows, int max, int by)
{
    FILE *f = fopen(INDEX, "r");
    char line[300];
    int n = 0;
    long today = today_utc();
    if (!f) return 0;
    while (n < max && fgets(line, sizeof line, f)) {
        char *fld[8], *p = line;
        int k = 0;
        line[strcspn(line, "\r\n")] = 0;
        fld[k++] = p;
        for (; *p && k < 8; p++) if (*p == '\t') { *p = 0; fld[k++] = p + 1; }
        if (k < 7) continue;
        snprintf(rows[n].name, sizeof rows[n].name, "%s", fld[0]);
        rows[n].career = atol(fld[1]);
        rows[n].daily_date = atol(fld[6]);
        rows[n].daily = rows[n].daily_date == today ? atol(fld[2]) : 0;
        rows[n].gauntlet = atol(fld[3]);
        rows[n].stage = atoi(fld[4]);
        rows[n].tier = atoi(fld[5]);
        if (by == 1 && rows[n].daily <= 0) continue;
        if (by == 2 && rows[n].gauntlet <= 0) continue;
        n++;
    }
    fclose(f);
    g_by = by;
    qsort(rows, (size_t)n, sizeof rows[0], cmp_rows);
    return n;
}
