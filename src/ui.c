/* ANetPRISM -- shared screen pieces.  See ui.h. */
#include "ui.h"
#include "pad.h"
#include "term.h"
#include "fx.h"
#include "chat.h"
#include "pal.h"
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
    if (term_256()) {                     /* a deep blue bar, fading to the right */
        Color bg[81];
        for (i = 1; i <= 80; i++)
            bg[i] = term_24bit() ? pal_mix(TC(36, 52, 175), TC(6, 8, 40), (i - 1) * 256 / 79)
                                 : (Color)(i < 14 ? 20 : i < 34 ? 19 : i < 58 ? 18 : 17);
        for (i = 1; i <= 80; i++) scr_putc2(i, 1, ' ', WHITE, bg[i]);
        scr_putc2(2, 1, 0xDE, 20, BLACK);
        for (i = 0; word[i]; i++)
            scr_putc2(3 + i, 1, (unsigned char)word[i], i < 4 ? 231 : term_24bit() ? pal_hsv((i - 4) * 62, 190, 255) : PAL_HUE[(i - 4) * 4], bg[3 + i]);
        scr_putc2(13, 1, 0xB3, 69, bg[13]);
        for (i = 0; left && left[i] && 15 + i <= 80; i++) scr_putc2(15 + i, 1, (unsigned char)left[i], accent, bg[15 + i]);
        if (right) for (i = 0; right[i]; i++) { int x = 79 - (int)strlen(right) + i; if (x >= 1 && x <= 80) scr_putc2(x, 1, (unsigned char)right[i], 123, bg[x]); }
        return;
    }
    scr_fill(1, 1, 80, 1, ' ', ATTR(WHITE, BLUE));
    scr_put(2, 1, "\xDE", ATTR(BLUE, BLACK));
    for (i = 0; word[i]; i++) scr_putc(3 + i, 1, (unsigned char)word[i], ATTR(i < 4 ? WHITE : PRISM_COLS[(i - 4) % 5], BLUE));
    scr_putc(13, 1, 0xB3, ATTR(LBLUE, BLUE));
    if (left) scr_put(15, 1, left, ATTR(accent, BLUE));
    if (right) scr_put(79 - (int)strlen(right), 1, right, ATTR(LCYAN, BLUE));
}

/* a footer key's name ("Q", "Left", "PgUp") as the key it stands for */
static int footer_key(const char *n, int len)
{
    static const struct { const char *name; int key; } K[] = {
        { "Left", KEY_LEFT }, { "Right", KEY_RIGHT }, { "Up", KEY_UP }, { "Down", KEY_DOWN },
        { "Enter", KEY_ENTER }, { "Esc", KEY_ESC }, { "PgUp", KEY_PGUP }, { "PgDn", KEY_PGDN }, { "Tab", KEY_TAB },
    };
    size_t i;
    if (len == 1) return (unsigned char)n[0];
    for (i = 0; i < sizeof K / sizeof K[0]; i++) if ((int)strlen(K[i].name) == len && !strncmp(K[i].name, n, (size_t)len)) return K[i].key;
    return 0;                                   /* "/help" and such: shown, not clickable */
}

static char g_footer[160];                      /* the last footer, for hover repaints */
static int  g_footer_hot = 0;                   /* the key lit under the pointer, 0 none */

void ui_footer(const char *keys)
{
    /* "~K label": a character after '~' is a key, shown bright.  Each key
     * and its label (up to the next key or a double space) can be clicked;
     * with hover reports the one under the pointer lights up. */
    char ch[80];
    int br[80], len = 0, i;
    const char *p;
    if (keys != g_footer) snprintf(g_footer, sizeof g_footer, "%s", keys);
    g_footer_hot = 0;
    term_hot_clear_row(24);
    scr_fill(1, 24, 79, 1, ' ', ATTR(GRAY, BLACK));
    for (p = keys; *p && len < 78; p++) {
        if (*p == '~' && p[1]) { p++; ch[len] = *p; br[len++] = 1; }
        else { ch[len] = *p; br[len++] = 0; }
    }
    for (i = 0; i < len; i++) scr_putc(2 + i, 24, (unsigned char)ch[i], br[i] ? ATTR(YELLOW, BLACK) : ATTR(DGRAY, BLACK));
    for (i = 0; i < len; ) {
        int j = i, k, key, end;
        if (!br[i]) { i++; continue; }
        while (j < len && br[j]) j++;           /* the key's name: a run of bright characters */
        key = footer_key(ch + i, j - i);
        for (k = j; k < len && !br[k] && !(ch[k] == ' ' && k + 1 < len && ch[k + 1] == ' '); k++) ;
        end = k;
        while (end > i && ch[end - 1] == ' ') end--;
        if (key) {
            term_hot_add(2 + i, 24, end - i, key);
            if (fx_hover_on() && g_mouse.y == 24 && g_mouse.x >= 2 + i && g_mouse.x < 2 + end) {
                int m;
                g_footer_hot = key;
                for (m = i; m < end; m++)
                    scr_putc2(2 + m, 24, (unsigned char)ch[m], br[m] ? (term_24bit() ? TC(255, 236, 120) : YELLOW) : WHITE,
                              term_24bit() ? TC(32, 48, 130) : BLUE);
            }
        }
        i = k > j ? k : j;
    }
}

