/* ANetPRISM -- the shared lobby client.  See chat.h.
 *
 * Wire format (the A-Net shared lobby, POST /v1/chat, HMAC-signed body):
 *   {"bbs","game","session":32hex,"op":"poll"|"message"|"leave","seq":n,
 *    "timestamp":unix,"player","caller":64hex,"location":"playing"|"chat",
 *    "cursor":n[,"text","event":32hex]}
 *   -> {"ok","players","bbses","chatting","cursor","lines":[...]}
 * Presence lasts 45 seconds, so the thread polls every 15 seconds while the
 * caller plays and every 2 seconds in the lobby. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "chat.h"
#include "ibbs.h"
#include "sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef CRITICAL_SECTION Mutex;
#define M_INIT(m) InitializeCriticalSection(&(m))
#define M_LOCK(m) EnterCriticalSection(&(m))
#define M_UNLOCK(m) LeaveCriticalSection(&(m))
static HANDLE g_thread;
static void nap(int ms) { Sleep((DWORD)ms); }
#else
#include <pthread.h>
#include <unistd.h>
typedef pthread_mutex_t Mutex;
#define M_INIT(m) pthread_mutex_init(&(m), NULL)
#define M_LOCK(m) pthread_mutex_lock(&(m))
#define M_UNLOCK(m) pthread_mutex_unlock(&(m))
static pthread_t g_thread;
static void nap(int ms) { struct timespec t; t.tv_sec = ms / 1000; t.tv_nsec = (long)(ms % 1000) * 1000000L; nanosleep(&t, NULL); }
#endif

static Mutex g_mu;
static int g_running, g_quit, g_started, g_in_lobby, g_wake;
static IbbsCfg g_cfg;
static char g_url[300], g_player[33], g_caller[65], g_session[33];
static long long g_seq, g_cursor;
static char g_lines[CHAT_LINES][96];
static time_t g_line_time[CHAT_LINES];
static int g_nlines;
static unsigned g_serial;
static int g_players, g_bbses, g_chatting;
#define CHAT_ANET_URL "https://chat.a-net.online/v1/chat"

static char g_status[80];
static char g_reply_peek[160];      /* start of a refused reply, for --chat-test */
#define OUTQ 4
static char g_out[OUTQ][CHAT_TEXT_MAX + 1];
static int g_nout;

/* nhex (at most 64) hex digits that won't repeat: hashed time, counter, pid, salt */
static void random_hex(char *out, int nhex, const char *salt)
{
    char seed[300], h[65];
    static unsigned long ctr;
    snprintf(seed, sizeof seed, "%s|%ld|%lu|%p|%ld|%d", salt, (long)time(NULL), ++ctr, (void *)&ctr, (long)clock(),
#ifdef _WIN32
             (int)GetCurrentProcessId()
#else
             (int)getpid()
#endif
             );
    sha_hex(seed, strlen(seed), h);
    memcpy(out, h, (size_t)nhex);
    out[nhex] = 0;
}

static void add_line(const char *s)
{
    char clean[96];
    int i, j = 0;
    for (i = 0; s[i] && j < 79; i++) {
        unsigned char c = (unsigned char)s[i];
        clean[j++] = (c < 32 || c >= 127) ? '?' : (char)c;
    }
    clean[j] = 0;
    if (g_nlines == CHAT_LINES) {
        memmove(g_lines[0], g_lines[1], sizeof g_lines[0] * (CHAT_LINES - 1));
        memmove(&g_line_time[0], &g_line_time[1], sizeof g_line_time[0] * (CHAT_LINES - 1));
        g_nlines--;
    }
    snprintf(g_lines[g_nlines], sizeof g_lines[0], "%s", clean);
    g_line_time[g_nlines] = time(NULL);
    g_nlines++;
    g_serial++;
}

