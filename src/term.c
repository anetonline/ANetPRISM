/* ANetPRISM -- terminal layer (renderer from ANetFLIGHT/Ashline, input
 * parser after ANetDRAW's).  See term.h. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "OpenDoor.h"
#include "term.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

Mouse    g_mouse;
TermCaps g_caps;

typedef struct { unsigned char ch; uint8_t at; } Cell;
static Cell g_back[SCR_H][SCR_W], g_front[SCR_H][SCR_W];
static int  g_front_valid = 0;
static int  t_attr = -1, t_x = -1, t_y = -1;   /* terminal state between frames (-1 = unknown) */
static int  g_ice = 0, g_sync = 0;

/* ------------------------------------------------------------------ */
/*  Output                                                             */
/* ------------------------------------------------------------------ */
/* Screen output is collected here and handed to od_disp_emu() once per
 * frame (it needs a NUL-terminated string: scr_putc never stores a 0). */
static char   g_out[64 * 1024];
static size_t g_outlen = 0;

static void out_send(void)
{
    if (!g_outlen) return;
    g_out[g_outlen] = '\0';
    od_disp_emu(g_out, TRUE);
    g_outlen = 0;
}
static void out_raw(const char *s, size_t n)
{
    if (g_outlen + n + 1 >= sizeof(g_out)) out_send();
    memcpy(g_out + g_outlen, s, n);
    g_outlen += n;
}
static void out_str(const char *s) { out_raw(s, strlen(s)); }

/* Audio, palette and query strings: the caller's terminal only.  The local
 * window's ANSI emulator doesn't know APC/OSC strings and would print them.
 * In a Linux local session (-L) standard output is the "remote" side. */
void term_ctl_n(const char *s, size_t n)
{
    out_send();                                      /* keep the byte order */
    if (n) od_disp(s, (INT)n, FALSE);
}
void term_ctl(const char *s) { term_ctl_n(s, strlen(s)); }

void term_set_ice(int on) { g_ice = on; scr_invalidate(); }
void term_set_sync(int on) { g_sync = on; }

static const int ANSI_FG[8] = { 30, 34, 32, 36, 31, 35, 33, 37 };

static int bg_of(uint8_t a) { int b = (a >> 4) & 15; return g_ice ? b : (b & 7); }

static void sgr_full(uint8_t a, char *buf)
{
    int fg = a & 15, bg = bg_of(a);
    sprintf(buf, "\x1b[0;%s%s%d;%dm", (fg & 8) ? "1;" : "", (bg & 8) ? "5;" : "", ANSI_FG[fg & 7], ANSI_FG[bg & 7] + 10);
}

/* Shortest SGR that turns attribute `from` into `to`. */
static void sgr_delta(int from, uint8_t to, char *buf)
{
    int ff = from & 15, tf = to & 15, fb = from < 0 ? 0 : bg_of((uint8_t)from), tb = bg_of(to);
    char *p = buf;
    if (from < 0 || ((ff & 8) && !(tf & 8)) || ((fb & 8) && !(tb & 8))) { sgr_full(to, buf); return; }
    p += sprintf(p, "\x1b[");
    if (!(ff & 8) && (tf & 8)) p += sprintf(p, "1;");
    if (!(fb & 8) && (tb & 8)) p += sprintf(p, "5;");
    if ((ff & 7) != (tf & 7)) p += sprintf(p, "%d;", ANSI_FG[tf & 7]);
    if ((fb & 7) != (tb & 7)) p += sprintf(p, "%d;", ANSI_FG[tb & 7] + 10);
    if (p == buf + 2) { buf[0] = '\0'; return; }
    p[-1] = 'm';
    *p = '\0';
}

/* the attribute as it will really look (bright backgrounds folded when the
 * terminal can't show them) -- comparisons use this so no needless resends */
static uint8_t shown(uint8_t a) { return g_ice ? a : (uint8_t)(a & 0x7F); }

void scr_clear(uint8_t attr)
{
    int x, y;
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++) { g_back[y][x].ch = ' '; g_back[y][x].at = attr; }
}

void scr_putc(int x, int y, unsigned char c, uint8_t attr)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return;
    if (x == SCR_W && y == SCR_H) return;             /* writing here scrolls the screen */
    /* The CP437 glyphs below 32 that terminals draw (hearts, diamonds,
     * arrows, triangles) are kept; anything a terminal might act on is not:
     * NUL BEL BS HT LF VT FF CR SO SI (ANSI music) SUB ESC, DEL, 255. */
    if (c == 0 || (c >= 0x07 && c <= 0x0F) || c == 0x1A || c == 0x1B || c == 127 || c == 255) c = ' ';
    g_back[y - 1][x - 1].ch = c;
    g_back[y - 1][x - 1].at = attr;
}

