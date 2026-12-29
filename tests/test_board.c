/* Engine tests: build with  cc -std=c99 -Wall -Isrc tests/test_board.c src/board.c */
#include "board.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* rows of characters: r s e t a d = colors, # gloom, * prism, . empty; uppercase = frozen */
static void load(Board *b, const char *rows[BH])
{
    int x, y;
    board_seed(b, 7);
    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            char c = rows[y][x];
            Gem *g = &b->g[y][x];
            g->sp = SP_NONE; g->ice = 0; g->fall = 0;
            if (c >= 'A' && c <= 'Z') { g->ice = 1; c = (char)(c + 32); }
            switch (c) {
                case 'r': g->t = GEM_RUBY; break;     case 's': g->t = GEM_SAPPHIRE; break;
                case 'e': g->t = GEM_EMERALD; break;  case 't': g->t = GEM_TOPAZ; break;
                case 'a': g->t = GEM_AMETHYST; break; case 'd': g->t = GEM_DIAMOND; break;
                case '#': g->t = GEM_GLOOM; break;    case '*': g->t = GEM_PRISM; break;
                default: g->t = GEM_EMPTY;
            }
        }
}

/* a filler with no lines anywhere */
static const char *BASE[BH] = {
    "sedtsedt", "edtsedts", "tsedtsed", "dtsedtse",
    "sedtsedt", "edtsedts", "tsedtsed", "dtsedtse" };

static void test_fill(void)
{
    Board b;
    Mask mk;
    int seed, d;
    for (seed = 1; seed <= 100000; seed++) {
        board_seed(&b, (uint32_t)seed);
        board_fill(&b);
        CHECK(board_find(&b, &mk, NULL, NULL, -1, -1, -1, -1, NULL) == 0);
        CHECK(board_find_move(&b, &d, &d, &d, &d));
    }
}

/* The Daily Prism of 2027-07-17: fourteen frozen gems take away every move */
static void test_no_moves(void)
{
    Board b;
    Mask mk;
    int d, seed, stuck = 0;
    board_seed(&b, (uint32_t)(20270717u * 2654435761u) ^ 0x5eed1e55u);
    board_fill(&b); board_add_frost(&b, 14);
    CHECK(!board_find_move(&b, &d, &d, &d, &d));
    CHECK(board_ensure_move(&b) == 1 && board_find_move(&b, &d, &d, &d, &d) && board_ensure_move(&b) == 0);
    CHECK(board_find(&b, &mk, NULL, NULL, -1, -1, -1, -1, NULL) == 0);
    for (seed = 1; seed <= 20000; seed++) {
        board_seed(&b, (uint32_t)seed); board_fill(&b); board_add_gloom(&b, 8); board_add_frost(&b, 14);
        stuck += board_ensure_move(&b);
        CHECK(board_find_move(&b, &d, &d, &d, &d));
    }
    CHECK(stuck > 0);
}

static void test_determinism(void)
{
    Board a, b;
    board_seed(&a, 20261209); board_fill(&a);
    board_seed(&b, 20261209); board_fill(&b);
    CHECK(memcmp(a.g, b.g, sizeof a.g) == 0);
    board_seed(&b, 20261210); board_fill(&b);
    CHECK(memcmp(a.g, b.g, sizeof a.g) != 0);
}

static void test_swap_and_flare(void)
{
    Board b;
    Mask mk;
    NewSpecial ns[MAX_NEW];
    int n, nns, longest;
    Clear c;
    const char *rows[BH] = {
        "sedtsedt", "edtsedts", "tsedtsed", "rrdrsedt",
        "sedtsedt", "edtsedts", "tsedtsed", "dtsedtse" };
    load(&b, rows);
    /* row 3: r r d r -- swapping (2,3) with (2,2)? (2,2)=e no. Use (2,3)<->(2,4)=d no.
       Put an r above: */
    b.g[2][2].t = GEM_RUBY;
    CHECK(board_swap_ok(&b, 2, 2, 2, 3));
    CHECK(!board_swap_ok(&b, 0, 0, 1, 0));                     /* s e: nothing */
    CHECK(!board_swap_ok(&b, 0, 0, 2, 0));                     /* not adjacent */
    board_swap(&b, 2, 2, 2, 3);
    n = board_find(&b, &mk, ns, &nns, 2, 3, 2, 2, &longest);
    CHECK(n == 4 && longest == 4);
    CHECK(nns == 1 && ns[0].x == 2 && ns[0].y == 3 && ns[0].sp == SP_FLARE_H && ns[0].t == GEM_RUBY);
    memset(&c, 0, sizeof c);
    board_fire(&b, &mk, NULL);
    board_apply(&b, &mk, ns, nns, &c);
    CHECK(c.gems[GEM_RUBY] == 4 && c.made == 1);
    CHECK(b.g[3][2].t == GEM_RUBY && b.g[3][2].sp == SP_FLARE_H);
    CHECK(b.g[3][0].t == GEM_EMPTY && b.g[3][3].t == GEM_EMPTY);
    /* fire the flare: the whole row goes */
    memset(&mk, 0, sizeof mk);
    mk.m[3][2] = 1;
    CHECK(board_fire(&b, &mk, NULL) == 1);
    for (n = 0; n < BW; n++) CHECK(mk.m[3][n]);
}

