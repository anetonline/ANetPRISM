/* ANetPRISM -- the board on screen.  See play.h. */
#include "play.h"
#include "gfx.h"
#include "term.h"
#include "fx.h"
#include "pal.h"
#include "gems.h"
#include <string.h>

/* Gem shapes, 5x4 pixels: h highlight, b body, d shade, '.' clear.
 * Every color has its own silhouette, so color isn't the only clue. */
static const char *SHAPE[8][4] = {
    { "..h..", ".hbb.", "hbbbd", "bbddd" },   /* ruby: triangle */
    { "hhhbb", "hbbbd", "hbbbd", "bbddd" },   /* sapphire: square */
    { "hb.bb", "hbbbd", ".bbd.", "..d.." },   /* emerald: heart */
    { "..h..", "hhbbd", ".bbd.", "..d.." },   /* topaz: diamond */
    { ".hbb.", "hbbbd", "bbbdd", ".ddd." },   /* amethyst: orb */
    { "hhhbd", "hbbbd", ".bdd.", "..d.." },   /* diamond: brilliant cut */
    { ".hbb.", "bbdbd", "bdbbd", ".ddd." },   /* gloom stone */
    { "..h..", "hbbbd", ".bbd.", "b...d" },   /* prism: star */
};
static const uint8_t COL[7][3] = {               /* h, b, d */
    { WHITE, LRED, RED }, { LCYAN, LBLUE, BLUE }, { WHITE, LGREEN, GREEN },
    { WHITE, YELLOW, BROWN }, { WHITE, LMAGENTA, MAGENTA }, { WHITE, LCYAN, CYAN },
    { GRAY, DGRAY, BLACK },
};
static const uint8_t RAINBOW[6] = { LRED, YELLOW, LGREEN, LCYAN, LBLUE, LMAGENTA };

/* 256 colors: each gem is shaded from its own 7-step ramp, lit from the
 * top left, with a white glint on its first highlight pixel. */
static uint8_t shade256(const Gem *g, char c, int i, int j, int *glint)
{
    static const int RAMP[7] = { RAMP_RED, RAMP_BLUE, RAMP_GREEN, RAMP_GOLD, RAMP_VIOLET, RAMP_CYAN, RAMP_GRAY };
    int lvl = c == 'h' ? 5 : c == 'b' ? 4 : 2;
    if (j <= 1 && i <= 2) lvl++;                       /* the lit side */
    if (j >= 2 && i >= 3) lvl--;                       /* the far side */
    if (c == 'h' && !*glint) { *glint = 1; return 231; }
    if (lvl < 0) lvl = 0;
    if (lvl > 6) lvl = 6;
    return PAL_RAMP[RAMP[g->t < 7 ? g->t : 0]][lvl];
}

/* 24-bit: each pixel lit from the top left in RGB, a glint on the first
 * highlight, and a band of light that sweeps the whole board now and then */