void scr_put(int x, int y, const char *s, uint8_t attr)
{
    for (; *s; s++, x++) scr_putc(x, y, (unsigned char)*s, attr);
}

void scr_center(int y, const char *s, uint8_t attr)
{
    scr_put((SCR_W - (int)strlen(s)) / 2 + 1, y, s, attr);
}

void scr_fill(int x, int y, int w, int h, unsigned char c, uint8_t attr)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) scr_putc(x + i, y + j, c, attr);
}

static void box_with(int x, int y, int w, int h, uint8_t attr, const char *title, const unsigned char *g)
{
    int i;
    scr_putc(x, y, g[0], attr); scr_putc(x + w - 1, y, g[1], attr);
    scr_putc(x, y + h - 1, g[2], attr); scr_putc(x + w - 1, y + h - 1, g[3], attr);
    for (i = 1; i < w - 1; i++) { scr_putc(x + i, y, g[4], attr); scr_putc(x + i, y + h - 1, g[4], attr); }
    for (i = 1; i < h - 1; i++) { scr_putc(x, y + i, g[5], attr); scr_putc(x + w - 1, y + i, g[5], attr); }
    if (title && *title) { char t[80]; snprintf(t, sizeof t, " %s ", title); scr_put(x + 2, y, t, attr); }
}
void scr_box(int x, int y, int w, int h, uint8_t attr, const char *title)
{
    static const unsigned char g[6] = { 0xDA, 0xBF, 0xC0, 0xD9, 0xC4, 0xB3 };
    box_with(x, y, w, h, attr, title, g);
}
void scr_dbox(int x, int y, int w, int h, uint8_t attr, const char *title)
{
    static const unsigned char g[6] = { 0xC9, 0xBB, 0xC8, 0xBC, 0xCD, 0xBA };
    box_with(x, y, w, h, attr, title, g);
}

void scr_printf(int x, int y, uint8_t attr, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    scr_put(x, y, buf, attr);
}

void scr_cprintf(int y, uint8_t attr, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    scr_center(y, buf, attr);
}

uint8_t scr_attr(int x, int y)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return 7;
    return g_back[y - 1][x - 1].at;
}
unsigned char scr_char(int x, int y)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return ' ';
    return g_back[y - 1][x - 1].ch;
}

void scr_invalidate(void) { g_front_valid = 0; t_attr = -1; t_x = t_y = -1; }

void scr_flush(void)
{
    int x, y, cx = t_x, cy = t_y, cur = t_attr;
    char esc[48];
    size_t start;
    if (g_sync) out_str("\x1b[?2026h");               /* the frame appears all at once */
    start = g_outlen;
    if (!g_front_valid) {
        out_str("\x1b[0m\x1b[2J\x1b[H");
        cur = 7; cx = 0; cy = 0;
        for (y = 0; y < SCR_H; y++) for (x = 0; x < SCR_W; x++) { g_front[y][x].ch = ' '; g_front[y][x].at = 0xFF; }
        g_front_valid = 1;
    }
    for (y = 0; y < SCR_H; y++) {
        for (x = 0; x < SCR_W; x++) {
            Cell b = g_back[y][x], f = g_front[y][x];
            uint8_t bs = shown(b.at);
            if (x == SCR_W - 1 && y == SCR_H - 1) continue;
            if (b.ch == f.ch && bs == f.at) continue;
            /* re-sending a short run of unchanged cells beats a cursor jump,
             * as long as they need no color change */
            if (cy == y && cx < x && x - cx <= 4) {
                int k, ok = 1;
                for (k = cx; k < x; k++) {
                    Cell c = g_back[y][k];
                    if (shown(c.at) != cur && !(c.ch == ' ' && bg_of(c.at) == bg_of((uint8_t)cur))) { ok = 0; break; }
                }
                if (ok) { for (k = cx; k < x; k++) out_raw((const char *)&g_back[y][k].ch, 1); cx = x; }
            }
            if (cy == y && cx < x) { sprintf(esc, x - cx == 1 ? "\x1b[C" : "\x1b[%dC", x - cx); out_str(esc); }
            else if (cy != y || cx != x) { sprintf(esc, "\x1b[%d;%dH", y + 1, x + 1); out_str(esc); }
            if (bs != cur) {
                /* the same look without a color change when possible */
                if (b.ch == ' ' && cur >= 0 && bg_of(b.at) == bg_of((uint8_t)cur)) ;
                else if (b.ch == 0xDB && cur >= 0 && (b.at & 0x0F) == (cur & 0x0F)) ;
                else { sgr_delta(cur, bs, esc); out_str(esc); cur = bs; }
            }
            out_raw((const char *)&b.ch, 1);
            g_front[y][x].ch = b.ch;
            g_front[y][x].at = bs;
            cx = x + 1; cy = y;
            if (cx >= SCR_W) { cx = -1; cy = -1; }
        }
    }
    t_attr = cur; t_x = cx; t_y = cy;
    if (g_sync) {
        if (g_outlen == start) g_outlen = start - 8;   /* nothing changed: drop the empty BSU */
        else out_str("\x1b[?2026l");
    }
    out_send();
}

