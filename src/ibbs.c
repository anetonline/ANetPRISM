/* ANetPRISM -- InterBBS score sharing (and the hub plumbing chat.c shares).  See ibbs.h.
 *
 * Wire format (identical to the hub's Python worker and PUMPKO's native one):
 *   outbox line   game \t yyyymmdd \t player \t score \t story|daily|gauntlet \t tag \n
 *   event_id      sha256(bbs \0 decimal byte offset of the line \0 line incl. \n)
 *   POST /v1/score  {"game","bbs","player","mode","score","timestamp","event_id"}
 *                   X-A-Net-Signature: hmac-sha256(secret, body) in hex
 *   GET  /v1/leaderboard?game=..&mode=..  -> data/interbbs-<mode>.tsv
 *   POST /v1/enroll/auto {"bbs","game"}   -> {"secret": ...}
 * A byte-offset checkpoint (data/interbbs-sync.cursor) advances only after the
 * hub acknowledges a line; the event id makes any retry idempotent. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stddef.h>
#include "ibbs.h"
#include "storage.h"
#ifndef _WIN32
#include "exepath.h"
#endif
#include "sha256.h"
#include "game.h"
#define APR_WIDE2(s) L##s
#define APR_WIDE(s) APR_WIDE2(s)
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0700)
#define RMDIR(p) rmdir(p)
#endif

#ifdef _WIN32
#include <io.h>
#define seek64 _fseeki64
#define tell64 _ftelli64
#else
#define seek64 fseeko
#define tell64 ftello
#endif
#define CURSOR_FILE "data/interbbs-sync.cursor"
#define LOCK_DIR    "data/interbbs-sync.lock"


static int write_atomic(const char *path, const char *text, int private_file);
static int g_quiet = 0;
void ibbs_quiet(void) { g_quiet = 1; }
static char g_log[2048];                 /* what this run said, for data/interbbs-sync.log */
static void say(const char *fmt, const char *a)
{
    size_t n = strlen(g_log);
    if (n < sizeof g_log - 1) snprintf(g_log + n, sizeof g_log - n, fmt, a ? a : "");
    if (!g_quiet) { printf(fmt, a ? a : ""); fflush(stdout); }
}

/* Background syncs print nowhere, so the last result is kept in a file
 * the sysop can read (PUMPKO keeps hub/sync-windows-error.log the same way). */
static int write_log(int rc)
{
    char text[2200];
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    snprintf(text, sizeof text, "%04d-%02d-%02d %02d:%02d:%02d UTC  %s\n%s",
             tm ? tm->tm_year + 1900 : 0, tm ? tm->tm_mon + 1 : 0, tm ? tm->tm_mday : 0,
             tm ? tm->tm_hour : 0, tm ? tm->tm_min : 0, tm ? tm->tm_sec : 0, rc ? "FAILED" : "ok", g_log);
    return write_atomic("data/interbbs-sync.log", text, 0);
}

/* ------------------------------------------------------------------ */
/*  Tiny JSON helpers (flat objects only: all the hub ever sends)      */
/* ------------------------------------------------------------------ */
/* copy a string value, \uXXXX outside ASCII becomes '?' */
int ibbs_json_str(const char *s, const char *key, char *out, size_t cap)
{
    char pat[80];
    const char *p;
    size_t n = 0;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    for (p = s; (p = strstr(p, pat)) != NULL; p += strlen(pat)) {
        const char *q = p + strlen(pat);
        while (isspace((unsigned char)*q)) q++;
        if (*q != ':') continue;
        q++;
        while (isspace((unsigned char)*q)) q++;
        if (*q != '"') return 0;
        for (q++; *q && *q != '"'; q++) {
            char c = *q;
            if (c == '\\') {
                q++;
                switch (*q) {
                    case 'n': case 'r': case 't': c = ' '; break;
                    case 'u': {
                        int i; unsigned v = 0;
                        if(strlen(q)<5) return 0;
                        for (i = 1; i <= 4; i++) { if (!isxdigit((unsigned char)q[i])) return 0; v = v * 16 + (unsigned)(isdigit((unsigned char)q[i]) ? q[i] - '0' : (tolower((unsigned char)q[i]) - 'a' + 10)); }
                        q += 4;
                        c = (v >= 32 && v < 127) ? (char)v : '?';
                        break;
                    }
                    case 0: return 0;
                    default: c = *q;
                }
            } else if ((unsigned char)c >= 0x80) c = '?';          /* UTF-8 bytes: keep the screen CP437-clean */
            else if ((unsigned char)c < 32) c = ' ';
            if (n + 1 >= cap) return 0;
            out[n++] = c;
        }
        if (*q != '"') return 0;
        out[n] = 0;
        return 1;
    }
    return 0;
}

int ibbs_json_num(const char *s, const char *key, long long *v)
{
    char pat[80];
    const char *p;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    for (p = s; (p = strstr(p, pat)) != NULL; p += strlen(pat)) {
        const char *q = p + strlen(pat);
        char *end;
        while (isspace((unsigned char)*q)) q++;
        if (*q != ':') continue;
        q++;
        while (isspace((unsigned char)*q)) q++;
        if (*q == 't') { *v = 1; return !strncmp(q, "true", 4); }
        errno=0; *v = strtoll(q, &end, 10);
        if(errno || end==q) return 0;
        while(isspace((unsigned char)*end)) end++;
        return *end==',' || *end=='}' || *end==']' || !*end;
    }
    return 0;
}