static const Color GEM_RGB[7] = {
    TC(235, 35, 60), TC(45, 115, 255), TC(35, 205, 95), TC(255, 190, 35),
    TC(175, 75, 245), TC(110, 230, 245), TC(105, 105, 118),
};
static int sheen(const Play *p, int x, int y)
{
    int d = (x - (p->ox - 1)) + 2 * (y - (p->oy - 1) * 2), pos = (int)(p->frame * 4 % 420) - 40, k = d - pos;
    if (k < 0) k = -k;
    return k < 5 ? (5 - k) * 32 : 0;
}
static void draw_gem24(const Play *p, const Gem *g, int x, int y, int flash)
{
    int i, j, glint = 0, w = pal_wave(p->frame, 8);
    const char *const *s = SHAPE[g->t <= GEM_PRISM ? g->t : 0];
    for (j = 0; j < 4; j++)
        for (i = 0; i < 5; i++) {
            char c = s[j][i];
            Color col;
            int l;
            if (c == '.') {
                if (g->ice && (i == 0 || i == 4 || j == 0 || j == 3))
                    gfx_plot(x + i, y + j, (i + j) % 2 ? TC(150, 215, 255) : TC(235, 250, 255));
                continue;
            }
            l = (c == 'h' ? 140 : c == 'b' ? 10 : -120) + (2 - i) * 22 + (1 - j) * 30 + sheen(p, x + i, y + j);
            if (flash) { gfx_plot(x + i, y + j, pal_mix(TC(255, 236, 150), TC(255, 255, 255), w)); continue; }
            if (g->t == GEM_PRISM) col = pal_light(pal_hsv((i + j) * 36 + (int)p->frame * 14, 210, 255), l / 3);
            else if (c == 'h' && !glint && !g->ice) { glint = 1; col = TC(255, 255, 255); }
            else col = pal_light(GEM_RGB[g->t < 7 ? g->t : 0], l > 230 ? 230 : l < -200 ? -200 : l);
            if (g->ice && c == 'h') col = TC(225, 245, 255);
            else if (g->ice) col = pal_mix(col, TC(180, 225, 255), 110);
            gfx_plot(x + i, y + j, col);
        }
    if (flash || g->sp == SP_NONE) return;
    {
        Color c = pal_mix(TC(255, 200, 40), TC(255, 255, 235), w);
        if (g->sp == SP_FLARE_H) for (i = 0; i < 5; i++) gfx_plot(x + i, y + 1, c);
        else if (g->sp == SP_FLARE_V) for (j = 0; j < 4; j++) gfx_plot(x + 2, y + j, c);
        else if (g->sp == SP_NOVA) { gfx_plot(x, y, c); gfx_plot(x + 4, y, c); gfx_plot(x, y + 3, c); gfx_plot(x + 4, y + 3, c); gfx_plot(x + 2, y + 1, TC(255, 255, 255)); }
    }
}

/* PRISM HD: the gem as a sprite from the sheet (gems.h), with its flash,
 * special mark and frost as more sprites over it.  (x, y) is the board
 * cell's top-left in screen pixels; the part above `top` is cut off. */
static void hd_tile(int tile, int mask, int x, int y, int top)
{
    int tw = fx_hd_tile_w(), th = fx_hd_tile_h(), sx = (tile % GEM_SHEET_COLS) * tw, sy = (tile / GEM_SHEET_COLS) * th;
    int mx = (mask % GEM_SHEET_COLS) * tw, my = (mask / GEM_SHEET_COLS) * th, cut = top - y;
    if (cut >= th) return;
    if (cut < 0) cut = 0;
    scr_blit(x, y + cut, tw, th - cut, sx, sy + cut, mx, my + cut);
}
static void draw_gem_hd(const Play *p, const Gem *g, int x, int y, int top, int flash)
{
    int t;
    if (g->t == GEM_EMPTY) return;
    t = g->t == GEM_PRISM ? GT_PRISM0 + (int)(p->frame / 3) % 4 : g->t < 7 ? g->t : 0;
    if (flash) { hd_tile((p->frame & 1) ? GT_FLASH : t, t, x, y, top); return; }
    hd_tile(t, t, x, y, top);
    if (g->sp == SP_FLARE_H) hd_tile(GT_FLARE_H, GT_FLARE_H, x, y, top);
    else if (g->sp == SP_FLARE_V) hd_tile(GT_FLARE_V, GT_FLARE_V, x, y, top);
    else if (g->sp == SP_NOVA && (p->frame / 2) % 3) hd_tile(GT_NOVA, GT_NOVA, x, y, top);
    if (g->ice) hd_tile(GT_FROST, GT_FROST, x, y, top);
}

static int px0(const Play *p) { return p->ox - 1; }
static int py0(const Play *p) { return (p->oy - 1) * 2; }

