/* ANetPRISM -- the gem board.  See board.h. */
#include "board.h"
#include <string.h>

/* xorshift32: small, fast, the same on every platform */
uint32_t board_rand(Board *b)
{
    uint32_t x = b->rng ? b->rng : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    b->rng = x;
    return x;
}

int board_rand_n(Board *b, int n) { return n > 0 ? (int)(board_rand(b) % (uint32_t)n) : 0; }

void board_seed(Board *b, uint32_t seed)
{
    int i;
    memset(b, 0, sizeof *b);
    b->rng = seed ? seed : 1;
    for (i = 0; i < 8; i++) board_rand(b);        /* stir a small seed */
    for (i = 0; i < NCOLORS; i++) b->weight[i] = 10;
    for (i = 0; i < BH * BW; i++) b->g[i / BW][i % BW].t = GEM_EMPTY;
}

static uint8_t random_color(Board *b)
{
    int i, total = 0, r;
    for (i = 0; i < NCOLORS; i++) total += b->weight[i];
    if (total <= 0) return (uint8_t)board_rand_n(b, NCOLORS);
    r = board_rand_n(b, total);
    for (i = 0; i < NCOLORS; i++) { if (r < b->weight[i]) return (uint8_t)i; r -= b->weight[i]; }
    return 0;
}

static int is_color(uint8_t t) { return t < NCOLORS; }

/* would a gem of color t at (x,y) complete a line of three? */
static int makes_line(const Board *b, int x, int y, uint8_t t)
{
    if (x >= 2 && b->g[y][x - 1].t == t && b->g[y][x - 2].t == t) return 1;
    if (y >= 2 && b->g[y - 1][x].t == t && b->g[y - 2][x].t == t) return 1;
    if (x + 2 < BW && b->g[y][x + 1].t == t && b->g[y][x + 2].t == t) return 1;
    if (y + 2 < BH && b->g[y + 1][x].t == t && b->g[y + 2][x].t == t) return 1;
    if (x >= 1 && x + 1 < BW && b->g[y][x - 1].t == t && b->g[y][x + 1].t == t) return 1;
    if (y >= 1 && y + 1 < BH && b->g[y - 1][x].t == t && b->g[y + 1][x].t == t) return 1;
    return 0;
}

#ifdef APR_BOARD_TESTING
int apr_force_board_fallback;
#endif
void board_fill(Board *b)
{
    int x, y, tries, dummy;
    for (tries = 0; tries < 100; tries++) {
#ifdef APR_BOARD_TESTING
        if(apr_force_board_fallback) break;
#endif
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                int k;
                uint8_t t = random_color(b);
                for (k = 0; k < 20 && makes_line(b, x, y, t); k++) t = random_color(b);
                b->g[y][x].t = t; b->g[y][x].sp = SP_NONE; b->g[y][x].ice = 0; b->g[y][x].fall = 0;
            }
        if (board_find_move(b, &dummy, &dummy, &dummy, &dummy)) return;
        for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) b->g[y][x].t = GEM_EMPTY;
    }
    /* Bounded last resort, only after the existing 100 weighted attempts.
     * Latin stripes have no matches; this small motif guarantees a legal swap.
     * Normal random generation and shuffle's permutation attempts are unchanged. */
    for(y=0;y<BH;y++) for(x=0;x<BW;x++) {
        Gem *g=&b->g[y][x]; memset(g,0,sizeof *g);
        g->t=(uint8_t)((x+2*y)%NCOLORS);
    }
    b->g[0][0].t=0; b->g[0][1].t=1; b->g[0][2].t=0; b->g[1][1].t=0;
}

int board_adjacent(int x1, int y1, int x2, int y2)
{
    int dx = x1 - x2, dy = y1 - y2;
    return (dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1));
}

int board_movable(const Board *b, int x, int y)
{
    if (x < 0 || y < 0 || x >= BW || y >= BH) return 0;
    if (b->g[y][x].ice) return 0;
    return is_color(b->g[y][x].t) || b->g[y][x].t == GEM_PRISM;
}

void board_swap(Board *b, int x1, int y1, int x2, int y2)
{
    Gem t = b->g[y1][x1];
    b->g[y1][x1] = b->g[y2][x2];
    b->g[y2][x2] = t;
}

/* is (x,y) part of a line right now? */
static int in_line(const Board *b, int x, int y)
{
    uint8_t t = b->g[y][x].t;
    int n, i;
    if (!is_color(t)) return 0;
    for (n = 1, i = x - 1; i >= 0 && b->g[y][i].t == t; i--) n++;
    for (i = x + 1; i < BW && b->g[y][i].t == t; i++) n++;
    if (n >= 3) return 1;
    for (n = 1, i = y - 1; i >= 0 && b->g[i][x].t == t; i--) n++;
    for (i = y + 1; i < BH && b->g[i][x].t == t; i++) n++;
    return n >= 3;
}