int ibbs_json_escape(const char *src, char *dst, size_t cap)
{
    size_t n = 0;
    for (; *src; src++) {
        unsigned char c = (unsigned char)*src;
        if (c < 32 || c == 127) return 0;
        if (c == '"' || c == '\\') { if (n + 2 >= cap) return 0; dst[n++] = '\\'; }
        if (n + 1 >= cap) return 0;
        dst[n++] = (char)c;
    }
    dst[n] = 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Files                                                              */
/* ------------------------------------------------------------------ */
static char *slurp(const char *path, long max)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *s;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 0 || n > max) { fclose(f); return NULL; }
    rewind(f);
    s = malloc((size_t)n + 1);
    if (!s || fread(s, 1, (size_t)n, f) != (size_t)n) { free(s); fclose(f); return NULL; }
    s[n] = 0;
    if(fclose(f) || memchr(s,0,(size_t)n)) {free(s); return NULL;}
    return s;
}

static int write_atomic(const char *path, const char *text, int private_file)
{ return private_file ? apr_atomic_private(path,text) : apr_atomic(path,text); }

int ibbs_load_cfg(IbbsCfg *c)
{
    char *s = slurp(IBBS_CONFIG, 65536);
    int ok;
    memset(c, 0, sizeof *c);
    if (!s) return 0;
    ok = ibbs_json_str(s, "url", c->url, sizeof c->url) && ibbs_json_str(s, "bbs", c->bbs, sizeof c->bbs)
      && ibbs_json_str(s, "secret", c->secret, sizeof c->secret);
    /* The game is always this door's own: a sync.json copied from another
     * door (with its "game") must not send ANetPRISM scores under that name. */
    snprintf(c->game, sizeof c->game, "%s", IBBS_GAME);
    if (!ibbs_json_str(s, "chat_url", c->chat_url, sizeof c->chat_url)) c->chat_url[0] = 0;
    free(s);
    while (ok && strlen(c->url) && c->url[strlen(c->url) - 1] == '/') c->url[strlen(c->url) - 1] = 0;
    return ok;
}

static int save_cfg(const IbbsCfg *c)
{
    char b[65 * 2], u[256 * 2], g[49 * 2], s[160 * 2], text[1400];
    if (!ibbs_json_escape(c->bbs, b, sizeof b) || !ibbs_json_escape(c->url, u, sizeof u) ||
        !ibbs_json_escape(c->game, g, sizeof g) || !ibbs_json_escape(c->secret, s, sizeof s)) return 0;
    snprintf(text, sizeof text, "{\n  \"url\": \"%s\",\n  \"game\": \"%s\",\n  \"bbs\": \"%s\",\n  \"secret\": \"%s\"\n}\n", u, g, b, s);
    if(!apr_directory("hub")) return 0;
    return write_atomic(IBBS_CONFIG, text, 1);
}

/* plain http only to this machine, for testing a hub locally */
static int url_ok(const char *url)
{
    if (!strncmp(url, "https://", 8)) return 1;
    return !strncmp(url, "http://127.0.0.1:", 17) || !strncmp(url, "http://localhost:", 17);
}

/* ------------------------------------------------------------------ */
/*  HTTP                                                               */
/* ------------------------------------------------------------------ */
/* Returns a malloc'd body (or NULL on a transport failure) and the status. */
#ifdef _WIN32
char *ibbs_http(const char *url, const char *body, const char *sig, long *status)
{
    URL_COMPONENTSW u;
    wchar_t wide[1024], host[256], path[768], extra[512], full[1300], hdr[256] = L"Content-Type: application/json\r\n";
    HINTERNET ses = 0, con = 0, req = 0;
    DWORD avail, got, total = 0, st = 0, sz = sizeof st, cap = 65536;
    char *out = NULL;
    *status = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wide, 1024)) return NULL;
    memset(&u, 0, sizeof u);
    u.dwStructSize = sizeof u;
    u.lpszHostName = host; u.dwHostNameLength = 255;
    u.lpszUrlPath = path; u.dwUrlPathLength = 767;
    u.lpszExtraInfo = extra; u.dwExtraInfoLength = 511;
    if (!WinHttpCrackUrl(wide, 0, 0, &u)) return NULL;
    host[u.dwHostNameLength] = 0; path[u.dwUrlPathLength] = 0; extra[u.dwExtraInfoLength] = 0;
    wcscpy(full, path); wcscat(full, extra);
    ses = WinHttpOpen(L"ANetPRISM/" APR_WIDE(APR_VERSION), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) goto done;
    {   /* Windows 7 SP1 doesn't turn TLS 1.2 on by default */
        DWORD prot = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &prot, sizeof prot);
    }
    WinHttpSetTimeouts(ses, 5000, 5000, 10000, 10000);
    con = WinHttpConnect(ses, host, u.nPort, 0);
    if (!con) goto done;
    req = WinHttpOpenRequest(con, body ? L"POST" : L"GET", full, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                             u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!req) goto done;
    if (sig && strlen(sig) == 64) {
        wchar_t ws[70];
        MultiByteToWideChar(CP_ACP, 0, sig, -1, ws, 70);
        wcscat(hdr, L"X-A-Net-Signature: "); wcscat(hdr, ws); wcscat(hdr, L"\r\n");
    }
    if (!WinHttpSendRequest(req, hdr, (DWORD)wcslen(hdr), (LPVOID)body, body ? (DWORD)strlen(body) : 0, body ? (DWORD)strlen(body) : 0, 0)) goto done;
    if (!WinHttpReceiveResponse(req, NULL)) goto done;
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &st, &sz, NULL)) goto done;
    out = malloc(cap);
    if (!out) goto done;
    for (;;) {
        if (!WinHttpQueryDataAvailable(req, &avail)) { free(out); out = NULL; goto done; }
        if (!avail) break;
        if (avail >= cap - total) { free(out); out = NULL; goto done; }
        got = 0;
        if (!WinHttpReadData(req, out + total, avail, &got) || !got) { free(out); out = NULL; goto done; }
        total += got;
    }
    out[total] = 0;
    *status = (long)st;
