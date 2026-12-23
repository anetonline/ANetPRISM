/* ANetPRISM -- pixel layer.
 *
 * An 80x48 pixel canvas over the 80x24 screen: every text cell holds two
 * pixels, drawn with the CP437 half blocks (0xDF upper, 0xDC lower).
 * gfx_resolve_rect() turns part of the canvas into cells in term.c's back
 * buffer, so text and pictures can share a screen.  Bright pixels in both
 * halves of a cell need iCE color (bright backgrounds); without it the cell
 * keeps the thinner feature (see gfx.c). */
#ifndef APR_GFX_H
#define APR_GFX_H

#include <stdint.h>
#include "term.h"

#define PX_W 80
#define PX_H 48
#define PX_NONE 0xFF                 /* transparent in sprites */

extern Color g_px[PX_H][PX_W];        /* any Color (term.h); PX_NONE is transparent */

void gfx_clear(Color c);
void gfx_plot(int x, int y, Color c);
Color gfx_get(int x, int y);
void gfx_hline(int y, int x0, int x1, Color c);      /* inclusive, clipped */
void gfx_rect(int x, int y, int w, int h, Color c);
void gfx_line(int x0, int y0, int x1, int y1, Color c);
void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, Color c);   /* filled */

/* Pixel rows py..py+2*rows-1, columns px..px+cols-1 become text cells at
 * (col, row) (1-based), cols x rows cells.  py must be even. */
void gfx_resolve_rect(int px, int py, int cols, int rows, int col, int row);
void gfx_resolve_all(void);

/* Sprites: rows of characters, '.' transparent, '0'-'9' 'a'-'f' a DOS color. */
typedef struct { int w, h; const char *const *rows; } Sprite;
void gfx_sprite(const Sprite *s, int x, int y, int flip);
void gfx_sprite_tint(const Sprite *s, int x, int y, Color c);   /* every opaque pixel one color */

/* 5x7 pixel font (A-Z 0-9 and a few signs), scaled sx by sy.  A shadow of
 * PX_NONE means none.  grad (may be NULL) colors each of the 7*sy rows. */
int  gfx_text(int x, int y, const char *s, int sx, int sy, Color c, Color shadow);
int  gfx_text_grad(int x, int y, const char *s, int sx, int sy, const Color *grad, Color shadow);
int  gfx_text_w(const char *s, int sx);

#endif