static void draw_gem(const Play *p, const Gem *g, int x, int y, int flash)
{
    int i, j, glint = 0, rich = term_256();
    const char *const *s;
    if (g->t == GEM_EMPTY) return;
    if (term_24bit()) { draw_gem24(p, g, x, y, flash); return; }
    s = SHAPE[g->t <= GEM_PRISM ? g->t : 0];
    for (j = 0; j < 4; j++)
        for (i = 0; i < 5; i++) {
            char c = s[j][i];
            uint8_t col;
            if (c == '.') {
                if (g->ice && (i == 0 || i == 4 || j == 0 || j == 3))
                    gfx_plot(x + i, y + j, rich ? ((i + j) % 2 ? 117 : 195) : (i + j) % 2 ? LCYAN : WHITE);
                continue;
            }
            if (flash) col = rich ? ((p->frame & 1) ? 231 : 228) : (p->frame & 1) ? WHITE : YELLOW;
            else if (g->t == GEM_PRISM) col = rich ? PAL_HUE[(2 * (i + j) + p->frame * 2) % PAL_HUES] : RAINBOW[(i + j + p->frame) % 6];
            else if (rich) col = shade256(g, c, i, j, &glint);
            else col = COL[g->t][c == 'h' ? 0 : c == 'b' ? 1 : 2];
            if (g->ice && !flash && c == 'h') col = rich ? 195 : WHITE;
            gfx_plot(x + i, y + j, col);
        }
    if (flash) return;
    /* special marks */
    if (rich && g->sp != SP_NONE) {                   /* the special's mark, pulsing through gold */
        static const uint8_t PULSE[4] = { 220, 227, 230, 231 };
        uint8_t c = PULSE[(p->frame / 2) % 4];
        if (g->sp == SP_FLARE_H) for (i = 0; i < 5; i++) gfx_plot(x + i, y + 1, c);
        else if (g->sp == SP_FLARE_V) for (j = 0; j < 4; j++) gfx_plot(x + 2, y + j, c);
        else if (g->sp == SP_NOVA) { gfx_plot(x, y, c); gfx_plot(x + 4, y, c); gfx_plot(x, y + 3, c); gfx_plot(x + 4, y + 3, c); gfx_plot(x + 2, y + 1, 231); }
        return;
    }
    if (g->sp == SP_FLARE_H) { uint8_t c = (p->frame / 2) & 1 ? WHITE : YELLOW; for (i = 0; i < 5; i++) gfx_plot(x + i, y + 1, c); }
    else if (g->sp == SP_FLARE_V) { uint8_t c = (p->frame / 2) & 1 ? WHITE : YELLOW; for (j = 0; j < 4; j++) gfx_plot(x + 2, y + j, c); }
    else if (g->sp == SP_NOVA) {
        uint8_t c = (p->frame / 2) & 1 ? WHITE : YELLOW;
        gfx_plot(x, y, c); gfx_plot(x + 4, y, c); gfx_plot(x, y + 3, c); gfx_plot(x + 4, y + 3, c); gfx_plot(x + 2, y + 1, WHITE);
    }
}