int board_swap_ok(Board *b, int x1, int y1, int x2, int y2)
{
    int ok;
    if (!board_adjacent(x1, y1, x2, y2) || !board_movable(b, x1, y1) || !board_movable(b, x2, y2)) return 0;
    if (b->g[y1][x1].t == GEM_PRISM || b->g[y2][x2].t == GEM_PRISM) return 1;
    board_swap(b, x1, y1, x2, y2);
    ok = in_line(b, x1, y1) || in_line(b, x2, y2);
    board_swap(b, x1, y1, x2, y2);
    return ok;
}

/* ------------------------------------------------------------------ */
typedef struct { int x, y, len, horiz; } Run;

int board_find(const Board *b, Mask *mk, NewSpecial *ns, int *nns, int px, int py, int qx, int qy, int *longest)
{
    Run runs[64];
    int nr = 0, x, y, i, j, count = 0;
    uint8_t hrun[BH][BW], vrun[BH][BW];              /* run index + 1 at each cell */
    memset(mk, 0, sizeof *mk);
    memset(hrun, 0, sizeof hrun);
    memset(vrun, 0, sizeof vrun);
    if (nns) *nns = 0;
    if (longest) *longest = 0;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; ) {
            uint8_t t = b->g[y][x].t;
            int n = 1;
            while (x + n < BW && b->g[y][x + n].t == t) n++;
            if (is_color(t) && n >= 3 && nr < 64) {
                runs[nr].x = x; runs[nr].y = y; runs[nr].len = n; runs[nr].horiz = 1;
                for (i = 0; i < n; i++) hrun[y][x + i] = (uint8_t)(nr + 1);
                nr++;
            }
            x += n;
        }
    for (x = 0; x < BW; x++)
        for (y = 0; y < BH; ) {
            uint8_t t = b->g[y][x].t;
            int n = 1;
            while (y + n < BH && b->g[y + n][x].t == t) n++;
            if (is_color(t) && n >= 3 && nr < 64) {
                runs[nr].x = x; runs[nr].y = y; runs[nr].len = n; runs[nr].horiz = 0;
                for (i = 0; i < n; i++) vrun[y + i][x] = (uint8_t)(nr + 1);
                nr++;
            }
            y += n;
        }
    for (i = 0; i < nr; i++) {
        for (j = 0; j < runs[i].len; j++) {
            int cx = runs[i].x + (runs[i].horiz ? j : 0), cy = runs[i].y + (runs[i].horiz ? 0 : j);
            if (!mk->m[cy][cx]) { mk->m[cy][cx] = 1; count++; }
        }
        if (longest && runs[i].len > *longest) *longest = runs[i].len;
    }
    if (!ns || !nns) return count;
    {
        uint8_t used[64];
        memset(used, 0, sizeof used);
        /* where a row run crosses a column run: a Nova (a Prism if either is 5+) */
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                int h = hrun[y][x], v = vrun[y][x];
                if (h && v && !used[h - 1] && !used[v - 1] && *nns < MAX_NEW) {
                    int big = runs[h - 1].len >= 5 || runs[v - 1].len >= 5;
                    ns[*nns].x = x; ns[*nns].y = y;
                    ns[*nns].t = big ? GEM_PRISM : b->g[y][x].t;
                    ns[*nns].sp = big ? SP_NONE : SP_NOVA;
                    (*nns)++;
                    used[h - 1] = used[v - 1] = 1;
                }
            }
        for (i = 0; i < nr; i++) {
            int sx, sy, k, dup = 0;
            if (used[i] || runs[i].len < 4 || *nns >= MAX_NEW) continue;
            /* where the player's swap landed, if it's in this run; else the middle */
            sx = runs[i].x + (runs[i].horiz ? runs[i].len / 2 : 0);
            sy = runs[i].y + (runs[i].horiz ? 0 : runs[i].len / 2);
            for (k = 0; k < 2; k++) {
                int cx = k ? qx : px, cy = k ? qy : py;
                if (cx < 0) continue;
                if (runs[i].horiz ? (cy == runs[i].y && cx >= runs[i].x && cx < runs[i].x + runs[i].len)
                                  : (cx == runs[i].x && cy >= runs[i].y && cy < runs[i].y + runs[i].len)) { sx = cx; sy = cy; break; }
            }
            for (k = 0; k < *nns; k++) if (ns[k].x == sx && ns[k].y == sy) dup = 1;
            if (dup) continue;
            ns[*nns].x = sx; ns[*nns].y = sy;
            if (runs[i].len >= 5) { ns[*nns].t = GEM_PRISM; ns[*nns].sp = SP_NONE; }
            else { ns[*nns].t = b->g[sy][sx].t; ns[*nns].sp = runs[i].horiz ? SP_FLARE_H : SP_FLARE_V; }
            (*nns)++;
        }
    }
    return count;
}