/* ------------------------------------------------------------------ */
/*  Input                                                              */
/* ------------------------------------------------------------------ */
/* Bytes are read with GETIN_RAW and every escape sequence is decoded here:
 * OpenDoors' own translation copies the bytes after an ESC into a 10-byte
 * buffer with no bounds check (a mouse report overruns it). */
#define SEQ_BYTE_MS 120          /* a sequence's bytes arrive as one burst */
#define ESC_NEXT_MS 350          /* ...but a relaying BBS can split ESC from the rest */
#define ESC_LATE_MS 2000         /* "[" this soon after a lone ESC is that sequence's rest */
static uint64_t g_lone_esc_at = 0;

static int  g_pend[64];
static int  g_npend = 0;
static int  g_last_cr = 0;

/* next byte: pushed-back first. -1 timeout. local extended keys come back
 * as 0x1000 | scan code */
static int rd(int wait_ms)
{
    tODInputEvent ev;
    if (g_npend) {
        int c = g_pend[0];
        memmove(g_pend, g_pend + 1, (size_t)(--g_npend) * sizeof g_pend[0]);
        return c;
    }
    if (!od_get_input(&ev, (tODMilliSec)(wait_ms < 0 ? 0 : wait_ms), GETIN_RAW)) return -1;
    if (ev.EventType == EVENT_EXTENDED_KEY) return 0x1000 | (unsigned char)ev.chKeyPress;
    return (unsigned char)ev.chKeyPress;
}
static void unrd(const int *c, int n)
{
    int i;
    if (n <= 0) return;
    if (g_npend + n > (int)(sizeof g_pend / sizeof g_pend[0])) n = (int)(sizeof g_pend / sizeof g_pend[0]) - g_npend;
    memmove(g_pend + n, g_pend, (size_t)g_npend * sizeof g_pend[0]);
    for (i = 0; i < n; i++) g_pend[i] = c[i];
    g_npend += n;
}

static int ext_key(int scan)
{
    switch (scan) {
        case OD_KEY_UP: return KEY_UP;
        case OD_KEY_DOWN: return KEY_DOWN;
        case OD_KEY_LEFT: return KEY_LEFT;
        case OD_KEY_RIGHT: return KEY_RIGHT;
        case OD_KEY_HOME: return KEY_HOME;
        case OD_KEY_END: return KEY_END;
        case OD_KEY_PGUP: return KEY_PGUP;
        case OD_KEY_PGDN: return KEY_PGDN;
        case OD_KEY_DELETE: return KEY_DEL;
        case OD_KEY_F1: return KEY_F1;
        case 0x01: return KEY_ESC;           /* Esc via a Windows console scan code */
    }
    return KEY_NONE;
}

static void mouse_report(int b, int x, int y, int release)
{
    memset(&g_mouse, 0, sizeof g_mouse);
    g_mouse.x = x; g_mouse.y = y;
    if (b & 64) { g_mouse.wheel = (b & 1) ? 1 : -1; g_mouse.button = -1; return; }
    g_mouse.motion = (b & 32) != 0;
    g_mouse.button = (b & 3) == 3 ? -1 : (b & 3);
    if (g_mouse.motion) return;
    if (release || (b & 3) == 3) { g_mouse.release = 1; return; }
    g_mouse.press = 1;
}

