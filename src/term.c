/* ANetPRISM -- terminal layer (renderer from ANetFLIGHT/Ashline, input
 * parser after ANetDRAW's).  See term.h. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include <signal.h>
#include "OpenDoor.h"
#include "term.h"
#include "pad.h"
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

/* A cell's colors are extended colors (see term.h).  The front buffer keeps
 * what the terminal really shows, as a "look" key: fg | bg << 32, after the
 * 16-color fold-down and the bright-background fold (-1 = unknown). */
typedef struct { unsigned char ch; Color fg, bg; } Cell;
typedef struct { unsigned char ch; int64_t key; } Shown;
static Cell  g_back[SCR_H][SCR_W];
static Shown g_front[SCR_H][SCR_W];
static int  g_front_valid = 0;
static int64_t t_attr = -1;                     /* terminal state between frames (-1 = unknown) */
static int  t_x = -1, t_y = -1;
static int  g_ice = 0, g_sync = 0, g_depth = DEPTH_16;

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
#ifdef _WIN32
    /* not od_disp_emu() for a caller: it also draws all of it in the window on
     * the BBS computer, letter by letter, and the caller waits for that */
    if (od_control.baud) od_disp(g_out, (INT)g_outlen, FALSE);
    else
#endif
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
void term_set_depth(int depth)
{
    if (depth != DEPTH_256 && depth != DEPTH_24BIT) depth = DEPTH_16;
    if (g_depth != depth) { g_depth = depth; scr_invalidate(); }
}
int  term_depth(void) { return g_depth; }
int  term_256(void) { return g_depth != DEPTH_16; }
int  term_24bit(void) { return g_depth == DEPTH_24BIT; }

static const int ANSI_FG[8] = { 30, 34, 32, 36, 31, 35, 33, 37 };

/* The nearest DOS color to each xterm color, for terminals (or players)
 * without 256 colors.  Built once from the VGA and xterm palettes. */
uint8_t term_dos_of(uint8_t xc)
{
    static uint8_t map[256];
    static int built = 0;
    static const unsigned char VGA[16][3] = {
        {0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},{170,85,0},{170,170,170},
        {85,85,85},{85,85,255},{85,255,85},{85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255} };
    if (xc < 16) return xc;
    if (!built) {
        static const int LV[6] = { 0, 95, 135, 175, 215, 255 };
        int i, k;
        for (i = 16; i < 256; i++) {
            int r, g, b;
            long best = -1;
            if (i < 232) { r = LV[(i - 16) / 36]; g = LV[(i - 16) / 6 % 6]; b = LV[(i - 16) % 6]; }
            else r = g = b = 8 + 10 * (i - 232);
            for (k = 0; k < 16; k++) {
                long dr = r - VGA[k][0], dg = g - VGA[k][1], db = b - VGA[k][2];
                long d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                if (best < 0 || d < best) { best = d; map[i] = (uint8_t)k; }
            }
        }
        built = 1;
    }
    return map[xc];
}

static const int XLV[6] = { 0, 95, 135, 175, 215, 255 };
static const unsigned char VGA_RGB[16][3] = {
    {0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},{170,85,0},{170,170,170},
    {85,85,85},{85,85,255},{85,255,85},{85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255} };

void term_rgb_of(Color c, int rgb[3])
{
    if (TC_IS(c)) { rgb[0] = TC_R(c); rgb[1] = TC_G(c); rgb[2] = TC_B(c); }
    else if ((c & 255) < 16) { rgb[0] = VGA_RGB[c & 15][0]; rgb[1] = VGA_RGB[c & 15][1]; rgb[2] = VGA_RGB[c & 15][2]; }
    else if ((c & 255) < 232) { int i = (int)(c & 255) - 16; rgb[0] = XLV[i / 36]; rgb[1] = XLV[i / 6 % 6]; rgb[2] = XLV[i % 6]; }
    else rgb[0] = rgb[1] = rgb[2] = 8 + 10 * ((int)(c & 255) - 232);
}