void board_prism(const Board *b, int px, int py, int ox, int oy, Mask *mk)
{
    int x, y;
    uint8_t t = b->g[oy][ox].t;
    memset(mk, 0, sizeof *mk);
    mk->m[py][px] = 1;
    mk->m[oy][ox] = 1;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++)
            if (t == GEM_PRISM ? b->g[y][x].t != GEM_EMPTY : b->g[y][x].t == t) mk->m[y][x] = 1;
}

/* the color with the most gems (for a Prism caught in a blast) */
static uint8_t commonest(const Board *b)
{
    int n[NCOLORS] = { 0 }, x, y, best = 0;
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) if (is_color(b->g[y][x].t)) n[b->g[y][x].t]++;
    for (x = 1; x < NCOLORS; x++) if (n[x] > n[best]) best = x;
    return (uint8_t)best;
}

int board_fire(Board *b, Mask *mk, int *prisms)
{
    uint8_t done[BH][BW];
    int fired = 0, again = 1, x, y, i, j;
    memset(done, 0, sizeof done);
    if (prisms) *prisms = 0;
    while (again) {
        again = 0;
        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++) {
                Gem *g = &b->g[y][x];
                if (!mk->m[y][x] || done[y][x]) continue;
                if (g->sp == SP_NONE && g->t != GEM_PRISM) continue;
                done[y][x] = 1;
                fired++;
                again = 1;
                if (g->sp == SP_FLARE_H) for (i = 0; i < BW; i++) mk->m[y][i] = 1;
                else if (g->sp == SP_FLARE_V) for (i = 0; i < BH; i++) mk->m[i][x] = 1;
                else if (g->sp == SP_NOVA) {
                    for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++)
                        if (x + i >= 0 && x + i < BW && y + j >= 0 && y + j < BH) mk->m[y + j][x + i] = 1;
                } else if (g->t == GEM_PRISM) {
                    uint8_t c = commonest(b);
                    if (prisms) (*prisms)++;
                    for (j = 0; j < BH; j++) for (i = 0; i < BW; i++) if (b->g[j][i].t == c) mk->m[j][i] = 1;
                }
            }
    }
    return fired;
}

void board_apply(Board *b, const Mask *mk, const NewSpecial *ns, int nns, Clear *c)
{
    uint8_t kill[BH][BW];
    int x, y, i;
    memcpy(kill, mk->m, sizeof kill);
    /* gloom next to a cleared gem breaks */
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            if (!mk->m[y][x] || !is_color(b->g[y][x].t)) continue;
            if (x > 0 && b->g[y][x - 1].t == GEM_GLOOM) kill[y][x - 1] = 1;
            if (x + 1 < BW && b->g[y][x + 1].t == GEM_GLOOM) kill[y][x + 1] = 1;
            if (y > 0 && b->g[y - 1][x].t == GEM_GLOOM) kill[y - 1][x] = 1;
            if (y + 1 < BH && b->g[y + 1][x].t == GEM_GLOOM) kill[y + 1][x] = 1;
        }
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            Gem *g = &b->g[y][x];
            if (!kill[y][x] || g->t == GEM_EMPTY) continue;
            if (is_color(g->t)) c->gems[g->t]++;
            else if (g->t == GEM_GLOOM) c->gloom++;
            if (g->ice) c->frost++;
            g->t = GEM_EMPTY; g->sp = SP_NONE; g->ice = 0;
        }
    for (i = 0; i < nns; i++) {
        Gem *g = &b->g[ns[i].y][ns[i].x];
        g->t = ns[i].t; g->sp = ns[i].sp; g->ice = 0; g->fall = 0;
        c->made++;
    }
}