/* Terminal replies (CSI = ... c / CSI < ... c / CSI ? ... c / CSI = ... n) */
static void da_reply(int priv, const long *v, int nv, int final)
{
    int i;
    if (final == 'c' && priv == '=' && nv >= 5 && v[0] == 67 && v[1] == 84 && v[2] == 101 && v[3] == 114 && v[4] == 109) {
        g_caps.answered = 1;
        g_caps.cterm = 1;
        g_caps.rev_major = nv > 5 ? (int)v[5] : 0;
        g_caps.rev_minor = nv > 6 ? (int)v[6] : 0;
    } else if (final == 'c' && priv == '?') {
        g_caps.answered = 1;
    } else if (final == 'c' && priv == '<' && nv >= 1 && v[0] == 0) {
        g_caps.ctda = 1;
        for (i = 1; i < nv; i++) {
            if (v[i] == 2) g_caps.ice_ok = 1;
            if (v[i] == 3) g_caps.pal = 1;
            if (v[i] == 4) g_caps.pixels = 1;
            if (v[i] == 7) g_caps.mouse_ok = 1;
        }
    } else if (final == 'n' && priv == '=' && nv >= 3 && v[0] == 7) {
        /* audio reports: 7;102;avail answers the MIDI query; 7;<channel>;<state>
         * is a channel's state (sent by itself when an armed channel goes idle) */
        if (v[1] == 102) g_caps.midi = v[2] ? 1 : 0;
        else if (v[1] < 16) { g_caps.audio_chan = (int)v[1]; g_caps.audio_state = (int)v[2]; g_caps.audio_events++; }
    }
}

/* After an ESC.  Returns a key, or KEY_NONE for a sequence that was
 * consumed (replies, unknown keys). */
static int escape_sequence(void)
{
    int got[40], n = 0, c, nv = 0, priv = 0, interm = 0;
    long v[12];
    memset(v, 0, sizeof v);
    c = rd(ESC_NEXT_MS);
    if (c < 0) { g_lone_esc_at = term_now(); return KEY_ESC; }
    if (c & 0x1000) { unrd(&c, 1); return KEY_ESC; }
    if (c == '_' || c == ']' || c == 'P' || c == '^' || c == 'X') {
        /* APC / OSC / DCS / PM / SOS reply: read to ST (ESC \) or BEL, drop it */
        int prev = 0, k;
        for (k = 0; k < 65536; k++) {
            c = rd(SEQ_BYTE_MS);
            if (c < 0 || (c & 0x1000)) break;
            if (c == 7 || (prev == 27 && c == '\\')) break;
            prev = c;
        }
        return KEY_NONE;
    }
    if (c != '[' && c != 'O') { unrd(&c, 1); return KEY_ESC; }
    got[n++] = c;
    if (c == 'O') {                                   /* SS3: ESC O x */
        c = rd(SEQ_BYTE_MS);
        if (c < 0 || (c & 0x1000)) { if (c >= 0) unrd(&c, 1); unrd(got, n); return KEY_ESC; }
        switch (c) {
            case 'A': return KEY_UP;   case 'B': return KEY_DOWN;
            case 'C': return KEY_RIGHT; case 'D': return KEY_LEFT;
            case 'H': return KEY_HOME; case 'F': return KEY_END;
            case 'P': return KEY_F1;
        }
        return KEY_NONE;
    }
    for (;;) {
        c = rd(SEQ_BYTE_MS);
        if (c < 0) { if (n == 1) { unrd(got, n); return KEY_ESC; } return KEY_NONE; }
        if (c & 0x1000) { unrd(&c, 1); return KEY_NONE; }
        if (n >= (int)(sizeof got / sizeof got[0])) {
            int k;                                    /* runaway: read to its final byte, drop it */
            for (k = 0; k < 256 && !(c >= 0x40 && c <= 0x7E); k++) { c = rd(SEQ_BYTE_MS); if (c < 0 || (c & 0x1000)) break; }
            return KEY_NONE;
        }
        got[n++] = c;
        if (c >= '0' && c <= '9') { if (v[nv] < 1000000) v[nv] = v[nv] * 10 + (c - '0'); continue; }
        if (c == ';') { if (nv < 11) nv++; continue; }
        if (c >= 0x3C && c <= 0x3F && n == 2) { priv = c; continue; }
        if (c >= 0x20 && c <= 0x2F) { interm = c; continue; }
        break;                                        /* final byte */
    }
    nv++;                                             /* count of fields */
    if (n == 2 && c == 'M') {                         /* X10 mouse: ESC [ M b x y */
        int b = rd(SEQ_BYTE_MS), x = rd(SEQ_BYTE_MS), y = rd(SEQ_BYTE_MS);
        if (b < 32 || x < 33 || y < 33) return KEY_NONE;
        mouse_report(b - 32, x - 32, y - 32, 0);
        return KEY_MOUSE;
    }
    if (priv == '<' && (c == 'M' || c == 'm') && nv >= 3) {   /* SGR mouse */
        mouse_report((int)v[0], (int)v[1], (int)v[2], c == 'm');
        return KEY_MOUSE;
    }
    if (priv && (c == 'c' || c == 'n')) { da_reply(priv, v, nv, c); return KEY_NONE; }
    if (priv || interm) return KEY_NONE;
    switch (c) {
        case 'A': return KEY_UP;    case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT; case 'D': return KEY_LEFT;
        case 'H': return KEY_HOME;  case 'F': case 'K': return KEY_END;
        case 'Z': return KEY_TAB;
        case '~':
            switch (v[0]) {
                case 1: case 7: return KEY_HOME;
                case 4: case 8: return KEY_END;
                case 3: return KEY_DEL;
                case 5: return KEY_PGUP;
                case 6: return KEY_PGDN;
                case 11: return KEY_F1;
            }
    }
    return KEY_NONE;
}