/* RGB to the nearest of the xterm cube (16-231) and gray ramp (232-255) */
uint8_t term_x256_of(Color c)
{
    int v[3], q[3], i, gi, gv;
    long dc = 0, dg = 0;
    if (!TC_IS(c)) return (uint8_t)c;
    v[0] = TC_R(c); v[1] = TC_G(c); v[2] = TC_B(c);
    for (i = 0; i < 3; i++) {
        q[i] = v[i] < 48 ? 0 : v[i] < 115 ? 1 : (v[i] - 35) / 40;
        if (q[i] > 5) q[i] = 5;
        dc += (long)(v[i] - XLV[q[i]]) * (v[i] - XLV[q[i]]);
    }
    gi = ((v[0] + v[1] + v[2]) / 3 - 3) / 10;
    if (gi < 0) gi = 0;
    if (gi > 23) gi = 23;
    gv = 8 + 10 * gi;
    for (i = 0; i < 3; i++) dg += (long)(v[i] - gv) * (v[i] - gv);
    return dg < dc ? (uint8_t)(232 + gi) : (uint8_t)(16 + 36 * q[0] + 6 * q[1] + q[2]);
}

/* what a cell's colors will really look like on this terminal */
#define KF(k) ((Color)((uint64_t)(k) & 0xFFFFFFFFu))
#define KB(k) ((Color)((uint64_t)(k) >> 32))
static int64_t look(Color fg, Color bg)
{
    if (g_depth != DEPTH_24BIT) { fg = term_x256_of(fg); bg = term_x256_of(bg); }
    if (g_depth == DEPTH_16) {
        fg = term_dos_of((uint8_t)fg); bg = term_dos_of((uint8_t)bg);
        if (!g_ice) bg &= 7;                          /* no bright backgrounds: the dark twin */
    }
    return (int64_t)((uint64_t)fg | ((uint64_t)bg << 32));
}
/* a look that plain 16-color SGR can produce */
static int classic(int64_t k) { Color f = KF(k), b = KB(k); return f < 16 && b < 16 && (b < 8 || g_ice); }
static uint8_t legacy(int64_t k) { return (uint8_t)((KF(k) & 15) | ((KB(k) & 15) << 4)); }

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

/* SGR parameters for one foreground / background (no trailing ';') */
static char *spec_fg(Color f, char *p)
{
    if (f < 16) return p + sprintf(p, "%s%d", (f & 8) ? "1;" : "", ANSI_FG[f & 7]);
    if (TC_IS(f)) return p + sprintf(p, "38;2;%d;%d;%d", TC_R(f), TC_G(f), TC_B(f));
    return p + sprintf(p, "38;5;%u", (unsigned)f);
}
static char *spec_bg(Color b, char *p)
{
    if (b < 8) return p + sprintf(p, "%d", ANSI_FG[b] + 10);
    if (b < 16) return g_ice ? p + sprintf(p, "5;%d", ANSI_FG[b & 7] + 10) : p + sprintf(p, "48;5;%d", ANSI_FG[b & 7] - 30 + 8);
    if (TC_IS(b)) return p + sprintf(p, "48;2;%d;%d;%d", TC_R(b), TC_G(b), TC_B(b));
    return p + sprintf(p, "48;5;%u", (unsigned)b);
}
/* bold (bright DOS foreground) and blink (iCE bright background) would
 * also act on a 38;5 / 38;2 color: only change one side when neither is on */
static int sgr_flags(int64_t k) { Color f = KF(k), b = KB(k); return (f < 16 && (f & 8)) || (b >= 8 && b < 16 && g_ice); }

/* the shortest SGR from look `from` (-1 unknown) to look `to` */
static void sgr_to(int64_t from, int64_t to, char *buf)
{
    char *p = buf;
    if (classic(to) && from >= 0 && classic(from)) { sgr_delta((int)legacy(from), legacy(to), buf); return; }
    if (classic(to)) { sgr_full(legacy(to), buf); return; }
    if (from >= 0 && !sgr_flags(from) && !sgr_flags(to)) {     /* just the side that changed */
        p += sprintf(p, "\x1b[");
        if (KF(from) != KF(to)) { p = spec_fg(KF(to), p); *p++ = ';'; }
        if (KB(from) != KB(to)) { p = spec_bg(KB(to), p); *p++ = ';'; }
        if (p == buf + 2) { buf[0] = 0; return; }
        p[-1] = 'm'; *p = 0;
        return;
    }
    p += sprintf(p, "\x1b[0;");                     /* from a reset */
    p = spec_fg(KF(to), p); *p++ = ';';
    p = spec_bg(KB(to), p);
    strcpy(p, "m");
}