void play_draw(Play *p)
{
    int x, y, X = px0(p), Y = py0(p);
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            uint8_t bg = BLACK;
            int hint = p->hint && ((x == p->h1x && y == p->h1y) || (x == p->h2x && y == p->h2y));
            if (term_24bit()) {                            /* black, so the gems stand out; soft highlights, lit from above */
                Color t = TC(0, 0, 0);
                int r, plain = 0;
                if (p->sel && x == p->sx && y == p->sy) t = pal_mix(TC(85, 25, 115), TC(130, 50, 170), pal_wave(p->frame, 10));
                else if ((x == p->hx && y == p->hy) || (p->show_cursor && x == p->cx && y == p->cy)) t = TC(28, 44, 110);
                else if (hint) t = pal_mix(TC(45, 36, 8), TC(150, 118, 28), pal_wave(p->frame, 12));
                else plain = 1;
                for (r = 0; r < 4; r++) gfx_rect(X + x * CELL_W, Y + y * 4 + r, CELL_W, 1, plain ? t : pal_light(t, r == 0 ? 40 : r == 3 ? -50 : 0));
                continue;
            }
            if (term_256()) {                              /* softer highlights */
                if (p->sel && x == p->sx && y == p->sy) bg = 54;
                else if (x == p->hx && y == p->hy) bg = 18;
                else if (p->show_cursor && x == p->cx && y == p->cy) bg = 18;
                else if (hint) bg = (p->frame / 4) % 2 ? 58 : 94;
            } else
            if (p->sel && x == p->sx && y == p->sy) bg = MAGENTA;
            else if (x == p->hx && y == p->hy) bg = BLUE;
            else if (p->show_cursor && x == p->cx && y == p->cy) bg = BLUE;
            else if (hint && (p->frame / 4) % 2) bg = BROWN;
            gfx_rect(X + x * CELL_W, Y + y * 4, CELL_W, 4, bg);
        }
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            const Gem *g = &p->b.g[y][x];
            int gx = X + x * CELL_W + 1, gy = Y + y * 4 - p->drop[y][x];
            if (p->anim_den) {
                int t = p->anim_num, d = p->anim_den;
                if (x == p->ax1 && y == p->ay1) { gx += (p->ax2 - p->ax1) * CELL_W * t / d; gy += (p->ay2 - p->ay1) * 4 * t / d; }
                else if (x == p->ax2 && y == p->ay2) { gx += (p->ax1 - p->ax2) * CELL_W * t / d; gy += (p->ay1 - p->ay2) * 4 * t / d; }
            }
            if (fx_hd_on()) {                              /* gems come after the board (below); sparkles here */
                if (p->spark_on && p->spark.m[y][x] && gy >= Y) {
                    Color c = pal_hsv((int)p->frame * 25 + x * 40 + y * 60, 150, 255);
                    gfx_plot(gx + 2, gy + 1, c); gfx_plot(gx, gy, c); gfx_plot(gx + 4, gy + 3, c);
                }
                continue;
            }
            if (gy < Y - 3) continue;                      /* above the board */
            if (gy < Y) {                                  /* partly above: draw only the visible rows */
                Gem copy = *g;
                int keep = gy + 4 - Y, j, i;
                (void)copy;
                draw_gem(p, g, gx, gy, p->flash_on && p->flash.m[y][x]);
                for (j = 0; j < 4 - keep; j++) for (i = 0; i < 5; i++) gfx_plot(gx + i, gy + j, BLACK);
                continue;
            }
            draw_gem(p, g, gx, gy, p->flash_on && p->flash.m[y][x]);
            if (p->spark_on && p->spark.m[y][x]) {
                Color c = term_24bit() ? pal_hsv((int)p->frame * 25 + x * 40 + y * 60, 150, 255)
                          : term_256() ? PAL_HUE[(p->frame * 3 + x * 5 + y * 7) % PAL_HUES]
                          : (p->frame + x + y) % 3 == 0 ? WHITE : (p->frame + x) % 3 == 1 ? YELLOW : LCYAN;
                gfx_plot(gx + 2, gy + 1, c); gfx_plot(gx, gy, c); gfx_plot(gx + 4, gy + 3, c);
            }
        }
    /* rows above the board get covered back up: anything drawn there is fall-in-progress */
    gfx_resolve_rect(X, Y, BW * CELL_W, BH * CELL_H, p->ox, p->oy);
    scr_dbox(p->ox - 1, p->oy - 1, BW * CELL_W + 2, BH * CELL_H + 2, ATTR(p->frame_color, BLACK), NULL);
    if (fx_hd_on())                                       /* PRISM HD: pixel gems over the board */
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                const Gem *g = &p->b.g[y][x];
                int gx = X + x * CELL_W, gy = Y + y * 4 - p->drop[y][x];
                if (p->spark_on && p->spark.m[y][x]) continue;
                if (p->anim_den) {
                    int t = p->anim_num, d = p->anim_den;
                    if (x == p->ax1 && y == p->ay1) { gx += (p->ax2 - p->ax1) * CELL_W * t / d; gy += (p->ay2 - p->ay1) * 4 * t / d; }
                    else if (x == p->ax2 && y == p->ay2) { gx += (p->ax1 - p->ax2) * CELL_W * t / d; gy += (p->ay1 - p->ay2) * 4 * t / d; }
                }
                draw_gem_hd(p, g, gx * fx_hd_tile_w() / CELL_W, gy * fx_hd_tile_h() / 4, Y * fx_hd_tile_h() / 4, p->flash_on && p->flash.m[y][x]);
            }
}