int term_key(int wait_ms)
{
    uint64_t end = term_now() + (uint64_t)(wait_ms < 0 ? 0 : wait_ms);
    for (;;) {
        int c, left = (int)((int64_t)(end - term_now()));
        if (!term_online()) return KEY_HANGUP;
        c = rd(left > 0 ? (left > 250 ? 250 : left) : 0);
        if (c < 0) { if (left <= 0) return KEY_NONE; continue; }
        if (c & 0x1000) { int k = ext_key(c & 0xFF); g_last_cr = 0; if (k) return k; continue; }
        if (c == 27) { int k = escape_sequence(); g_last_cr = 0; if (k) return k; continue; }
        if (c == '[' && g_lone_esc_at && term_now() - g_lone_esc_at < ESC_LATE_MS) {
            /* the rest of a terminal report whose ESC came alone: decode and drop it */
            int k;
            g_lone_esc_at = 0;
            unrd(&c, 1);
            k = escape_sequence();
            if (k == KEY_MOUSE) continue;             /* a stale click: don't act on it */
            if (k && k != KEY_ESC) return k;
            continue;
        }
        g_lone_esc_at = 0;
        if (c == 0 || c == 0xE0) {                    /* DOORWAY scan code pair */
            int sc = rd(SEQ_BYTE_MS), k;
            if (c == 0 && g_last_cr) { g_last_cr = 0; if (sc >= 0) unrd(&sc, 1); continue; }   /* CR NUL */
            k = sc < 0 ? KEY_NONE : ext_key(sc & 0xFF);
            if (k) return k;
            continue;
        }
        if (c == '\n') { if (g_last_cr) { g_last_cr = 0; continue; } return KEY_ENTER; }
        g_last_cr = (c == '\r');
        if (c == '\r') return KEY_ENTER;
        if (c == 8 || c == 127) return KEY_BKSP;
        if (c == 9) return KEY_TAB;
        if (c < 32 || c > 126) continue;
        return c;
    }
}

/* Read and drop input until the terminal's audio channel reports going idle
 * (and briefly after it), at most max_ms.  Used on exit: the report and any
 * in-flight mouse reports must reach the door, not the BBS's menu. */
void term_drain(int max_ms, int want_audio)
{
    uint64_t start = term_now(), quiet_from = 0;
    int ev0 = g_caps.audio_events;
    out_send();
    while (term_now() - start < (uint64_t)max_ms && term_online()) {
        term_key(50);
        if (!want_audio || g_caps.audio_events != ev0) {
            if (!quiet_from) quiet_from = term_now();
            if (term_now() - quiet_from >= 250) break;
        }
    }
    g_npend = 0;
}

void term_flush_input(void)
{
    g_npend = 0;
    od_clear_keybuffer();
}

uint64_t term_now(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000);
#endif
}

void term_sleep(int ms) { if (ms > 0) od_sleep((tODMilliSec)ms); }

/* od_carrier() is FALSE in local mode, so it can't decide there */
int term_local(void) { return od_control.baud == 0; }
int term_online(void) { return od_control.baud == 0 || od_carrier(); }

void term_init(void)
{
    out_str("\x1b[0m\x1b[?7l\x1b[?25l\x1b[2J\x1b[H");   /* no autowrap: column 80 is safe */
    out_send();
    scr_clear(7);
    scr_invalidate();
}

void term_shutdown(void)
{
    out_str("\x1b[0m\x1b[2J\x1b[H\x1b[?7h\x1b[?25h");
    out_send();
    scr_invalidate();
}