/* ------------------------------------------------------------------ */
/*  Pixel sprites                                                      */
/* ------------------------------------------------------------------ */
#define MAXBLIT 192
typedef struct {
    int dx, dy, w, h, sx, sy, mx, my;
    int c0, r0, c1, r1;                 /* the cells it covers (0-based, inclusive) */
    Cell snap[3][7];                    /* what was under it when registered */
} Blit;
static Blit g_new[MAXBLIT], g_shown[MAXBLIT];
static int  g_nnew = 0, g_nshown = 0, g_blit = 0, g_cw = 8, g_ch = 16;
static unsigned char g_sent[SCR_H][SCR_W];

void term_set_blit(int on, int cell_w, int cell_h)
{
    g_blit = on && cell_w > 0 && cell_h > 0;
    if (g_blit) { g_cw = cell_w; g_ch = cell_h; }
    scr_invalidate();
}
int term_blit_on(void) { return g_blit; }

void scr_blit(int dx, int dy, int w, int h, int sx, int sy, int mx, int my)
{
    Blit *b;
    int r, c;
    if (!g_blit || g_nnew >= MAXBLIT || w <= 0 || h <= 0) return;
    b = &g_new[g_nnew];
    b->dx = dx; b->dy = dy; b->w = w; b->h = h; b->sx = sx; b->sy = sy; b->mx = mx; b->my = my;
    b->c0 = dx / g_cw; b->r0 = dy / g_ch; b->c1 = (dx + w - 1) / g_cw; b->r1 = (dy + h - 1) / g_ch;
    if (b->c0 < 0 || b->r0 < 0 || b->c1 >= SCR_W || b->r1 >= SCR_H || b->c1 - b->c0 >= 7 || b->r1 - b->r0 >= 3) return;
    for (r = b->r0; r <= b->r1; r++) for (c = b->c0; c <= b->c1; c++) b->snap[r - b->r0][c - b->c0] = g_back[r][c];
    g_nnew++;
}

static int blit_same(const Blit *a, const Blit *b)
{
    return a->dx == b->dx && a->dy == b->dy && a->w == b->w && a->h == b->h && a->sx == b->sx && a->sy == b->sy && a->mx == b->mx && a->my == b->my;
}
static int blit_overlap(const Blit *a, const Blit *b)
{
    return a->dx < b->dx + b->w && b->dx < a->dx + a->w && a->dy < b->dy + b->h && b->dy < a->dy + a->h;
}
static int cell_same(const Cell *a, const Cell *b) { return a->ch == b->ch && a->fg == b->fg && a->bg == b->bg; }

static void paste(int sx, int sy, int w, int h, int dx, int dy, int mx, int my)
{
    char b[200];
    snprintf(b, sizeof b, "\x1b_SyncTERM:P;Paste;SX=%d;SY=%d;SW=%d;SH=%d;DX=%d;DY=%d;MBUF;MX=%d;MY=%d;B=1\x1b\\",
             sx, sy, w, h, dx, dy, mx, my);
    term_ctl(b);
}

/* before the text: cells under sprites that have gone get redrawn */
static void blit_before(void)
{
    int i, j, r, c;
    if (!g_blit) g_nnew = 0;
    for (i = 0; i < g_nshown; i++) {
        for (j = 0; j < g_nnew && !blit_same(&g_shown[i], &g_new[j]); j++) ;
        if (j < g_nnew) continue;
        for (r = g_shown[i].r0; r <= g_shown[i].r1; r++)
            for (c = g_shown[i].c0; c <= g_shown[i].c1; c++) g_front[r][c].key = -1;
    }
}