void play_init(Play *p, int ox, int oy, RedrawFn redraw, void *ctx)
{
    Board keep = p->b;
    memset(p, 0, sizeof *p);
    p->b = keep;
    p->ox = ox; p->oy = oy;
    p->hx = p->hy = -1;
    p->px = p->py = -1;
    p->cx = 3; p->cy = 3;
    p->redraw = redraw; p->ctx = ctx;
    p->frame_color = LCYAN;
    p->idle_since = term_now();
}

int play_cell_at(const Play *p, int sx, int sy, int *cx, int *cy)
{
    int x = (sx - p->ox) / CELL_W, y = (sy - p->oy) / CELL_H;
    if (sx < p->ox || sy < p->oy || x >= BW || y >= BH) return 0;
    *cx = x; *cy = y;
    return 1;
}

void play_anim_frame(Play *p, int ms)
{
    p->frame++;
    p->redraw(p->ctx);
    fx_poll();
    term_sleep(ms);
}

static int select_or_swap(Play *p, int x, int y, Move *mv)
{
    if (p->sel && board_adjacent(p->sx, p->sy, x, y)) {
        mv->kind = MV_SWAP; mv->x1 = p->sx; mv->y1 = p->sy; mv->x2 = x; mv->y2 = y;
        p->sel = 0;
        return MV_SWAP;
    }
    if (p->sel && p->sx == x && p->sy == y) { p->sel = 0; return MV_NONE; }
    if (!board_movable(&p->b, x, y)) { fx_sfx(SFX_BAD, 0); p->sel = 0; return MV_NONE; }
    p->sel = 1; p->sx = x; p->sy = y;
    fx_sfx(SFX_CLICK, 0);
    return MV_NONE;
}

const PadKey PLAY_PAD[] = {
    { PAD_UP, KEY_UP }, { PAD_DOWN, KEY_DOWN }, { PAD_LEFT, KEY_LEFT }, { PAD_RIGHT, KEY_RIGHT },
    { PAD_A, ' ' }, { PAD_B, KEY_ESC }, { PAD_X, 'H' }, { PAD_Y, 'P' },
    { PAD_LB, '1' }, { PAD_RB, '2' }, { PAD_LT, '3' }, { PAD_RT, '4' }, { PAD_R3, '5' },
    { PAD_START, '?' }, { PAD_SELECT, 'Q' }, { 0, 0 }
};