int board_gravity_step(Board *b)
{
    int x, y, moved = 0;
    for (x = 0; x < BW; x++) {
        for (y = BH - 1; y > 0; y--) {
            if (b->g[y][x].t != GEM_EMPTY) continue;
            /* everything above this gap drops one row */
            {
                int k, any = 0;
                for (k = y - 1; k >= 0; k--) if (b->g[k][x].t != GEM_EMPTY) any = 1;
                if (!any) break;
                for (k = y; k > 0; k--) { b->g[k][x] = b->g[k - 1][x]; if (b->g[k][x].t != GEM_EMPTY) b->g[k][x].fall++; }
                b->g[0][x].t = GEM_EMPTY; b->g[0][x].sp = SP_NONE; b->g[0][x].ice = 0;
                moved = 1;
                break;
            }
        }
        if (b->g[0][x].t == GEM_EMPTY) {
            b->g[0][x].t = random_color(b);
            b->g[0][x].sp = SP_NONE; b->g[0][x].ice = 0; b->g[0][x].fall = 1;
            moved = 1;
        }
    }
    return moved;
}

void board_settle(Board *b) { int k = 0; while (board_gravity_step(b) && k++ < 64) ; }

int board_find_move(Board *b, int *x1, int *y1, int *x2, int *y2)
{
    int x, y;
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            if (x + 1 < BW && board_swap_ok(b, x, y, x + 1, y)) { *x1 = x; *y1 = y; *x2 = x + 1; *y2 = y; return 1; }
            if (y + 1 < BH && board_swap_ok(b, x, y, x, y + 1)) { *x1 = x; *y1 = y; *x2 = x; *y2 = y + 1; return 1; }
        }
    return 0;
}

void board_shuffle(Board *b)
{
    int tries, x, y, d;
    for (tries = 0; tries < 200; tries++) {
        /* shuffle the plain gems among their own cells */
        int cells[BW * BH], n = 0, i;
        uint8_t colors[BW * BH];
        Mask mk;
        for (y = 0; y < BH; y++) for (x = 0; x < BW; x++)
            if (is_color(b->g[y][x].t) && b->g[y][x].sp == SP_NONE && !b->g[y][x].ice) { cells[n] = y * BW + x; colors[n] = b->g[y][x].t; n++; }
        for (i = n - 1; i > 0; i--) { int j = board_rand_n(b, i + 1); uint8_t t = colors[i]; colors[i] = colors[j]; colors[j] = t; }
        for (i = 0; i < n; i++) b->g[cells[i] / BW][cells[i] % BW].t = colors[i];
        if (!board_find(b, &mk, NULL, NULL, -1, -1, -1, -1, NULL) && board_find_move(b, &d, &d, &d, &d)) return;
    }
    /* hazards everywhere: start over */
    board_fill(b);
}

/* gloom and frost can take away the last legal move */
int board_ensure_move(Board *b)
{
    int d;
    if (board_find_move(b, &d, &d, &d, &d)) return 0;
    board_shuffle(b);
    return 1;
}

/* cells holding a plain gem with no special and no frost, in random order */
static int plain_cells(Board *b, int *cells)
{
    int n = 0, x, y, i;
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++)
        if (is_color(b->g[y][x].t) && b->g[y][x].sp == SP_NONE && !b->g[y][x].ice) cells[n++] = y * BW + x;
    for (i = n - 1; i > 0; i--) { int j = board_rand_n(b, i + 1), t = cells[i]; cells[i] = cells[j]; cells[j] = t; }
    return n;
}

int board_add_gloom(Board *b, int n)
{
    int cells[BW * BH], m = plain_cells(b, cells), i, done = 0;
    for (i = 0; i < m && done < n; i++) { Gem *g = &b->g[cells[i] / BW][cells[i] % BW]; g->t = GEM_GLOOM; done++; }
    return done;
}

int board_add_frost(Board *b, int n)
{
    int cells[BW * BH], m = plain_cells(b, cells), i, done = 0;
    for (i = 0; i < m && done < n; i++) { b->g[cells[i] / BW][cells[i] % BW].ice = 1; done++; }
    return done;
}

int board_convert(Board *b, int from, int to, int n)
{
    int cells[BW * BH], m = plain_cells(b, cells), i, done = 0;
    for (i = 0; i < m && done < n; i++) {
        Gem *g = &b->g[cells[i] / BW][cells[i] % BW];
        if (from >= 0 && g->t != from) continue;
        g->t = (uint8_t)to; done++;
    }
    return done;
}

int board_count(const Board *b, int t)
{
    int x, y, n = 0;
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) if (t == -2 ? b->g[y][x].ice : b->g[y][x].t == t) n++;
    return n;
}

void board_clear_hazards(Board *b, int *gloom, int *frost)
{
    int x, y;
    *gloom = *frost = 0;
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) {
        Gem *g = &b->g[y][x];
        if (g->ice) { g->ice = 0; (*frost)++; }
        if (g->t == GEM_GLOOM) { g->t = GEM_EMPTY; (*gloom)++; }
    }
}