/* after the text: paste what's new, and what the text has just covered */
static int blit_after(void)
{
    unsigned char draw[MAXBLIT];
    int i, j, r, c, any = 0;
    for (i = 0; i < g_nnew; i++) {
        Blit *b = &g_new[i];
        draw[i] = 1;
        for (j = 0; j < g_nshown && !blit_same(b, &g_shown[j]); j++) ;
        if (j < g_nshown) {
            draw[i] = 0;
            for (r = b->r0; r <= b->r1 && !draw[i]; r++) for (c = b->c0; c <= b->c1; c++) if (g_sent[r][c]) { draw[i] = 1; break; }
        }
    }
    for (i = 0; i < g_nnew; i++)                    /* keep the stacking: later ones go back on top */
        if (draw[i]) for (j = i + 1; j < g_nnew; j++) if (!draw[j] && blit_overlap(&g_new[i], &g_new[j])) draw[j] = 1;
    for (i = 0; i < g_nnew; i++) {
        Blit *b = &g_new[i];
        int clean = 1;
        if (!draw[i]) continue;
        any = 1;
        for (r = b->r0; r <= b->r1; r++) for (c = b->c0; c <= b->c1; c++) if (!cell_same(&g_back[r][c], &b->snap[r - b->r0][c - b->c0])) clean = 0;
        if (clean) { paste(b->sx, b->sy, b->w, b->h, b->dx, b->dy, b->mx, b->my); continue; }
        for (r = b->r0; r <= b->r1; r++)                 /* covered in part: paste only the cells still its own */
            for (c = b->c0; c <= b->c1; c++) {
                int x0 = c * g_cw, y0 = r * g_ch, x1 = x0 + g_cw, y1 = y0 + g_ch;
                if (!cell_same(&g_back[r][c], &b->snap[r - b->r0][c - b->c0])) continue;
                if (x0 < b->dx) x0 = b->dx;
                if (y0 < b->dy) y0 = b->dy;
                if (x1 > b->dx + b->w) x1 = b->dx + b->w;
                if (y1 > b->dy + b->h) y1 = b->dy + b->h;
                if (x1 > x0 && y1 > y0)
                    paste(b->sx + x0 - b->dx, b->sy + y0 - b->dy, x1 - x0, y1 - y0, x0, y0, b->mx + x0 - b->dx, b->my + y0 - b->dy);
            }
    }
    memcpy(g_shown, g_new, sizeof g_new[0] * (size_t)g_nnew);
    g_nshown = g_nnew;
    return any;
}

typedef struct { int x, y, w, key; } Hot;
static Hot g_hot[32];
static int g_nhot = 0;
void term_hot_add(int x, int y, int w, int key)
{
    if (g_nhot < (int)(sizeof g_hot / sizeof g_hot[0]) && w > 0 && key) { Hot h = { x, y, w, key }; g_hot[g_nhot++] = h; }
}
void term_hot_clear_row(int y)
{
    int i, n = 0;
    for (i = 0; i < g_nhot; i++) if (g_hot[i].y != y) g_hot[n++] = g_hot[i];
    g_nhot = n;
}
int term_hot_on_row(int y)
{
    int i;
    for (i = 0; i < g_nhot; i++) if (g_hot[i].y == y) return 1;
    return 0;
}
int term_hot_at(int x, int y)
{
    int i;
    for (i = g_nhot - 1; i >= 0; i--) if (y == g_hot[i].y && x >= g_hot[i].x && x < g_hot[i].x + g_hot[i].w) return g_hot[i].key;
    return 0;
}

void scr_clear(uint8_t attr)
{
    int x, y;
    g_nhot = 0;
    g_nnew = 0;
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++) { g_back[y][x].ch = ' '; g_back[y][x].fg = attr & 15; g_back[y][x].bg = attr >> 4; }
}

void scr_putc(int x, int y, unsigned char c, uint8_t attr) { scr_putc2(x, y, c, attr & 15, attr >> 4); }

void scr_putc2(int x, int y, unsigned char c, Color fg, Color bg)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return;
    if (x == SCR_W && y == SCR_H) return;             /* writing here scrolls the screen */
    /* The CP437 glyphs below 32 that terminals draw (hearts, diamonds,
     * arrows, triangles) are kept; anything a terminal might act on is not:
     * NUL BEL BS HT LF VT FF CR SO SI (ANSI music) SUB ESC, DEL, 255. */
    if (c == 0 || (c >= 0x07 && c <= 0x0F) || c == 0x1A || c == 0x1B || c == 127 || c == 255) c = ' ';
    g_back[y - 1][x - 1].ch = c;
    g_back[y - 1][x - 1].fg = fg;
    g_back[y - 1][x - 1].bg = bg;
}

void scr_put2(int x, int y, const char *s, Color fg, Color bg)
{
    for (; *s; s++, x++) scr_putc2(x, y, (unsigned char)*s, fg, bg);
}