done:
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    return out;
}
#else
/* curl does TLS with the system's trust store.  No shell, no secret in argv
 * (only the signature, which is useless without the body). */
char *ibbs_http(const char *url, const char *body, const char *sig, long *status)
{
    char in[] = "/tmp/anetprism-body-XXXXXX", out[] = "/tmp/anetprism-reply-XXXXXX", code[] = "/tmp/anetprism-code-XXXXXX";
    char data[64], hdr[128];
    int fd, st=0;
    pid_t waited;
    pid_t pid;
    char *reply = NULL, *c;
    *status = 0;
    if ((fd = mkstemp(out)) < 0) return NULL;
    close(fd);
    if ((fd = mkstemp(code)) < 0) { unlink(out); return NULL; }
    close(fd);
    if (body) {
        FILE *f;
        if ((fd = mkstemp(in)) < 0) { unlink(out); unlink(code); return NULL; }
        f = apr_fault("http_fdopen") ? NULL : fdopen(fd, "wb");
        if (!f) {close(fd); unlink(in); unlink(out); unlink(code); return NULL;}
        { int ok=!apr_fault("http_write") && fwrite(body,1,strlen(body),f)==strlen(body); if(fclose(f)) ok=0;
          if(!ok) {unlink(in); unlink(out); unlink(code); return NULL;} }
        snprintf(data, sizeof data, "@%s", in);
    }
    snprintf(hdr, sizeof hdr, "X-A-Net-Signature: %s", sig ? sig : "");
    pid = fork();
    if (pid < 0) { if (body) unlink(in); unlink(out); unlink(code); return NULL; }
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR), cf = open(code, O_WRONLY | O_TRUNC);
        if (nul >= 0) { dup2(nul, 0); if (g_quiet) dup2(nul, 2); }
        if (cf >= 0) dup2(cf, 1);
        { int fd; for (fd = 3; fd < 1024; fd++) close(fd); }   /* the caller's socket included */
        if (body)
            execlp("curl", "curl", "-q", "--silent", "--show-error", "--max-time", "20", "--proto", "=http,https",
                   "--output", out, "--write-out", "%{http_code}", "--header", "Content-Type: application/json",
                   "--header", hdr, "--data-binary", data, url, (char *)NULL);
        else
            execlp("curl", "curl", "-q", "--silent", "--show-error", "--max-time", "20", "--proto", "=http,https",
                   "--output", out, "--write-out", "%{http_code}", url, (char *)NULL);
        _exit(127);
    }
    do { waited=waitpid(pid,&st,0); } while(waited<0 && errno==EINTR);
    if(apr_fault("http_wait")) waited=-1; /* child already reaped; exercise error result */
    if (body) unlink(in);
    c = slurp(code, 64);
    unlink(code);
    if (c) { *status = atol(c); free(c); }
    if (waited==pid && WIFEXITED(st) && WEXITSTATUS(st) == 0 && *status > 0) reply = slurp(out, 1 << 20);
    else if (waited==pid && WIFEXITED(st) && WEXITSTATUS(st) == 127) say("curl is not installed%s\n", "");
    unlink(out);
    return reply;
}
#endif

/* ------------------------------------------------------------------ */
/*  Door side                                                          */
/* ------------------------------------------------------------------ */
int ibbs_enabled(void)
{
    struct stat st;
    return stat(IBBS_CONFIG, &st) == 0;
}