/* walks the "lines" array of a reply (strings only) */
static void take_lines(const char *reply)
{
    const char *p = strstr(reply, "\"lines\"");
    char buf[400];
    if (!p || !(p = strchr(p, '['))) return;
    p++;
    for (;;) {
        size_t n = 0;
        while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t') p++;
        if (*p != '"') break;
        for (p++; *p && *p != '"'; p++) {
            char c = *p;
            if (c == '\\') {
                p++;
                if (*p == 'u') {
                    int k; unsigned v = 0;
                    for (k = 1; k <= 4 && p[k]; k++) v = v * 16 + (unsigned)((p[k] >= '0' && p[k] <= '9') ? p[k] - '0' : ((p[k] | 32) - 'a' + 10));
                    if (k <= 4) return;
                    p += 4;
                    c = (v >= 32 && v < 127) ? (char)v : '?';
                } else if (*p == 'n' || *p == 'r' || *p == 't') c = ' ';
                else if (!*p) return;
                else c = *p;
            }
            if (n + 1 < sizeof buf) buf[n++] = c;
        }
        if (*p != '"') return;
        p++;
        buf[n] = 0;
        add_line(buf);
    }
}

/* one request.  text: a message to send, or NULL for a poll.  Returns the HTTP status (0 on no reply). */
static long request(const char *op, const char *text)
{
    char body[1200], eb[140], ep[80], et[CHAT_TEXT_MAX * 2 + 4], ev[33], sig[65], *reply;
    long st = 0;
    long long seq, cursor;
    int loc;
    M_LOCK(g_mu);
    seq = ++g_seq;
    cursor = g_cursor;
    loc = g_in_lobby;
    M_UNLOCK(g_mu);
    if (!ibbs_json_escape(g_cfg.bbs, eb, sizeof eb) || !ibbs_json_escape(g_player, ep, sizeof ep)) return 0;
    if (!strcmp(op, "leave"))
        snprintf(body, sizeof body, "{\"bbs\":\"%s\",\"game\":\"%s\",\"session\":\"%s\",\"op\":\"leave\",\"seq\":%lld,\"timestamp\":%lld}",
                 eb, IBBS_GAME, g_session, seq, (long long)time(NULL));
    else {
        int n = snprintf(body, sizeof body, "{\"bbs\":\"%s\",\"game\":\"%s\",\"session\":\"%s\",\"op\":\"%s\",\"seq\":%lld,\"timestamp\":%lld,"
                         "\"player\":\"%s\",\"caller\":\"%s\",\"location\":\"%s\",\"cursor\":%lld",
                         eb, IBBS_GAME, g_session, op, seq, (long long)time(NULL), ep, g_caller, loc ? "chat" : "playing", cursor);
        if (text) {
            if (!ibbs_json_escape(text, et, sizeof et)) return 0;
            random_hex(ev, 32, text);
            n += snprintf(body + n, sizeof body - (size_t)n, ",\"text\":\"%s\",\"event\":\"%s\"", et, ev);
        }
        snprintf(body + n, sizeof body - (size_t)n, "}");
    }
    hmac_hex(g_cfg.secret, body, strlen(body), sig);
    reply = ibbs_http(g_url, body, sig, &st);
    if (!reply) {
        M_LOCK(g_mu);
        snprintf(g_status, sizeof g_status, "The lobby is not answering.");
        M_UNLOCK(g_mu);
        return 0;
    }
    M_LOCK(g_mu);
    if (st == 200) {
        long long v;
        g_status[0] = 0;
        if (ibbs_json_num(reply, "players", &v)) g_players = (int)v;
        if (ibbs_json_num(reply, "bbses", &v)) g_bbses = (int)v;
        if (ibbs_json_num(reply, "chatting", &v)) g_chatting = (int)v;
        if (ibbs_json_num(reply, "cursor", &v) && v >= g_cursor) g_cursor = v;
        take_lines(reply);
    } else {
        char why[60] = "";
        size_t i, j = 0;
        ibbs_json_str(reply, "error", why, sizeof why);
        for (i = 0; reply[i] && j + 1 < sizeof g_reply_peek; i++)       /* printable ASCII only */
            g_reply_peek[j++] = (reply[i] >= 32 && reply[i] < 127) ? reply[i] : ' ';
        g_reply_peek[j] = 0;
        snprintf(g_status, sizeof g_status, "Lobby: %s (HTTP %ld)", why[0] ? why : "refused", st);
        if (st == 401 || st == 403) g_quit = 1;     /* not enrolled for chat here: stop asking */
    }
    M_UNLOCK(g_mu);
    free(reply);
    return st;
}

