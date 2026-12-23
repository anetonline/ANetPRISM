/* ANetPRISM -- pixel layer (from ANetFLIGHT).  See gfx.h. */
#include "gfx.h"
#include "term.h"
#include <string.h>
#include <stdlib.h>

Color g_px[PX_H][PX_W];
static int g_ice_px = 0;

void gfx_clear(Color c)
{
    int x, y;
    for (y = 0; y < PX_H; y++) for (x = 0; x < PX_W; x++) g_px[y][x] = c;
}

void gfx_plot(int x, int y, Color c)
{
    if (x >= 0 && x < PX_W && y >= 0 && y < PX_H && c != PX_NONE) g_px[y][x] = c;
}

Color gfx_get(int x, int y)
{
    if (x >= 0 && x < PX_W && y >= 0 && y < PX_H) return g_px[y][x];
    return 0;
}

void gfx_hline(int y, int x0, int x1, Color c)
{
    if (y < 0 || y >= PX_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= PX_W) x1 = PX_W - 1;
    if (x0 > x1) return;
    for (; x0 <= x1; x0++) g_px[y][x0] = c;
}

void gfx_rect(int x, int y, int w, int h, Color c)
{
    int j;
    for (j = 0; j < h; j++) gfx_hline(y + j, x, x + w - 1, c);
}

