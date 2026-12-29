/* ANetPRISM -- the gem board: pure game logic, no screen or input.
 *
 * 8x8 cells.  Six gem colors; a line of three or more of one color clears.
 * Specials, made by bigger matches and fired when cleared:
 *   4 in a line         Flare: clears its whole row (made from a row match)
 *                       or column (made from a column match)
 *   L / T (row + col)   Nova: clears the 3x3 around it
 *   5 in a line         Prism: colorless; swap it with a gem to clear every
 *                       gem of that color (two Prisms: the whole board)
 * Hazards (put there by enemies):
 *   Gloom stone         can't move or match; breaks when a gem next to it
 *                       clears, or in a blast
 *   Frost               a frozen gem can't be swapped, but still matches
 * Everything random comes from the board's own generator, so the same
 * seed plays out the same way on every BBS (the Daily Prism). */
#ifndef APR_BOARD_H
#define APR_BOARD_H

#include <stdint.h>

#define BW 8
#define BH 8

enum { GEM_RUBY, GEM_SAPPHIRE, GEM_EMERALD, GEM_TOPAZ, GEM_AMETHYST, GEM_DIAMOND, NCOLORS };
#define GEM_GLOOM 6
#define GEM_PRISM 7
#define GEM_EMPTY 0xFF

enum { SP_NONE, SP_FLARE_H, SP_FLARE_V, SP_NOVA };

typedef struct { uint8_t t, sp, ice, fall; } Gem;   /* fall: rows it dropped (animation) */

typedef struct {
    Gem g[BH][BW];
    uint32_t rng;
    uint16_t weight[NCOLORS];                       /* drop odds per color */
} Board;

typedef struct { uint8_t m[BH][BW]; } Mask;          /* cells to clear */

typedef struct { int x, y; uint8_t t, sp; } NewSpecial;
#define MAX_NEW 16

typedef struct {                                     /* what one clear step did */
    int gems[NCOLORS];                               /* gems cleared, by color */
    int gloom, frost, made, fired, prisms;
    int longest;                                     /* longest line matched */
} Clear;

void     board_seed(Board *b, uint32_t seed);
uint32_t board_rand(Board *b);
int      board_rand_n(Board *b, int n);              /* 0..n-1 */
void     board_fill(Board *b);                       /* no matches, at least one move */

int  board_adjacent(int x1, int y1, int x2, int y2);
int  board_movable(const Board *b, int x, int y);
/* 1 if swapping these two cells is a legal move (makes a match or fires a Prism) */
int  board_swap_ok(Board *b, int x1, int y1, int x2, int y2);
void board_swap(Board *b, int x1, int y1, int x2, int y2);

/* Matches on the board now.  (px,py)/(qx,qy) are where the player's swap
 * landed (-1 for cascades): new specials are made there when they're part
 * of the match.  Returns the number of cells marked. */
int  board_find(const Board *b, Mask *mk, NewSpecial *ns, int *nns, int px, int py, int qx, int qy, int *longest);
/* A Prism at (px,py) swapped with the cell at (ox,oy): what it clears. */
void board_prism(const Board *b, int px, int py, int ox, int oy, Mask *mk);
/* Specials inside the mask fire and widen it (repeatedly).  Returns how many fired. */
int  board_fire(Board *b, Mask *mk, int *prisms);
/* Removes the marked cells (gloom next to a cleared gem breaks too), counts
 * them into *c, and puts the new specials in place. */
void board_apply(Board *b, const Mask *mk, const NewSpecial *ns, int nns, Clear *c);
/* One row of falling (and a new gem at the top of each gap).  Returns 0
 * when the board is full and still. */
int  board_gravity_step(Board *b);
void board_settle(Board *b);                         /* all the falling at once */

int  board_find_move(Board *b, int *x1, int *y1, int *x2, int *y2);
void board_shuffle(Board *b);                        /* keeps specials and hazards' places */
int  board_ensure_move(Board *b);                    /* reshuffles a board with no legal move; 1 if it had to */

/* enemy effects; each returns how many cells it changed */
int  board_add_gloom(Board *b, int n);
int  board_add_frost(Board *b, int n);
int  board_convert(Board *b, int from, int to, int n);
int  board_count(const Board *b, int t);
void board_clear_hazards(Board *b, int *gloom, int *frost);

#endif