#ifdef _WIN32
static DWORD WINAPI worker(LPVOID arg)
#else
static void *worker(void *arg)
#endif
{
    time_t last = 0;
    (void)arg;
    for (;;) {
        char msg[CHAT_TEXT_MAX + 1];
        int have = 0, quit, lobby, wake;
        M_LOCK(g_mu);
        quit = g_quit;
        lobby = g_in_lobby;
        wake = g_wake;
        g_wake = 0;
        if (g_nout) {
            snprintf(msg, sizeof msg, "%s", g_out[0]);
            memmove(g_out[0], g_out[1], sizeof g_out[0] * (OUTQ - 1));
            g_nout--;
            have = 1;
        }
        M_UNLOCK(g_mu);
        if (quit) break;
        if (have) { request("message", msg); last = time(NULL); continue; }
        if (wake || time(NULL) - last >= (lobby ? 2 : 15)) { request("poll", NULL); last = time(NULL); }
        nap(100);
    }
    request("leave", NULL);
    M_LOCK(g_mu);
    g_running = 0;
    M_UNLOCK(g_mu);
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

static int setup(const char *player)
{
    char seed[300];
    size_t i, n = 0;
    if (!ibbs_load_cfg(&g_cfg) || strlen(g_cfg.secret) < 32) return 0;
    {   /* "chat": false in sync.json turns the lobby off */
        FILE *f = fopen(IBBS_CONFIG, "rb");
        char buf[4096];
        size_t got;
        if (f) {
            got = fread(buf, 1, sizeof buf - 1, f);
            fclose(f);
            buf[got] = 0;
            if (strstr(buf, "\"chat\": false") || strstr(buf, "\"chat\":false")) return 0;
        }
    }
    /* The A-Net lobby has its own host beside the score hub; any other hub is
       assumed to serve its lobby at <hub>/v1/chat.  "chat_url" overrides both. */
    if (g_cfg.chat_url[0]) snprintf(g_url, sizeof g_url, "%s", g_cfg.chat_url);
    else if (strstr(g_cfg.url, "://scores.a-net.online")) snprintf(g_url, sizeof g_url, "%s", CHAT_ANET_URL);
    else snprintf(g_url, sizeof g_url, "%s/v1/chat", g_cfg.url);
    if (strncmp(g_url, "https://", 8) && strncmp(g_url, "http://127.0.0.1:", 17) && strncmp(g_url, "http://localhost:", 17)) return 0;
    for (i = 0; player[i] && n < 32; i++) {
        unsigned char c = (unsigned char)player[i];
        g_player[n++] = (c < 32 || c >= 127 || c == '`') ? '_' : (char)c;
    }
    g_player[n] = 0;
    if (!n) return 0;
    /* the caller id: stable for this player on this BBS, and says nothing about them */
    snprintf(seed, sizeof seed, "anetprism-caller|%s", g_player);
    hmac_hex(g_cfg.secret, seed, strlen(seed), g_caller);
    random_hex(g_session, 32, g_player);
    g_seq = 0;
    g_cursor = 0;
    return 1;
}

int chat_start(const char *player)
{
    if (g_started) return g_running;
    g_started = 1;
    M_INIT(g_mu);
    if (!setup(player)) return 0;
    g_running = 1;
    g_wake = 1;
#ifdef _WIN32
    g_thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (!g_thread) { g_running = 0; return 0; }
#else
    if (pthread_create(&g_thread, NULL, worker, NULL)) { g_running = 0; return 0; }
#endif
    return 1;
}

void chat_stop(void)
{
    int i, running;
    if (!g_started) return;
    M_LOCK(g_mu);
    running = g_running;
    g_quit = 1;
    M_UNLOCK(g_mu);
    if (!running) return;
    for (i = 0; i < 30; i++) {          /* the goodbye takes one request */
        M_LOCK(g_mu);
        running = g_running;
        M_UNLOCK(g_mu);
        if (!running) break;
        nap(100);
    }
#ifdef _WIN32
    if (!running) { WaitForSingleObject(g_thread, 1000); CloseHandle(g_thread); }
#else
    if (!running) pthread_join(g_thread, NULL);
    else pthread_detach(g_thread);      /* the hub is slow: don't hold the caller */
#endif
}

int chat_on(void)
{
    int r;
    if (!g_started) return 0;
    M_LOCK(g_mu);
    r = g_running && !g_quit;
    M_UNLOCK(g_mu);
    return r;
}

void chat_set_location(int in_lobby)
{
    if (!g_started) return;
    M_LOCK(g_mu);
    if (g_in_lobby != in_lobby) { g_in_lobby = in_lobby; g_wake = 1; }
    M_UNLOCK(g_mu);
}

int chat_send(const char *text)
{
    size_t i, n = strlen(text);
    if (!chat_on() || !n || n > CHAT_TEXT_MAX) return 0;
    for (i = 0; i < n; i++) if ((unsigned char)text[i] < 32 || (unsigned char)text[i] >= 127 || text[i] == '`') return 0;
    M_LOCK(g_mu);
    if (g_nout < OUTQ) { snprintf(g_out[g_nout], sizeof g_out[0], "%s", text); g_nout++; n = 1; }
    else n = 0;
    M_UNLOCK(g_mu);
    return (int)n;
}

int chat_ticker(char *out, size_t n)
{
    int i, r = 0;
    if (!g_started) return 0;
    M_LOCK(g_mu);
    for (i = g_nlines - 1; i >= 0; i--) {
        if (g_lines[i][0] == ' ' || !strncmp(g_lines[i], "[Lobby]", 7) || !strncmp(g_lines[i], "[Mail]", 6)) continue;
        if (time(NULL) - g_line_time[i] < 300) { snprintf(out, n, "%s", g_lines[i]); r = 1; }
        break;
    }
    M_UNLOCK(g_mu);
    return r;
}

int chat_lines(char out[][96], int max, unsigned *serial)
{
    int i, start, n;
    if (!g_started) { if (serial) *serial = 0; return 0; }
    M_LOCK(g_mu);
    start = g_nlines > max ? g_nlines - max : 0;
    for (i = start, n = 0; i < g_nlines; i++, n++) memcpy(out[n], g_lines[i], sizeof g_lines[0]);
    if (serial) *serial = g_serial;
    M_UNLOCK(g_mu);
    return n;
}

void chat_counts(int *players, int *bbses, int *chatting)
{
    *players = *bbses = *chatting = 0;
    if (!g_started) return;
    M_LOCK(g_mu);
    *players = g_players; *bbses = g_bbses; *chatting = g_chatting;
    M_UNLOCK(g_mu);
}

const char *chat_status(void)
{
    static char copy[80];
    if (!g_started) return "";
    M_LOCK(g_mu);
    snprintf(copy, sizeof copy, "%s", g_status);
    M_UNLOCK(g_mu);
    return copy;
}

/* anetprism --chat-test "Name" [message]: one poll (and a message), printed */
int chat_cli(int argc, char *argv[])
{
    char lines[CHAT_LINES][96];
    int i, n, p, b, c;
    long st;
    if (argc < 2 || strcmp(argv[1], "--chat-test")) return -1;
    if (argc < 3) { printf("Usage: anetprism --chat-test \"Player Name\" [message]\n"); return 2; }
    M_INIT(g_mu);
    g_started = 1;
    if (!setup(argv[2])) { printf("No usable %s (or chat is off / the address isn't https).\n", IBBS_CONFIG); return 1; }
    printf("Lobby: %s\nBBS:   \"%s\"\n", g_url, g_cfg.bbs);
    st = argc >= 4 ? request("message", argv[3]) : request("poll", NULL);
    chat_counts(&p, &b, &c);
    printf("HTTP %ld  players %d  bbses %d  chatting %d  %s\n", st, p, b, c, g_status);
    if (st != 200 && g_reply_peek[0]) printf("Reply: %s\n", g_reply_peek);
    if (st == 403 && strstr(g_reply_peek, "BBS denied"))
        printf("The lobby answered, but refused this BBS: the name above is not an enrolled\n"
               "peer in the hub's enrolled-peers.json, chat is disabled for it, or the peer's\n"
               "allowed_ips/blocked_ips doesn't let this machine's address in.\n");
    else if (st == 403 || st == 404 || (st != 200 && st != 401 && !strstr(g_reply_peek, "{")))
        printf("That doesn't look like the A-Net lobby answering - the address probably\n"
               "isn't routed to chat_hub.py. Set \"chat_url\" in %s.\n", IBBS_CONFIG);
    n = chat_lines(lines, CHAT_LINES, NULL);
    for (i = 0; i < n; i++) printf("%s\n", lines[i]);
    request("leave", NULL);
    return st == 200 ? 0 : 1;
}
