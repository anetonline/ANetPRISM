/* ANetPRISM -- shared screen pieces.  See ui.h. */
#include "ui.h"
#include "term.h"
#include "fx.h"
#include "chat.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

/* ------------------------------------------------------------------ */
void ui_header(const char *left, const char *right, uint8_t accent)
{
    static const uint8_t PRISM_COLS[5] = { LRED, YELLOW, LGREEN, LCYAN, LMAGENTA };
    const char *word = "ANetPRISM";
    int i;
    scr_fill(1, 1, 80, 1, ' ', ATTR(WHITE, BLUE));
    scr_put(2, 1, "\xDE", ATTR(BLUE, BLACK));
    for (i = 0; word[i]; i++) scr_putc(3 + i, 1, (unsigned char)word[i], ATTR(i < 4 ? WHITE : PRISM_COLS[(i - 4) % 5], BLUE));
    scr_putc(13, 1, 0xB3, ATTR(LBLUE, BLUE));
    if (left) scr_put(15, 1, left, ATTR(accent, BLUE));
    if (right) scr_put(79 - (int)strlen(right), 1, right, ATTR(LCYAN, BLUE));
}

void ui_footer(const char *keys)
{
    /* "~K label": a character after '~' is a key, shown bright */
    int x = 2, bright = 0;
    const char *p;
    scr_fill(1, 24, 79, 1, ' ', ATTR(GRAY, BLACK));
    for (p = keys; *p && x < 80; p++) {
        if (*p == '~') { bright = 1; continue; }
        scr_putc(x++, 24, (unsigned char)*p, bright ? ATTR(YELLOW, BLACK) : ATTR(DGRAY, BLACK));
        bright = 0;
    }
}

void ui_bar(int x, int y, int w, long val, long max, uint8_t full, uint8_t empty)
{
    int i, fill2;
    if (max < 1) max = 1;
    if (val < 0) val = 0;
    if (val > max) val = max;
    fill2 = (int)((val * w * 2 + max - 1) / max);          /* half cells */
    for (i = 0; i < w; i++) {
        int f = fill2 - i * 2;
        if (f >= 2) scr_putc(x + i, y, 0xDB, ATTR(full, BLACK));
        else if (f == 1) scr_putc(x + i, y, 0xDD, ATTR(full, empty));
        else scr_putc(x + i, y, 0xB0, ATTR(empty, BLACK));
    }
}

static const int *g_ticker_flag;
void ui_ticker_enable(const int *flag) { g_ticker_flag = flag; }

void ui_ticker(int y)
{
    char line[96];
    if (g_ticker_flag && !*g_ticker_flag) return;
    if (!chat_ticker(line, sizeof line)) return;
    scr_fill(1, y, 80, 1, ' ', ATTR(GRAY, BLACK));
    scr_put(1, y, "\xAF", ATTR(LMAGENTA, BLACK));
    line[77] = 0;
    scr_put(3, y, line, ATTR(GRAY, BLACK));
}

/* ------------------------------------------------------------------ */
typedef struct { int x, y, ttl; uint8_t at; char s[24]; } Pop;
static Pop g_pops[12];

void ui_pop(int x, int y, uint8_t attr, const char *fmt, ...)
{
    int i, best = 0;
    va_list ap;
    for (i = 0; i < 12; i++) { if (g_pops[i].ttl <= 0) { best = i; break; } if (g_pops[i].ttl < g_pops[best].ttl) best = i; }
    va_start(ap, fmt);
    vsnprintf(g_pops[best].s, sizeof g_pops[best].s, fmt, ap);
    va_end(ap);
    g_pops[best].x = x; g_pops[best].y = y; g_pops[best].at = attr; g_pops[best].ttl = 14;
}

void ui_pops_draw(void)
{
    int i;
    for (i = 0; i < 12; i++) {
        Pop *p = &g_pops[i];
        int rise;
        uint8_t at;
        if (p->ttl <= 0) continue;
        rise = (14 - p->ttl) / 4;
        at = p->ttl < 4 ? ATTR(DGRAY, BLACK) : p->at;
        scr_put(p->x, p->y - rise, p->s, at);
        p->ttl--;
    }
}

void ui_pops_clear(void) { memset(g_pops, 0, sizeof g_pops); }

/* ------------------------------------------------------------------ */
typedef struct { int x, y, w, id; } Button;
static Button g_btn[48];
static int g_nbtn = 0;

void ui_buttons_reset(void) { g_nbtn = 0; }
void ui_button(int x, int y, int w, int id)
{
    if (g_nbtn < 48) { g_btn[g_nbtn].x = x; g_btn[g_nbtn].y = y; g_btn[g_nbtn].w = w; g_btn[g_nbtn].id = id; g_nbtn++; }
}
int ui_button_at(int x, int y)
{
    int i;
    for (i = g_nbtn - 1; i >= 0; i--)
        if (y == g_btn[i].y && x >= g_btn[i].x && x < g_btn[i].x + g_btn[i].w) return g_btn[i].id;
    return -1;
}