int ibbs_queue(const char *player,long score,const char *board) { return ibbs_queue_date(player,score,board,0); }
int ibbs_queue_date(const char *player, long score, const char *board,long date)
{
    char name[33], line[200];
    size_t i, n = 0;
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    static unsigned long seq = 0;
    FILE *f; AprLock queue_lock=APR_LOCK_INIT; int ok;
    if (!ibbs_enabled() || score <= 0) return 0;
    if(strcmp(board,"story") && strcmp(board,"daily") && strcmp(board,"gauntlet")) return 0;
    if (score > 100000000L) score = 100000000L;
    /* the hub wants 1-32 printable characters; like PUMPKO, anything else
     * (tabs, CP437 high bytes) becomes '_' so it can't wedge the queue */
    for (i = 0; player[i] && n < 32; i++) {
        unsigned char c = (unsigned char)player[i];
        name[n++] = (c < 32 || c >= 127 || c == '\t') ? '_' : (char)c;
    }
    while (n && name[n - 1] == ' ') n--;
    name[n] = 0;
    if (!n) return 0;
    /* PUMPKO's outbox shape: game, UTC yyyymmdd, player, score, board, unique tag */
    snprintf(line, sizeof line, "%s\t%04d%02d%02d\t%s\t%ld\t%s\t%ld-%lu-anetprism\n", IBBS_GAME,
             tm ? tm->tm_year + 1900 : 2026, tm ? tm->tm_mon + 1 : 1, tm ? tm->tm_mday : 1, name, score, board,
             (long)t, ++seq);
    if(!apr_lock(&queue_lock,IBBS_OUTBOX ".guard",3000)) {say("Could not lock %s\n",IBBS_OUTBOX); return 0;}
    f = fopen(IBBS_OUTBOX, "a+b");                 /* one short write: appends from several nodes don't interleave */
    if (!f) {apr_unlock(&queue_lock); say("Could not open %s\n",IBBS_OUTBOX); return 0;}
    {
        long long start;
        if(seek64(f,0,SEEK_END) || (start=tell64(f))<0) {fclose(f); apr_unlock(&queue_lock); return 0;}
#ifndef _WIN32
        apr_share(fileno(f),IBBS_OUTBOX,start==0);
#endif
        if(start && (seek64(f,start-1,SEEK_SET) || fgetc(f)!='\n')) {fclose(f); apr_unlock(&queue_lock); return 0;}
        if(seek64(f,0,SEEK_END)) {fclose(f); apr_unlock(&queue_lock); return 0;}
        if(date) { /* local puzzle date only; the hub wire format is unchanged */
            char dt[9]; snprintf(dt,sizeof dt,"%08ld",date); memcpy(line+strlen(IBBS_GAME)+1,dt,8);
        }
        ok=fwrite(line,1,(apr_fault("append") || apr_fault("append_rollback")) ? 3 : strlen(line),f)==strlen(line);
        if(fflush(f)) ok=0;
#ifdef _WIN32
        if(_commit(_fileno(f))) ok=0;
#else
        if(fsync(fileno(f))) ok=0;
#endif
        if(!ok) {
            int rollback;
            clearerr(f);
#ifdef _WIN32
            rollback=!apr_fault("append_rollback") && _chsize_s(_fileno(f),start)==0 && _commit(_fileno(f))==0;
#else
            rollback=!apr_fault("append_rollback") && ftruncate(fileno(f),(off_t)start)==0 && fsync(fileno(f))==0;
#endif
            if(!rollback) say("Outbox rollback failed; inspect %s before retrying.\n",IBBS_OUTBOX);
        }
    }
    if(fclose(f)) ok=0;
    if(ok) ok=apr_sync_dir(IBBS_OUTBOX);
    apr_unlock(&queue_lock);
    if(!ok) say("Could not persist %s\n",IBBS_OUTBOX);
    return ok;
}

int ibbs_board(const char *board, IbbsRow *rows, int max, long *age_s)
{
    char path[64], line[256];
    FILE *f;
    struct stat st;
    int n = 0;
    snprintf(path, sizeof path, "data/interbbs-%s.tsv", board);
    if (age_s) *age_s = -1;
    f = fopen(path, "r");
    if (!f) return 0;
    if (age_s && stat(path, &st) == 0) *age_s = (long)(time(NULL) - st.st_mtime);
    while (n < max && fgets(line, sizeof line, f)) {
        char *a, *b, *c, *p;
        if (line[0] == '#') continue;                   /* "#day" header of a per-day board */
        a = strtok(line, "\t"); b = strtok(NULL, "\t"); c = strtok(NULL, "\r\n");
        if (!a || !b || !c) continue;
        snprintf(rows[n].bbs, sizeof rows[n].bbs, "%s", a);
        snprintf(rows[n].player, sizeof rows[n].player, "%s", b);
        for (p = rows[n].bbs; *p; p++) if ((unsigned char)*p < 32 || (unsigned char)*p >= 127) *p = '?';
        for (p = rows[n].player; *p; p++) if ((unsigned char)*p < 32 || (unsigned char)*p >= 127) *p = '?';
        rows[n].score = atol(c);
        n++;
    }
    fclose(f);
    return n;
}

long ibbs_board_day(const char *board)
{
    char path[64], line[64];
    long day = 0;
    FILE *f;
    snprintf(path, sizeof path, "data/interbbs-%s.tsv", board);
    if (!(f = fopen(path, "r"))) return 0;
    if (fgets(line, sizeof line, f) && !strncmp(line, "#day\t", 5)) day = atol(line + 5);
    fclose(f);
    return day >= 19700101 && day <= 99991231 ? day : 0;
}