void scr_fill2(int x, int y, int w, int h, unsigned char c, Color fg, Color bg)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) scr_putc2(x + i, y + j, c, fg, bg);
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
    Cell *c;
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return 7;
    c = &g_back[y - 1][x - 1];
    return (uint8_t)(term_dos_of(term_x256_of(c->fg)) | (term_dos_of(term_x256_of(c->bg)) << 4));
}
unsigned char scr_char(int x, int y)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return ' ';
    return g_back[y - 1][x - 1].ch;
}

void scr_invalidate(void) { g_front_valid = 0; t_attr = -1; t_x = t_y = -1; }

void scr_flush(void)
{
    int x, y, cx = t_x, cy = t_y;
    int64_t cur = t_attr;
    char esc[80];
    size_t start;
    if (g_sync) out_str("\x1b[?2026h");               /* the frame appears all at once */
    start = g_outlen;
    memset(g_sent, 0, sizeof g_sent);
    blit_before();
    if (!g_front_valid) {
        out_str("\x1b[0m\x1b[2J\x1b[H");
        cur = 7; cx = 0; cy = 0;
        for (y = 0; y < SCR_H; y++) for (x = 0; x < SCR_W; x++) { g_front[y][x].ch = ' '; g_front[y][x].key = -1; }
        g_front_valid = 1;
    }
    for (y = 0; y < SCR_H; y++) {
        for (x = 0; x < SCR_W; x++) {
            Cell b = g_back[y][x];
            Shown f = g_front[y][x];
            int64_t bs = look(b.fg, b.bg);
            if (x == SCR_W - 1 && y == SCR_H - 1) continue;
            if (b.ch == f.ch && bs == f.key) continue;
            /* re-sending a short run of unchanged cells beats a cursor jump,
             * as long as they need no color change */
            if (cy == y && cx < x && x - cx <= 4) {
                int k, ok = 1;
                for (k = cx; k < x; k++) {
                    Cell c = g_back[y][k];
                    int64_t ck = look(c.fg, c.bg);
                    if (ck != cur && !(c.ch == ' ' && cur >= 0 && KB(ck) == KB(cur))) { ok = 0; break; }
                }
                if (ok) { for (k = cx; k < x; k++) out_raw((const char *)&g_back[y][k].ch, 1); cx = x; }
            }
            if (cy == y && cx < x) { sprintf(esc, x - cx == 1 ? "\x1b[C" : "\x1b[%dC", x - cx); out_str(esc); }
            else if (cy != y || cx != x) { sprintf(esc, "\x1b[%d;%dH", y + 1, x + 1); out_str(esc); }
            if (bs != cur) {
                /* the same look without a color change when possible */
                if (b.ch == ' ' && cur >= 0 && KB(bs) == KB(cur)) ;
                else if (b.ch == 0xDB && cur >= 0 && KF(bs) == KF(cur)) ;
                else { sgr_to(cur, bs, esc); out_str(esc); cur = bs; }
            }
            out_raw((const char *)&b.ch, 1);
            g_sent[y][x] = 1;
            g_front[y][x].ch = b.ch;
            g_front[y][x].key = bs;
            cx = x + 1; cy = y;
            if (cx >= SCR_W) { cx = -1; cy = -1; }
        }
    }
    t_attr = cur; t_x = cx; t_y = cy;
    {
        int text = g_outlen != start;
        int pasted = (g_nnew || g_nshown) ? blit_after() : 0;   /* term_ctl sends the text first */
        if (g_sync) {
            if (!text && !pasted) g_outlen = start - 8;   /* nothing changed: drop the empty BSU */
            else out_str("\x1b[?2026l");
        }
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
    } else if (final == 'c' && priv == '>') {
        g_caps.da2 = 1;
        g_caps.da2_kind = (int)v[0];
        g_caps.da2_ver = nv > 1 ? (int)v[1] : 0;
    } else if (final == 'c' && priv == '<' && nv >= 1 && v[0] == 0) {
        g_caps.ctda = 1;
        for (i = 1; i < nv; i++) {
            if (v[i] == 2) g_caps.ice_ok = 1;
            if (v[i] == 3) g_caps.pal = 1;
            if (v[i] == 4) g_caps.pixels = 1;
            if (v[i] == 6) g_caps.ext_pal = 1;
            if (v[i] == 7) g_caps.mouse_ok = 1;
            if (v[i] == 9) g_caps.pads = 1;
        }
    } else if (final == 'n' && priv == '=' && nv >= 3 && v[0] == 3) {     /* CSI = 3 ; height ; width n: the cell size; CSI 6 t knows better */
        if (!g_caps.cell_h) { g_caps.cell_h = (int)v[1]; g_caps.cell_w = (int)v[2]; }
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
        /* APC / OSC / DCS / PM / SOS reply: read to ST (ESC \) or BEL.  Two
         * name the terminal: APC SyncTERM:VER;<version> and XTVERSION's
         * DCS >|<name>; anything else is dropped. */
        int prev = 0, k, kind = c, n = 0;
        char s[1024];
        for (k = 0; k < 65536; k++) {
            c = rd(SEQ_BYTE_MS);
            if (c < 0 || (c & 0x1000)) break;
            if (c == 7 || (prev == 27 && c == '\\')) break;
            if (c != 27 && n < (int)sizeof s - 1) s[n++] = (char)c;
            prev = c;
        }
        s[n] = 0;
        if (kind == '_' && !strncmp(s, "SyncTERM:C;L\n", 13)) {     /* a cache listing: keep the names */
            const char *p = s + 13;
            int o = 0;
            while (*p && o < (int)sizeof g_caps.cache - 2) {
                while (*p && *p != '\t' && *p != '\n' && o < (int)sizeof g_caps.cache - 2) g_caps.cache[o++] = *p++;
                while (*p && *p != '\n') p++;
                if (*p == '\n') { p++; g_caps.cache[o++] = '\n'; }
            }
            g_caps.cache[o] = 0;
            g_caps.cache_replies++;
            return KEY_NONE;
        }
        {
            const char *name = kind == '_' && !strncmp(s, "SyncTERM:VER;", 13) ? s + 13
                             : kind == 'P' && !strncmp(s, ">|", 2) ? s + 2 : NULL;
            if (name) {
                int i, o = 0;
                for (i = 0; name[i] && o < (int)sizeof g_caps.ident - 1; i++)
                    if (name[i] >= 32 && name[i] < 127) g_caps.ident[o++] = name[i];
                g_caps.ident[o] = 0;
            }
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
    if (priv == '=' && !interm && c == 'J') { pad_report(v, nv); return KEY_NONE; }     /* a gamepad */
    if (priv == '=' && interm == '$' && c == 'y' && v[0] == 6) { g_pad_quiet = 1; return KEY_NONE; }
    if (priv && (c == 'c' || c == 'n')) { da_reply(priv, v, nv, c); return KEY_NONE; }
    if (!priv && !interm && c == 't' && nv >= 3 && v[0] == 6) {    /* CSI 6 ; height ; width t: the cell size */
        g_caps.cell_h = (int)v[1]; g_caps.cell_w = (int)v[2];
        return KEY_NONE;
    }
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

static int read_key(int wait_ms, int *pad)
{
    uint64_t end = term_now() + (uint64_t)(wait_ms < 0 ? 0 : wait_ms);
    for (;;) {
        int c, left = (int)((int64_t)(end - term_now()));
        if (!term_online()) return KEY_HANGUP;
        if ((c = pad_key()) != 0) { *pad = 1; return c; }
        c = rd(left > 0 ? (left > 250 ? 250 : left) : 0);
        if (c < 0) { if (left <= 0) return KEY_NONE; continue; }
        if (c & 0x1000) { int k = ext_key(c & 0xFF); g_last_cr = 0; if (k) return k; continue; }
        if (c == 27) {
            int k = escape_sequence();
            g_last_cr = 0;
            if (k == KEY_MOUSE && g_mouse.press && g_mouse.button == 0) {   /* a click on a footer key */
                int h = term_hot_at(g_mouse.x, g_mouse.y);
                if (h) return pad_letter(h);
            }
            if (k) return k;
            continue;
        }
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

int term_key(int wait_ms)
{
    int pad = 0, k = read_key(wait_ms, &pad);
    if (!pad && k != KEY_NONE && k != KEY_HANGUP && !(k == KEY_MOUSE && !g_mouse.press)) pad_keyboard();
    return k;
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
volatile sig_atomic_t g_term_hangup;       /* set by main.c's signal handler */
int term_online(void) { return !g_term_hangup && (od_control.baud == 0 || od_carrier()); }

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