/* ------------------------------------------------------------------ */
int ui_ticks(uint64_t *next, int period_ms)
{
    uint64_t now = term_now();
    int n = 0;
    if (*next == 0) { *next = now + (uint64_t)period_ms; return 0; }
    while (now >= *next && n < 8) { *next += (uint64_t)period_ms; n++; }
    if (now >= *next) *next = now + (uint64_t)period_ms;     /* fell far behind: resync */
    return n;
}

int ui_tick_left(const uint64_t *next, int period_ms)
{
    uint64_t now = term_now();
    if (*next == 0) return period_ms;
    if (now >= *next) return 0;
    return *next - now > (uint64_t)period_ms ? period_ms : (int)(*next - now);
}

/* ------------------------------------------------------------------ */
int ui_wait(int ms)
{
    uint64_t end = term_now() + (uint64_t)ms;
    for (;;) {
        int k;
        int64_t left = (int64_t)(end - term_now());
        if (ms >= 0 && left <= 0) return KEY_NONE;
        k = term_key(ms < 0 || left > 200 ? 200 : (int)left);
        fx_poll();
        if (k == KEY_MOUSE && !(g_mouse.press || g_mouse.wheel)) continue;   /* motion, releases */
        if (k != KEY_NONE) return k;
    }
}

int ui_dialog(const char *title, const char *const *lines, int nlines, uint8_t accent, int ask, int wait_ms)
{
    int i, w = (int)strlen(title) + 8, h, x, y, k;
    for (i = 0; i < nlines; i++) if ((int)strlen(lines[i]) + 6 > w) w = (int)strlen(lines[i]) + 6;
    if (w > 76) w = 76;
    h = nlines + (ask ? 6 : 4);
    x = (80 - w) / 2 + 1;
    y = (24 - h) / 2 + 1;
    scr_fill(x + 1, y + 1, w, h, ' ', ATTR(BLACK, BLACK));             /* drop shadow */
    scr_fill(x, y, w, h, ' ', ATTR(WHITE, BLUE));
    scr_dbox(x, y, w, h, ATTR(accent, BLUE), title);
    for (i = 0; i < nlines; i++) { char t[80]; snprintf(t, sizeof t, "%.*s", w - 4, lines[i]); scr_put(x + 3, y + 2 + i, t, ATTR(WHITE, BLUE)); }
    ui_buttons_reset();
    if (ask) {
        int bx = x + w / 2 - 10;
        scr_put(bx, y + h - 3, "  [Y]es  ", ATTR(BLACK, GREEN));
        scr_put(bx + 12, y + h - 3, "  [N]o  ", ATTR(WHITE, RED));
        ui_button(bx, y + h - 3, 9, 'Y');
        ui_button(bx + 12, y + h - 3, 8, 'N');
    }
    scr_flush();
    for (;;) {
        k = ui_wait(wait_ms);
        if (k == KEY_MOUSE) {
            int id = ui_button_at(g_mouse.x, g_mouse.y);
            if (ask) { if (id >= 0) return id; continue; }
            return KEY_ENTER;
        }
        if (!ask) return k;
        if (k == KEY_HANGUP) return 'N';
        k = toupper(k);
        if (k == 'Y' || k == 'N') return k;
        if (k == KEY_ESC) return 'N';
    }
}

int ui_confirm(const char *question)
{
    const char *l[1];
    l[0] = question;
    return ui_dialog("Are you sure?", l, 1, YELLOW, 1, -1) == 'Y';
}

void ui_text_input(int x, int y, int w, char *buf, int cap, uint8_t attr)
{
    int n = (int)strlen(buf), start = n > w - 1 ? n - (w - 1) : 0;
    (void)cap;
    scr_fill(x, y, w, 1, ' ', attr);
    scr_put(x, y, buf + start, attr);
    scr_putc(x + n - start, y, 0xDB, ATTR(YELLOW, (attr >> 4) & 7));
}

void ui_wrap(int x, int y, int w, const char *text, uint8_t attr, int max_rows)
{
    char line[100];
    const char *p = text;
    int row = 0;
    while (*p && row < max_rows) {
        int n = 0, last_space = -1;
        while (p[n] && p[n] != '\n' && n < w) { if (p[n] == ' ') last_space = n; n++; }
        if (p[n] && p[n] != '\n' && last_space > 0) n = last_space;
        snprintf(line, sizeof line, "%.*s", n, p);
        scr_put(x, y + row, line, attr);
        p += n;
        while (*p == ' ') p++;
        if (*p == '\n') p++;
        row++;
    }
}

void ui_comma(long v, char *out, int n)
{
    char t[32];
    int len, i, j = 0, neg = v < 0;
    snprintf(t, sizeof t, "%ld", neg ? -v : v);
    len = (int)strlen(t);
    if (neg && j < n - 1) out[j++] = '-';
    for (i = 0; i < len && j < n - 1; i++) {
        if (i && (len - i) % 3 == 0 && j < n - 1) out[j++] = ',';
        out[j++] = t[i];
    }
    out[j] = 0;
}