void gfx_line(int x0, int y0, int x1, int y1, Color c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        int e2;
        gfx_plot(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* filled triangle: scanlines between the edges */
void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, Color c)
{
    int y, t;
#define SWAP(a, b) (t = (a), (a) = (b), (b) = t)
    if (y1 < y0) { SWAP(x0, x1); SWAP(y0, y1); }
    if (y2 < y0) { SWAP(x0, x2); SWAP(y0, y2); }
    if (y2 < y1) { SWAP(x1, x2); SWAP(y1, y2); }
#undef SWAP
    for (y = y0; y <= y2; y++) {
        double xa, xb;
        if (y2 == y0) { xa = x0; xb = x2; }
        else xa = x0 + (double)(x2 - x0) * (y - y0) / (y2 - y0);
        if (y < y1) xb = (y1 == y0) ? x1 : x0 + (double)(x1 - x0) * (y - y0) / (y1 - y0);
        else xb = (y2 == y1) ? x1 : x1 + (double)(x2 - x1) * (y - y1) / (y2 - y1);
        if (xa > xb) { double s = xa; xa = xb; xb = s; }
        gfx_hline(y, (int)(xa + 0.5), (int)(xb + 0.5), c);
    }
}

/* Two pixels per cell.  Without iCE color a cell's background can only be
 * one of the 8 dark colors, so a bright lower pixel goes in the foreground
 * of a lower half block instead.  When both are bright (and iCE is off) the
 * cell shows the thinner feature: the pixel unlike its neighbour outside
 * the cell, so an edge moves half a pixel rather than a new color appearing. */
static void resolve_cell(int x, int r, int col, int row)
{
    Color tc = g_px[r * 2][x], bc = g_px[r * 2 + 1][x];
    uint8_t t, b;
    if (term_256()) {                          /* any color in either half (term.c fits it to the depth) */
        if (term_x256_of(tc) == term_x256_of(bc) && !term_24bit()) tc = bc;
        if (tc == bc) scr_putc2(col, row, ' ', GRAY, tc);
        else scr_putc2(col, row, 0xDF, tc, bc);
        return;
    }
    t = term_dos_of(term_x256_of(tc)); b = term_dos_of(term_x256_of(bc));   /* the nearest DOS colors */
    if (t == b) {
        if (t < 8 || g_ice_px) scr_putc(col, row, ' ', ATTR(GRAY, t));
        else scr_putc(col, row, 0xDB, ATTR(t, BLACK));
    } else if (b < 8 || g_ice_px) {
        scr_putc(col, row, 0xDF, ATTR(t, b));
    } else if (t < 8) {
        scr_putc(col, row, 0xDC, ATTR(b, t));
    } else {
        uint8_t above = r > 0 ? term_dos_of(term_x256_of(g_px[r * 2 - 1][x])) : t;
        uint8_t below = r * 2 + 2 < PX_H ? term_dos_of(term_x256_of(g_px[r * 2 + 2][x])) : b;
        uint8_t keep = (t != above && b == below) ? t : (b != below && t == above) ? b : t;
        scr_putc(col, row, 0xDB, ATTR(keep, BLACK));
    }
}

void gfx_resolve_rect(int px, int py, int cols, int rows, int col, int row)
{
    int i, j;
    g_ice_px = 0;
    {
        extern int fx_ice_on(void);
        g_ice_px = fx_ice_on();
    }
    for (j = 0; j < rows; j++) {
        int r = py / 2 + j;
        if (r < 0 || r >= PX_H / 2) continue;
        for (i = 0; i < cols; i++) {
            int x = px + i;
            if (x < 0 || x >= PX_W) continue;
            resolve_cell(x, r, col + i, row + j);
        }
    }
}

void gfx_resolve_all(void) { gfx_resolve_rect(0, 0, PX_W, PX_H / 2, 1, 1); }

/* ------------------------------------------------------------------ */
/*  Sprites                                                            */
/* ------------------------------------------------------------------ */
static int hexval(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

void gfx_sprite(const Sprite *s, int x, int y, int flip)
{
    int i, j;
    for (j = 0; j < s->h; j++) {
        const char *row = s->rows[j];
        for (i = 0; i < s->w && row[i]; i++) {
            int v = hexval(row[flip ? s->w - 1 - i : i]);
            if (v >= 0) gfx_plot(x + i, y + j, (uint8_t)v);
        }
    }
}

void gfx_sprite_tint(const Sprite *s, int x, int y, Color c)
{
    int i, j;
    for (j = 0; j < s->h; j++)
        for (i = 0; i < s->w && s->rows[j][i]; i++)
            if (s->rows[j][i] != '.') gfx_plot(x + i, y + j, c);
}

/* ------------------------------------------------------------------ */
/*  5x7 font                                                           */
/* ------------------------------------------------------------------ */
static const unsigned char FONT_DIG[10][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
};
static const unsigned char FONT_AZ[26][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C},
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, {0x11,0x11,0x19,0x15,0x13,0x11,0x11},
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    {0x11,0x11,0x11,0x0A,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
};

static const unsigned char *glyph(char ch)
{
    static const unsigned char bang[7]  = {0x04,0x04,0x04,0x04,0x04,0x00,0x04};
    static const unsigned char colon[7] = {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
    static const unsigned char dot[7]   = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C};
    static const unsigned char dash[7]  = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
    static const unsigned char slash[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const unsigned char plus[7]  = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00};
    static const unsigned char xmul[7]  = {0x00,0x11,0x0A,0x04,0x0A,0x11,0x00};
    static const unsigned char blank[7] = {0};
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch >= '0' && ch <= '9') return FONT_DIG[ch - '0'];
    if (ch >= 'A' && ch <= 'Z') return FONT_AZ[ch - 'A'];
    switch (ch) {
        case '!': return bang;
        case ':': return colon;
        case '.': return dot;
        case '-': return dash;
        case '/': return slash;
        case '+': return plus;
        case '*': return xmul;
    }
    return blank;
}

int gfx_text_w(const char *s, int sx)
{
    int n = (int)strlen(s);
    return n ? n * 6 * sx - sx : 0;
}

static int text_draw(int x, int y, const char *s, int sx, int sy, Color c, const Color *grad, Color shadow)
{
    int pass;
    for (pass = shadow == PX_NONE ? 1 : 0; pass < 2; pass++) {
        const char *p;
        int cx = x;
        for (p = s; *p; p++, cx += 6 * sx) {
            const unsigned char *g = glyph(*p);
            int r, b, i, j;
            for (r = 0; r < 7; r++)
                for (b = 0; b < 5; b++)
                    if (g[r] & (0x10 >> b))
                        for (j = 0; j < sy; j++)
                            for (i = 0; i < sx; i++) {
                                Color col = !pass ? shadow : grad ? grad[r * sy + j] : c;
                                /* the shadow sits straight below: a diagonal one welds letters */
                                gfx_plot(cx + b * sx + i, y + r * sy + j + (pass ? 0 : 1), col);
                            }
        }
    }
    return gfx_text_w(s, sx);
}

int gfx_text(int x, int y, const char *s, int sx, int sy, Color c, Color shadow)
{
    return text_draw(x, y, s, sx, sy, c, NULL, shadow);
}

int gfx_text_grad(int x, int y, const char *s, int sx, int sy, const Color *grad, Color shadow)
{
    return text_draw(x, y, s, sx, sy, 0, grad, shadow);
}
