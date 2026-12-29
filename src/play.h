/* ANetPRISM -- the board on screen: drawing, animation, and turning mouse
 * and keys into moves.  Shared by every mode. */
#ifndef APR_PLAY_H
#define APR_PLAY_H

#include "board.h"
#include <stdint.h>

#define CELL_W 6                         /* screen columns per gem */
#define CELL_H 2                         /* screen rows per gem */

typedef struct Play Play;
/* the mode redraws its whole screen, calling play_draw() for the board */
typedef void (*RedrawFn)(void *ctx);
/* after each clear step: apply effects, add popups; step 0 is the player's own match */
typedef void (*StepFn)(void *ctx, const Clear *c, int step);

struct Play {
    Board b;
    int ox, oy;                          /* screen cell of the board's top-left */
    int cx, cy;                          /* keyboard cursor */
    int sel, sx, sy;                     /* a selected gem */
    int hx, hy;                          /* gem under the mouse pointer, -1 none */
    int px, py;                          /* where a mouse press started (drag), -1 none */
    int show_cursor;                     /* keyboard cursor visible (after an arrow key) */
    int hint, h1x, h1y, h2x, h2y;
    uint64_t idle_since;
    unsigned frame;
    uint8_t frame_color;                 /* board frame color */
    /* animation state used by play_draw */
    int ax1, ay1, ax2, ay2, anim_num, anim_den;    /* swap slide */
    Mask flash;
    int flash_on;
    int8_t drop[BH][BW];                 /* pixels a gem is drawn above its cell */
    Mask spark;                          /* cells showing a clear sparkle */
    int spark_on;
    RedrawFn redraw;
    void *ctx;
};

enum { MV_NONE, MV_SWAP, MV_KEY, MV_CLICK };
typedef struct { int kind, x1, y1, x2, y2, key, mx, my; } Move;

void play_init(Play *p, int ox, int oy, RedrawFn redraw, void *ctx);
void play_draw(Play *p);
int  play_cell_at(const Play *p, int sx, int sy, int *cx, int *cy);
/* feed one term_key() result.  Returns MV_SWAP (a legal-looking swap to
 * try), MV_KEY (a key the board doesn't use), MV_CLICK (a click outside the
 * board, in mx/my) or MV_NONE. */
int  play_input(Play *p, int key, Move *mv);
/* Plays the move out: slide, matches, specials, cascades, refills.  Calls
 * step() after each clear.  Returns 0 if the swap wasn't a legal move (the
 * gems slide back), else the number of steps. */
int  play_resolve(Play *p, int x1, int y1, int x2, int y2, StepFn step);
/* clears from outside a swap (spells, prism burst): mask -> animate -> cascade */
int  play_blast(Play *p, Mask *mk, StepFn step);
/* after an enemy changed the board: redraw with a short shimmer */
void play_settle(Play *p, StepFn step);
void play_idle_tick(Play *p);            /* hints after a while */
void play_anim_frame(Play *p, int ms);   /* redraw + flush + wait */


#include "pad.h"
extern const PadKey PLAY_PAD[];          /* a gamepad's buttons over a board */

#endif