int play_input(Play *p, int key, Move *mv)
{
    int x, y;
    memset(mv, 0, sizeof *mv);
    if (key == KEY_NONE) return MV_NONE;
    p->idle_since = term_now();
    p->hint = 0;
    if (key == KEY_MOUSE) {
        int on = play_cell_at(p, g_mouse.x, g_mouse.y, &x, &y);
        if (g_mouse.motion || (!g_mouse.press && !g_mouse.release && !g_mouse.wheel)) {
            if (on) { p->hx = x; p->hy = y; } else p->hx = p->hy = -1;
            return MV_NONE;
        }
        if (g_mouse.press && g_mouse.button == 0) {
            if (!on) { p->px = -1; mv->kind = MV_CLICK; mv->mx = g_mouse.x; mv->my = g_mouse.y; return MV_CLICK; }
            p->show_cursor = 0;
            p->px = x; p->py = y;
            { int r=select_or_swap(p,x,y,mv);
              if(r==MV_SWAP) p->px=-1; /* consume this press; its release is not another drag */
              return r;
            }
        }
        if (g_mouse.release) {
            /* a drag from one gem onto its neighbor swaps them */
            int r = MV_NONE;
            if ((g_mouse.button==0 || g_mouse.button==-1) && on && p->px >= 0 && board_adjacent(p->px, p->py, x, y)) {
                mv->kind = MV_SWAP; mv->x1 = p->px; mv->y1 = p->py; mv->x2 = x; mv->y2 = y;
                p->sel = 0;
                r = MV_SWAP;
            }
            p->px = -1;
            return r;
        }
        if (g_mouse.press && g_mouse.button == 2) { p->px=-1; p->sel = 0; return MV_NONE; }
        return MV_NONE;
    }
    switch (key) {
        case KEY_UP: case KEY_DOWN: case KEY_LEFT: case KEY_RIGHT: {
            int dx = key == KEY_LEFT ? -1 : key == KEY_RIGHT ? 1 : 0, dy = key == KEY_UP ? -1 : key == KEY_DOWN ? 1 : 0;
            if (p->sel) {
                int tx = p->sx + dx, ty = p->sy + dy;
                if (tx < 0 || ty < 0 || tx >= BW || ty >= BH) return MV_NONE;
                p->cx = tx; p->cy = ty;
                mv->kind = MV_SWAP; mv->x1 = p->sx; mv->y1 = p->sy; mv->x2 = tx; mv->y2 = ty;
                p->sel = 0;
                return MV_SWAP;
            }
            if (!p->show_cursor) { p->show_cursor = 1; return MV_NONE; }
            p->cx = (p->cx + dx + BW) % BW; p->cy = (p->cy + dy + BH) % BH;
            return MV_NONE;
        }
        case ' ': case KEY_ENTER:
            if (!p->show_cursor) { p->show_cursor = 1; return MV_NONE; }
            return select_or_swap(p, p->cx, p->cy, mv);
        case KEY_ESC:
            if (p->sel) { p->sel = 0; return MV_NONE; }
            break;
    }
    mv->kind = MV_KEY; mv->key = key;
    return MV_KEY;
}

void play_idle_tick(Play *p)
{
    if (!p->hint && term_now() - p->idle_since > 12000) {
        if (board_find_move(&p->b, &p->h1x, &p->h1y, &p->h2x, &p->h2y)) p->hint = 1;
    }
}

static void slide(Play *p, int x1, int y1, int x2, int y2, int back)
{
    int i;
    p->ax1 = x1; p->ay1 = y1; p->ax2 = x2; p->ay2 = y2; p->anim_den = 4;
    for (i = 1; i <= 4; i++) { p->anim_num = back ? 4 - i : i; play_anim_frame(p, 22); }
    p->anim_den = 0;
}

/* gravity, one row at a time, each drawn in two half steps */
static void fall(Play *p)
{
    int guard = 0;
    for (;;) {
        Board before = p->b;
        int x, y, moved;
        for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) p->b.g[y][x].fall = 0;
        moved = board_gravity_step(&p->b);
        if (!moved || guard++ > 40) break;
        (void)before;
        memset(p->drop, 0, sizeof p->drop);
        for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) if (p->b.g[y][x].fall) p->drop[y][x] = 2;
        play_anim_frame(p, 16);
        memset(p->drop, 0, sizeof p->drop);
        play_anim_frame(p, 16);
    }
    memset(p->drop, 0, sizeof p->drop);
}