void ui_bar(int x, int y, int w, long val, long max, uint8_t full, uint8_t empty)
{
    int i, fill2;
    if (max < 1) max = 1;
    if (val < 0) val = 0;
    if (val > max) val = max;
    fill2 = (int)((val * w * 2 + max - 1) / max);          /* half cells */
    if (term_256()) {                     /* the filled part brightens toward its end */
        const uint8_t *ramp = pal_ramp_of(full);
        if (term_24bit()) {               /* a smooth fill, a lit edge, a dim track */
            Color base = pal_rgb(full);
            for (i = 0; i < w; i++) {
                int f = fill2 - i * 2;
                Color c = pal_light(base, w > 1 ? -110 + i * 150 / (w - 1) : 0);
                if (f >= 2) scr_putc2(x + i, y, 0xDB, c, BLACK);
                else if (f == 1) scr_putc2(x + i, y, 0xDD, pal_light(c, 90), pal_light(base, -200));
                else scr_putc2(x + i, y, 0xDB, pal_light(base, -205), BLACK);
            }
            return;
        }
        for (i = 0; i < w; i++) {
            int f = fill2 - i * 2;
            uint8_t c = full == WHITE ? 231 : ramp[w > 1 ? 3 + (i * 2) / (w - 1) : 5];
            if (f >= 2) scr_putc2(x + i, y, 0xDB, c, BLACK);
            else if (f == 1) scr_putc2(x + i, y, 0xDD, c, ramp[0]);
            else scr_putc2(x + i, y, 0xB0, ramp[1], BLACK);
        }
        return;
    }
    for (i = 0; i < w; i++) {
        int f = fill2 - i * 2;
        if (f >= 2) scr_putc(x + i, y, 0xDB, ATTR(full, BLACK));
        else if (f == 1) scr_putc(x + i, y, 0xDD, ATTR(full, empty));
        else scr_putc(x + i, y, 0xB0, ATTR(empty, BLACK));
    }
}

static int *g_color_pref;
void ui_color_enable(int *pref)
{
    g_color_pref = pref;
    if (*pref < COLOR_AUTO || *pref >= NCOLOR_PREFS) *pref = COLOR_AUTO;
    fx_set_color(*pref);
}

const char *ui_color_name(int pref)
{
    if (pref == COLOR_16) return "16 colors";
    if (pref == COLOR_256) return "256 colors";
    if (pref == COLOR_24BIT) return "24-bit color";
    if (pref == COLOR_HD) return "PRISM HD";
    return fx_can_hd() ? "Auto (PRISM HD)" : fx_can_24bit() ? "Auto (24-bit color)" : fx_can_256() ? "Auto (256 colors)" : "Auto (16 colors)";
}