void ibbs_spawn_sync(void)
{
    if (!ibbs_enabled()) return;
#ifdef _WIN32
    {
        char exe[MAX_PATH], cmd[MAX_PATH + 32];
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        if (!GetModuleFileNameA(NULL, exe, sizeof exe)) return;
        snprintf(cmd, sizeof cmd, "\"%s\" --sync --quiet", exe);
        memset(&si, 0, sizeof si);
        si.cb = sizeof si;
        /* no handle inheritance: the caller's socket must not leak into it */
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
#else
    {
        char exe[1024];
        ssize_t n = apr_exe_path(exe, sizeof exe);
        pid_t pid;
        if (n <= 0) return;
        exe[n] = 0;
        pid = fork();
        if (pid < 0) return;
        if (pid == 0) {                               /* double fork: no zombie, no tie to the door */
            pid_t g;
            int fd, nul;
            setsid();
            g = fork();
            if (g != 0) _exit(0);
            nul = open("/dev/null", O_RDWR);
            for (fd = 0; fd < 3; fd++) dup2(nul, fd);
            for (fd = 3; fd < 1024; fd++) close(fd);   /* the caller's socket included */
            execl(exe, exe, "--sync", "--quiet", (char *)NULL);
            _exit(127);
        }
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) ;
    }
#endif
}

void ibbs_nudge(void)
{
    static time_t last = 0;
    time_t now = time(NULL);
    if (now - last < 60) return;
    last = now;
    ibbs_spawn_sync();
}

/* ------------------------------------------------------------------ */
/*  Sync                                                               */
/* ------------------------------------------------------------------ */
/* day: 0 for a board as it always was; yyyymmdd for that day's Daily
 * board, which is cached (with a "#day" first line) only when the hub
 * says it is that day's -- an older hub ignores &day= and sends the
 * all-time board, which must not be shown as today's. */
static int fetch_board_day(const IbbsCfg *c, const char *mode, long day)
{
    char url[400], *reply, *p, text[8192], gm[64], path[64], dtext[16] = "";
    long st;
    size_t used = 0;
    int ok = 0, kept = 0, skipped = 0;
    if (day) snprintf(dtext, sizeof dtext, "%08ld", day);
    snprintf(url, sizeof url, "%s/v1/leaderboard?game=%s&mode=%s%s%s", c->url, c->game, mode, day ? "&day=" : "", dtext);
    reply = ibbs_http(url, NULL, NULL, &st);
    if (!reply) return 0;
    snprintf(path, sizeof path, "data/interbbs-%s.tsv", day ? IBBS_DAILY_TODAY : mode);
    if (day) snprintf(text, sizeof text, "#day\t%s\n", dtext);
    else text[0] = 0;
    used = strlen(text);
    if (st == 404) { free(reply); return write_atomic(path, text, 0); }
    if (st != 200 || !ibbs_json_str(reply, "game", gm, sizeof gm) || strcmp(gm, c->game) ||
        !ibbs_json_str(reply, "mode", gm, sizeof gm) || strcmp(gm, mode) || !(p = strstr(reply, "\"scores\""))) { free(reply); return 0; }
    if (day) {
        long long echoed = 0;
        char ds[16];
        int same = (ibbs_json_str(reply, "day", ds, sizeof ds) && atol(ds) == day) ||
                   (ibbs_json_num(reply, "day", &echoed) && echoed == day);
        if (!same) {                                    /* no per-day boards on this hub */
            free(reply);
            if (remove(path) && errno != ENOENT) return 0;
            return 1;
        }
    }
    /* Walk the array value by value, honoring strings. A reply that is cut off or
     * isn't an array keeps the old cache; a row this version can't use (a missing
     * or odd field) is only left out, so it can't hide everyone else's scores. */
    p = strchr(p, '[');
    if (!p) { free(reply); return 0; }
    p++;
    for (;;) {
        char *o, *e, was, bbs[256], player[256], *q;
        int depth = 0, instr = 0, n;
        long long sc;
        while (isspace((unsigned char)*p) || *p == ',') p++;
        if (*p == ']') break;
        o = p;
        for (e = o; *e; e++) {
            if (instr) { if (*e == '\\' && e[1]) e++; else if (*e == '"') instr = 0; }
            else if (*e == '"') instr = 1;
            else if (*e == '{' || *e == '[') depth++;
            else if ((*e == '}' || *e == ']') && depth) depth--;
            else if (!depth && (*e == ',' || *e == ']' || *e == '}')) break;
        }
        if (!*e || *e == '}') { free(reply); return 0; }
        was = *e; *e = 0;
        if (*o == '{' && ibbs_json_str(o, "bbs", bbs, sizeof bbs) && ibbs_json_str(o, "player", player, sizeof player)
            && *bbs && *player && ibbs_json_num(o, "score", &sc) && sc >= 0) {
            for (q = bbs; *q; q++) if (*q == '\t') *q = ' ';
            for (q = player; *q; q++) if (*q == '\t') *q = ' ';
            n = snprintf(text + used, sizeof text - used, "%.32s\t%.32s\t%lld\n", bbs, player, sc);
            if (n > 0 && (size_t)n < sizeof text - used) { used += (size_t)n; kept++; }
            else text[used] = 0;                /* full: the board shows far fewer rows than this */
        } else skipped++;
        *e = was;
        p = e;
    }
    if (skipped) {
        char num[24];
        snprintf(num, sizeof num, "%d", skipped);
        say("Left out %s leaderboard row(s) that could not be read.\n", num);
        if (!kept) { free(reply); return 0; }   /* nothing usable: keep the old board */
    }
    ok = write_atomic(path, text, 0);
    free(reply);
    return ok;
}
static int fetch_board(const IbbsCfg *c, const char *mode) { return fetch_board_day(c, mode, 0); }