/* one mask through the flash -> clear -> fall sequence */
static void clear_step(Play *p, Mask *mk, NewSpecial *ns, int nns, StepFn step, int k)
{
    Clear c;
    int i, prisms = 0;
    memset(&c, 0, sizeof c);
    c.fired = board_fire(&p->b, mk, &prisms);
    c.prisms = prisms;
    p->flash = *mk;
    p->flash_on = 1;
    fx_sfx(c.fired ? SFX_BLAST : SFX_MATCH, k);
    for (i = 0; i < 3; i++) play_anim_frame(p, 40);
    p->flash_on = 0;
    {
        int longest = 0;
        Mask tmp;
        board_find(&p->b, &tmp, NULL, NULL, -1, -1, -1, -1, &longest);
        c.longest = longest;
    }
    board_apply(&p->b, mk, ns, nns, &c);
    if (c.made) fx_sfx(SFX_SPECIAL, 0);
    p->spark = *mk;
    p->spark_on = 1;
    if (step) step(p->ctx, &c, k);
    play_anim_frame(p, 50);
    p->spark_on = 0;
    fall(p);
}

static int cascades(Play *p, StepFn step, int k)
{
    int guard = 0, d;
    for (;;) {
        Mask mk;
        NewSpecial ns[MAX_NEW];
        int nns = 0;
        if (!board_find(&p->b, &mk, ns, &nns, -1, -1, -1, -1, NULL) || guard++ > 30) break;
        clear_step(p, &mk, ns, nns, step, k++);
    }
    if (!board_find_move(&p->b, &d, &d, &d, &d)) {
        board_shuffle(&p->b);
        play_anim_frame(p, 200);
    }
    return k;
}

int play_resolve(Play *p, int x1, int y1, int x2, int y2, StepFn step)
{
    Mask mk;
    NewSpecial ns[MAX_NEW];
    int nns = 0;
    p->hint = 0;
    p->sel = 0;
    if (!board_swap_ok(&p->b, x1, y1, x2, y2)) {
        if (board_movable(&p->b, x1, y1) && board_movable(&p->b, x2, y2) && board_adjacent(x1, y1, x2, y2)) {
            fx_sfx(SFX_SWAP, 0);
            slide(p, x1, y1, x2, y2, 0);
            fx_sfx(SFX_BAD, 0);
            slide(p, x1, y1, x2, y2, 1);
        } else fx_sfx(SFX_BAD, 0);
        return 0;
    }
    fx_sfx(SFX_SWAP, 0);
    slide(p, x1, y1, x2, y2, 0);
    board_swap(&p->b, x1, y1, x2, y2);
    if (p->b.g[y1][x1].t == GEM_PRISM || p->b.g[y2][x2].t == GEM_PRISM) {
        /* after the swap the Prism sits where the other gem was */
        int pxp = p->b.g[y2][x2].t == GEM_PRISM ? x2 : x1, pyp = p->b.g[y2][x2].t == GEM_PRISM ? y2 : y1;
        int oxp = pxp == x2 && pyp == y2 ? x1 : x2, oyp = pxp == x2 && pyp == y2 ? y1 : y2;
        board_prism(&p->b, pxp, pyp, oxp, oyp, &mk);
        p->b.g[pyp][pxp].sp = SP_NONE;
        p->b.g[pyp][pxp].t = GEM_EMPTY;      /* it's spent; its own cell is in the mask */
        mk.m[pyp][pxp] = 1;
        clear_step(p, &mk, NULL, 0, step, 0);
        return cascades(p, step, 1);
    }
    board_find(&p->b, &mk, ns, &nns, x2, y2, x1, y1, NULL);
    clear_step(p, &mk, ns, nns, step, 0);
    return cascades(p, step, 1);
}

int play_blast(Play *p, Mask *mk, StepFn step)
{
    clear_step(p, mk, NULL, 0, step, 0);
    return cascades(p, step, 1);
}

void play_settle(Play *p, StepFn step)
{
    fall(p);
    cascades(p, step, 1);
}