/* V: 16 -> 256 -> 24-bit -> HD (where SyncTERM can) -> 16 */
void ui_color_toggle(void)
{
    int to = fx_hd_on() ? COLOR_16 : term_24bit() ? (fx_can_hd() ? COLOR_HD : COLOR_16) : term_256() ? COLOR_24BIT : COLOR_256;
    int untested = (to == COLOR_256 && !fx_can_256()) || (to == COLOR_24BIT && !fx_can_24bit());
    int was_24 = term_24bit();
    if (g_color_pref) *g_color_pref = to;
    fx_set_color(to);
    fx_sfx(SFX_CLICK, 0);
    if (was_24 && to == COLOR_16 && fx_hd_why_not()) {     /* HD would have been next: say what it needs */
        ui_pops_clear();
        ui_pop_note(8, 22, ATTR(YELLOW, BLACK), "  %s  ", fx_hd_why_not());
        return;
    }
    ui_pop(untested ? 22 : 28, 22, ATTR(untested ? YELLOW : LCYAN, BLACK), "%s%s",
           to == COLOR_HD ? "PRISM HD" : to == COLOR_24BIT ? "24-bit PRISM" : to == COLOR_256 ? "256-color PRISM" : "16 colors",
           untested ? " (untested here)" : "");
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
typedef struct { int x, y, ttl; uint8_t at; char s[80]; } Pop;
static Pop g_pops[12];
#define POP_TTL 14
#define NOTE_TTL 60                      /* one to read: it waits before it rises and fades */

static void pop_add(int x, int y, uint8_t attr, int ttl, const char *fmt, va_list ap)
{
    int i, best = 0;
    for (i = 0; i < 12; i++) { if (g_pops[i].ttl <= 0) { best = i; break; } if (g_pops[i].ttl < g_pops[best].ttl) best = i; }
    vsnprintf(g_pops[best].s, sizeof g_pops[best].s, fmt, ap);
    g_pops[best].x = x; g_pops[best].y = y; g_pops[best].at = attr; g_pops[best].ttl = ttl;
}

void ui_pop(int x, int y, uint8_t attr, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    pop_add(x, y, attr, POP_TTL, fmt, ap);
    va_end(ap);
}

void ui_pop_note(int x, int y, uint8_t attr, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    pop_add(x, y, attr, NOTE_TTL, fmt, ap);
    va_end(ap);
}

void ui_pops_draw(void)
{
    int i;
    for (i = 0; i < 12; i++) {
        Pop *p = &g_pops[i];
        int rise;
        uint8_t at;
        if (p->ttl <= 0) continue;
        rise = p->ttl < POP_TTL ? (POP_TTL - p->ttl) / 4 : 0;
        at = p->ttl < 4 ? ATTR(DGRAY, BLACK) : p->at;
        if (term_24bit() && p->ttl < 8) scr_put2(p->x, p->y - rise, p->s, pal_mix(TC(0, 0, 0), pal_rgb(p->at & 15), p->ttl * 32), BLACK);
        else if (term_256() && p->ttl < 6) scr_put2(p->x, p->y - rise, p->s, XGRAY(3 + p->ttl * 3), BLACK);   /* a smooth fade */
        else scr_put(p->x, p->y - rise, p->s, at);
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
        if (k == KEY_MOUSE && g_mouse.motion && g_footer[0] && fx_hover_on() && term_hot_on_row(24)) {   /* this screen's own footer */
            int h = g_mouse.y == 24 ? term_hot_at(g_mouse.x, 24) : 0;
            if (h != g_footer_hot) { ui_footer(g_footer); scr_flush(); }   /* light the footer key under the pointer */
        }
        if (k == KEY_MOUSE && !(g_mouse.press || g_mouse.wheel)) continue;   /* motion, releases */
        if (k != KEY_NONE) return k;
    }
}

int g_ui_pad_keys = 0;                    /* the next dialog has its own gamepad buttons (pad_play_keys) */
int ui_dialog(const char *title, const char *const *lines, int nlines, uint8_t accent, int ask, int wait_ms)
{
    int i, w = (int)strlen(title) + 8, h, x, y, k, pad = pad_present();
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
        scr_put(bx, y + h - 3, pad ? "  A: Yes " : "  [Y]es  ", ATTR(BLACK, GREEN));
        scr_put(bx + 12, y + h - 3, pad ? "  B: No " : "  [N]o  ", ATTR(WHITE, RED));
        ui_button(bx, y + h - 3, 9, 'Y');
        ui_button(bx + 12, y + h - 3, 8, 'N');
    }
    scr_flush();
    for (;;) {
        { int was = pad_mode(ask ? PAD_ASK : g_ui_pad_keys ? PAD_PLAY : PAD_MENU); k = ui_wait(wait_ms); pad_mode(was); }
        if (k == KEY_MOUSE) {
            int id = ui_button_at(g_mouse.x, g_mouse.y);
            if (ask) { if (id >= 0) return id; continue; }
            return KEY_ENTER;
        }
        if (!ask) return k;
        if (k == KEY_HANGUP) return 'N';
        k = toupper(k);
        if (pad && k == 'A') k = 'Y';                 /* the button's letter, typed */
        if (pad && k == 'B') k = 'N';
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