static long utc_today(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    return tm ? (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday : 0;
}

static AprLock sync_lock=APR_LOCK_INIT;
static int take_lock(void)
{
    struct stat st;
    if(!apr_lock(&sync_lock,LOCK_DIR ".guard",0)) return 0;
    /* Old workers have no verifiable PID. Do not reclaim an unknown owner. */
    if(stat(LOCK_DIR,&st)==0 || errno!=ENOENT) {apr_unlock(&sync_lock); return 0;}
    return 1;
}
static void event_id(const IbbsCfg *c, long long offset, const void *raw,size_t len,char eid[65])
{
    SHA h; unsigned char d[32]; char num[32];
    sha_init(&h); sha_add(&h,c->bbs,strlen(c->bbs)+1);
    snprintf(num,sizeof num,"%lld",offset); sha_add(&h,num,strlen(num)+1);
    sha_add(&h,raw,len); sha_end(&h,d); hex_digest(d,eid);
}
static int record_body(const IbbsCfg *c,const char *raw,size_t len,const char *eid,long long timestamp,char body[600])
{
    char copy[512],*f[6],*p,pe[80],eb[140]; int nf=1,n; long score,date;
    if(!len || len>=sizeof copy || raw[len-1]!='\n' || memchr(raw,0,len)) return 0;
    memcpy(copy,raw,len); copy[len]=0; copy[strcspn(copy,"\r\n")]=0; f[0]=copy;
    for(p=copy;*p;p++) if(*p=='\t') {if(nf==6) return 0; *p=0; f[nf++]=p+1;}
    if(nf!=6 || strcmp(f[0],c->game) || strlen(f[1])!=8 || strspn(f[1],"0123456789")!=8 ||
       !apr_number(f[1],&date) || date<19700101 || date>99991231 ||
       date%100<1 || date%100>31 || date/100%100<1 || date/100%100>12 ||
       !*f[2] || strlen(f[2])>32 || !*f[5] ||
       !apr_number(f[3],&score) || score<=0 || score>100000000L || strspn(f[3],"0123456789")!=strlen(f[3]) ||
       (strcmp(f[4],"story") && strcmp(f[4],"daily") && strcmp(f[4],"gauntlet"))) return 0;
    for(p=f[2];*p;p++) if((unsigned char)*p<32 || (unsigned char)*p>=127) return 0;
    if(!ibbs_json_escape(f[2],pe,sizeof pe) || !ibbs_json_escape(c->bbs,eb,sizeof eb)) return 0;
    n=snprintf(body,600,"{\"game\":\"%s\",\"bbs\":\"%s\",\"player\":\"%s\",\"mode\":\"%s\",\"score\":%ld,\"timestamp\":%lld,\"event_id\":\"%s\"}",c->game,eb,pe,f[4],score,timestamp,eid);
    return n>0 && n<600;
}
/* One sealed diagnostic manifest is the commit record. Raw bytes and requests
 * are never changed or removed by sync/replay. A crash before .meta is safe to
 * retry; a crash after it but before the cursor reuses the sealed rejection. */
static int quarantine(const IbbsCfg *c,const char *eid,long long offset,const char *raw,size_t len,
                      const char *body,long status,const char *reason,long long timestamp)
{
    char path[240],meta[512],digest[65],seal[65]; SHA h; unsigned char d[32]; int n;
    if(!apr_directory("data/interbbs-rejected")) return 0;
    n=snprintf(meta,sizeof meta,"offset=%lld\ntimestamp=%lld\nstatus=%ld\nreason=%s\n",offset,timestamp,status,reason);
    if(n<0 || n>=(int)sizeof meta) return 0;
    sha_init(&h); sha_add(&h,raw,len); sha_add(&h,body,strlen(body)); sha_add(&h,meta,(size_t)n); sha_end(&h,d); hex_digest(d,digest);
    hmac_hex(c->secret,digest,64,seal);
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.raw",eid);
    if(apr_fault("quarantine") || !apr_atomic_bytes(path,raw,len)) return 0;
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.json",eid);
    if(!apr_atomic(path,body)) return 0;
    snprintf(meta+n,sizeof meta-(size_t)n,"seal=%s\n",seal);
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.meta",eid);
    if(!apr_atomic(path,meta)) return 0;
    if(apr_fault("after_quarantine")) exit(91);
    return 1;
}
static int sealed_rejection(const IbbsCfg *c,const char *eid,const char *raw,size_t len)
{
    char path[240],*body=NULL,*meta=NULL,*tail,digest[65],sig[65]; SHA h; unsigned char d[32]; int ok=0;
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.json",eid); body=slurp(path,600);
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.meta",eid); meta=slurp(path,512);
    if(!body || !meta || !(tail=strstr(meta,"seal=")) || strlen(tail)!=70 || tail[69]!='\n') goto done;
    sha_init(&h); sha_add(&h,raw,len); sha_add(&h,body,strlen(body)); sha_add(&h,meta,(size_t)(tail-meta)); sha_end(&h,d); hex_digest(d,digest);
    hmac_hex(c->secret,digest,64,sig); ok=!strncmp(sig,tail+5,64);
done: free(body); free(meta); return ok;
}
static int known_rejection(long st,const char *why)
{
    return (st==400 || st==422) && (!strcmp(why,"invalid_score") || !strcmp(why,"invalid_player") || !strcmp(why,"invalid_mode"));
}
static int do_sync(int upload)
{
    IbbsCfg c; FILE *f=NULL; long long offset=0,end=0; int failed=0,sent=0;
    char *cur; AprLock q=APR_LOCK_INIT;
    if(!ibbs_load_cfg(&c) || strlen(c.secret)<32 || !url_ok(c.url)) {say("Configuration failure: unusable %s\n",IBBS_CONFIG); return 1;}
    if(!apr_directory("data")) return 1;
    if(!take_lock()) {say("Another or legacy sync owns the lock.%s\n",""); return 1;}
    if(upload) {
        struct stat st;
        cur=slurp(CURSOR_FILE,64);
        if(cur) {
            char *e; int digits; errno=0; offset=strtoll(cur,&e,10); digits=e!=cur;
            while(isspace((unsigned char)*e)) e++;
            if(errno || !digits || *e || offset<0) failed=1;
            free(cur);
        } else if(stat(CURSOR_FILE,&st)==0 || errno!=ENOENT) failed=1;
        if(!failed && !apr_lock(&q,IBBS_OUTBOX ".guard",3000)) failed=1;
        if(!failed) {
            f=fopen(IBBS_OUTBOX,"rb");
            if(f) {if(seek64(f,0,SEEK_END) || (end=tell64(f))<offset || seek64(f,offset,SEEK_SET)) failed=1;
                if(!failed && offset && (seek64(f,offset-1,SEEK_SET) || fgetc(f)!='\n')) failed=1;
            } else if(errno!=ENOENT || offset) failed=1;
        }
        apr_unlock(&q);
        while(f && !failed && offset<end) {
            char *raw=NULL,body[600]="",eid[65],sig[65],url[300],*reply=NULL,num[40],why[80]="malformed_record";
            size_t len=0,cap=512; int ch,complete=0; long status=0; long long ack=0,timestamp=(long long)time(NULL);
            raw=malloc(cap); if(!raw) {failed=1; break;}
            while(offset+(long long)len<end && (ch=fgetc(f))!=EOF) {
                if(len+1>=cap) {char *b; if(cap>SIZE_MAX/2) {failed=1; break;} cap*=2; b=realloc(raw,cap); if(!b) {failed=1; break;} raw=b;}
                raw[len++]=(char)ch; if(ch=='\n') {complete=1; break;}
            }
            if(ferror(f)) failed=1;
            if(failed || !complete) {free(raw); break;} /* leave incomplete tail untouched */
            raw[len]=0; event_id(&c,offset,raw,len,eid);
            {char manifest[240]; struct stat st;
             snprintf(manifest,sizeof manifest,"data/interbbs-rejected/%s.meta",eid);
             if(stat(manifest,&st)==0) {
                if(!sealed_rejection(&c,eid,raw,len)) failed=1;
                goto processed;
             } else if(errno!=ENOENT) {failed=1; goto processed;}
            }
            if(record_body(&c,raw,len,eid,timestamp,body)) {
                hmac_hex(c.secret,body,strlen(body),sig); snprintf(url,sizeof url,"%s/v1/score",c.url);
                reply=ibbs_http(url,body,sig,&status);
                if(reply && status==200 && ibbs_json_num(reply,"ok",&ack) && ack==1) sent++;
                else {
                    if(reply) ibbs_json_str(reply,"error",why,sizeof why);
                    if(!reply || !known_rejection(status,why)) {
                        say("%s failure; cursor retained.\n",status==401 || status==403 ? "Authentication" : status==404 || status==405 ? "Configuration" : !reply || status==408 || status==429 || status>=500 ? "Transient" : "Unknown rejection");
                        failed=1;
                    } else if(!quarantine(&c,eid,offset,raw,len,body,status,why,timestamp)) failed=1;
                }
            } else if(!quarantine(&c,eid,offset,raw,len,"",0,why,timestamp)) failed=1;
processed:
            free(reply); free(raw); if(failed) break;
            offset+=(long long)len; snprintf(num,sizeof num,"%lld\n",offset);
            if(apr_fault("checkpoint") || !apr_atomic(CURSOR_FILE,num)) failed=1;
            if(apr_fault("after_checkpoint")) exit(92);
        }
        if(f) {if(ferror(f)) failed=1; if(fclose(f)) failed=1;}
    }
    {int a=fetch_board(&c,"story"),b=fetch_board(&c,"daily"),d=fetch_board(&c,"gauntlet"),e=fetch_board_day(&c,"daily",utc_today()); char n[24];
     snprintf(n,sizeof n,"%d",sent); say("Uploaded %s score(s).\n",n); if(!a || !b || !d || !e) failed=1;}
    apr_unlock(&sync_lock); return failed;
}

static int do_enroll(const char *bbs, const char *url)
{
    IbbsCfg c;
    char body[300], eb[140], ep[300], *reply, cs[24];
    long st;
    if (ibbs_load_cfg(&c) && strlen(c.secret) >= 32) {
        say(IBBS_CONFIG " already holds an enrolled identity (%s). Keep it; delete the file only if you mean to start over.\n", c.bbs);
        return 1;
    }
    if (!*bbs || strlen(bbs) > 20 || strpbrk(bbs, "\t\"\\") || !ibbs_json_escape(bbs, eb, sizeof eb)) { say("The BBS name must be 1-20 characters (as in PUMPKO's setup), without quotes or tabs.%s\n", ""); return 2; }
    memset(&c, 0, sizeof c);
    snprintf(c.url, sizeof c.url, "%s", url ? url : IBBS_HUB);
    while (strlen(c.url) && c.url[strlen(c.url) - 1] == '/') c.url[strlen(c.url) - 1] = 0;
    if (!url_ok(c.url)) { say("The hub address must start with https://%s\n", ""); return 2; }
    snprintf(c.game, sizeof c.game, "%s", IBBS_GAME);
    snprintf(c.bbs, sizeof c.bbs, "%s", bbs);
    snprintf(body, sizeof body, "{\"bbs\":\"%s\",\"game\":\"%s\"}", eb, IBBS_GAME);
    snprintf(ep, sizeof ep, "%s/v1/enroll/auto", c.url);
    reply = ibbs_http(ep, body, NULL, &st);
    if (!reply) { say("Could not reach %s\n", c.url); return 1; }
    if ((st != 200 && st != 201) || !ibbs_json_str(reply, "secret", c.secret, sizeof c.secret) || strlen(c.secret) < 32) {
        char why[120] = "";
        ibbs_json_str(reply, "error", why, sizeof why);
        snprintf(cs, sizeof cs, "%ld", st);
        say("Enrollment refused (HTTP %s): ", cs);
        say("%s\n", why);
        if (st == 409) say("That BBS name is already enrolled. If it's yours (from another A-Net door, for example), copy its bbs and secret into %s instead.\n", IBBS_CONFIG);
        free(reply);
        return 1;
    }
    free(reply);
    if (!save_cfg(&c)) { say("Could not write %s\n", IBBS_CONFIG); return 1; }
    say("Enrolled as \"%s\". Credentials saved in " IBBS_CONFIG " - keep that file private.\n", c.bbs);
    return do_sync(0);
}

/* Replay an immutable rejected request with its original event ID. Originals
 * remain for audit; retries are idempotent at the hub. */
static int replay(const char *eid)
{
    IbbsCfg c; char path[240],url[300],sig[65],check[65],expected[600],digest[65],seal[65];
    char *body=NULL,*raw=NULL,*meta=NULL,*tail; long status; long long ack=0,offset,timestamp; int ok=0; SHA h; unsigned char d[32];
    if(strlen(eid)!=64 || strspn(eid,"0123456789abcdef")!=64) return 2;
    if(!ibbs_load_cfg(&c) || !url_ok(c.url) || strlen(c.secret)<32 || !take_lock()) return 1;
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.json",eid); body=slurp(path,600);
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.raw",eid); raw=slurp(path,512);
    snprintf(path,sizeof path,"data/interbbs-rejected/%s.meta",eid); meta=slurp(path,512);
    if(!body || !raw || !meta || sscanf(meta,"offset=%lld\ntimestamp=%lld\n",&offset,&timestamp)!=2 || offset<0 || timestamp<=0) goto done;
    tail=strstr(meta,"seal="); if(!tail || strlen(tail)!=70 || tail[69]!='\n') goto done;
    memcpy(seal,tail+5,64); seal[64]=0;
    sha_init(&h); sha_add(&h,raw,strlen(raw)); sha_add(&h,body,strlen(body)); sha_add(&h,meta,(size_t)(tail-meta)); sha_end(&h,d); hex_digest(d,digest);
    hmac_hex(c.secret,digest,64,sig); if(strcmp(sig,seal)) goto done;
    event_id(&c,offset,raw,strlen(raw),check);
    if(strcmp(check,eid) || !record_body(&c,raw,strlen(raw),eid,timestamp,expected) || strcmp(body,expected)) goto done;
    hmac_hex(c.secret,body,strlen(body),sig); snprintf(url,sizeof url,"%s/v1/score",c.url);
    { char *reply=ibbs_http(url,body,sig,&status);
      ok=reply && status==200 && ibbs_json_num(reply,"ok",&ack) && ack==1; free(reply); }
done:
    free(body); free(raw); free(meta); apr_unlock(&sync_lock); return !ok;
}

int ibbs_cli(int argc, char *argv[])
{
    int i;
    if(argc==3 && !strcmp(argv[1],"--replay-rejected")) return replay(argv[2]);
    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "--quiet")) g_quiet = 1;
    if (argc >= 2 && !strcmp(argv[1], "--sync")) { int rc = do_sync(1); if (ibbs_enabled() && !write_log(rc)) rc=1; return rc; }
    if (argc >= 2 && !strcmp(argv[1], "--interbbs-test")) return do_sync(0);
    if (argc >= 3 && !strcmp(argv[1], "--enroll")) return do_enroll(argv[2], argc >= 4 && strcmp(argv[3], "--quiet") ? argv[3] : NULL);
    if (argc >= 2 && !strcmp(argv[1], "--enroll")) { say("Usage: anetprism --enroll \"Your BBS Name\"%s\n", ""); return 2; }
    return -1;
}