static void test_prism_and_nova(void)
{
    Board b;
    Mask mk;
    NewSpecial ns[MAX_NEW];
    int nns, longest, x, y, k;
    const char *five[BH] = {
        "sedtsedt", "edtsedts", "tsedtsed", "aaraased",
        "sedtsedt", "edtsedts", "tsedtsed", "dtsedtse" };
    const char *ell[BH] = {
        "sedtsedt", "edtsedts", "aaadtsed", "adtsedts",
        "asedtsed", "edtsedts", "tsedtsed", "dtsedtse" };
    load(&b, five);
    b.g[2][2].t = GEM_AMETHYST;
    board_swap(&b, 2, 2, 2, 3);
    board_find(&b, &mk, ns, &nns, 2, 3, 2, 2, &longest);
    CHECK(longest == 5 && nns == 1 && ns[0].t == GEM_PRISM);
    /* L shape: a nova at the corner */
    load(&b, ell);
    board_find(&b, &mk, ns, &nns, -1, -1, -1, -1, &longest);
    CHECK(nns == 1 && ns[0].sp == SP_NOVA && ns[0].x == 0 && ns[0].y == 2);
    /* a prism swapped with a topaz clears every topaz */
    load(&b, BASE);
    b.g[0][0].t = GEM_PRISM;
    CHECK(board_swap_ok(&b, 0, 0, 1, 0));
    board_prism(&b, 0, 0, 1, 0, &mk);
    k = 0;
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) if (mk.m[y][x]) { k++; CHECK(b.g[y][x].t == b.g[0][1].t || (x == 0 && y == 0)); }
    CHECK(k == board_count(&b, b.g[0][1].t) + 1);
}

static void test_hazards(void)
{
    Board b;
    Mask mk;
    Clear c;
    int d;
    const char *rows[BH] = {
        "sedtsedt", "edtsedts", "t#edtsed", "rrrtsedt",
        "sedtsedt", "edTsedts", "tsedtsed", "dtsedtse" };
    load(&b, rows);
    CHECK(!board_movable(&b, 1, 2));                             /* gloom */
    CHECK(!board_movable(&b, 2, 5));                             /* frozen */
    CHECK(!board_swap_ok(&b, 2, 5, 2, 4));
    board_find(&b, &mk, NULL, NULL, -1, -1, -1, -1, NULL);
    memset(&c, 0, sizeof c);
    board_apply(&b, &mk, NULL, 0, &c);
    CHECK(c.gems[GEM_RUBY] == 3 && c.gloom == 1 && b.g[2][1].t == GEM_EMPTY);
    board_settle(&b);
    for (d = 0; d < BW * BH; d++) CHECK(b.g[d / BW][d % BW].t != GEM_EMPTY);
    CHECK(board_add_gloom(&b, 3) == 3 && board_count(&b, GEM_GLOOM) == 3);
    CHECK(board_add_frost(&b, 2) == 2 && board_count(&b, -2) == 3);   /* plus the one already there */
}

static void test_shuffle(void)
{
    Board b;
    Mask mk;
    int d, seed;
    for (seed = 1; seed < 100; seed++) {
        board_seed(&b, (uint32_t)seed);
        board_fill(&b);
        board_add_gloom(&b, 6);
        board_shuffle(&b);
        CHECK(board_find(&b, &mk, NULL, NULL, -1, -1, -1, -1, NULL) == 0);
        CHECK(board_find_move(&b, &d, &d, &d, &d));
    }
}

int main(void)
{
#ifdef APR_BOARD_TESTING
    { extern int apr_force_board_fallback; Board b; Mask mk; int d,i;
      board_seed(&b,1); apr_force_board_fallback=1; board_fill(&b); apr_force_board_fallback=0;
      for(i=0;i<BW*BH;i++) CHECK(b.g[i/BW][i%BW].t<NCOLORS);
      CHECK(board_find(&b,&mk,NULL,NULL,-1,-1,-1,-1,NULL)==0);
      CHECK(board_find_move(&b,&d,&d,&d,&d)); }
#endif
    test_fill();
    test_no_moves();
    test_determinism();
    test_swap_and_flare();
    test_prism_and_nova();
    test_hazards();
    test_shuffle();
    printf(fails ? "%d FAILED\n" : "all board tests passed\n", fails);
    return fails != 0;
}
