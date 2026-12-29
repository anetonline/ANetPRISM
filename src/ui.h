/* ANetPRISM -- shared screen pieces: title bar, bars, popups, dialogs,
 * clickable buttons, the chat ticker. */
#ifndef APR_UI_H
#define APR_UI_H

#include <stdint.h>

void ui_header(const char *left, const char *right, uint8_t accent);
void ui_footer(const char *keys);
void ui_bar(int x, int y, int w, long val, long max, uint8_t full, uint8_t empty);
void ui_ticker(int y);                  /* newest lobby line, if chat is on */
void ui_ticker_enable(const int *flag); /* the player's setting */
/* 256 colors: the player's setting (fx.h COLOR_*), applied now.  The V key
 * in every mode calls ui_color_toggle(), which flips 16 / 256 colors. */
void ui_color_enable(int *pref);
void ui_color_toggle(void);
const char *ui_color_name(int pref);     /* "Auto (256)", "16 colors", ... */

/* floating text (damage numbers...) */
void ui_pop(int x, int y, uint8_t attr, const char *fmt, ...);
void ui_pop_note(int x, int y, uint8_t attr, const char *fmt, ...);   /* the same, long enough to read a sentence */
void ui_pops_draw(void);                /* call every frame; they rise and fade */
void ui_pops_clear(void);

/* buttons: registered while drawing a screen, hit-tested on a click */
void ui_buttons_reset(void);
void ui_button(int x, int y, int w, int id);
int  ui_button_at(int x, int y);        /* id, or -1 */

/* modal message box over the current screen; returns the key (or 'Y'/'N'
 * for clicks on the yes/no buttons when ask is set) */
extern int g_ui_pad_keys;               /* 1: dialogs take pad_play_keys() instead of A and B */
int  ui_dialog(const char *title, const char *const *lines, int nlines, uint8_t accent, int ask, int wait_ms);
int  ui_confirm(const char *question);
void ui_text_input(int x, int y, int w, char *buf, int cap, uint8_t attr);   /* draws a field */

/* waits for a key or a click, keeping music and chat alive */
/* Animation clock: ui_ticks() returns how many whole periods have passed
   since the last call (0 if none), so animations run at the same speed
   however often the loop wakes (mouse motion wakes it constantly).
   ui_tick_left() is how long to wait for input before the next one. */
int  ui_ticks(uint64_t *next, int period_ms);
int  ui_tick_left(const uint64_t *next, int period_ms);
int  ui_wait(int ms);
void ui_wrap(int x, int y, int w, const char *text, uint8_t attr, int max_rows);
void ui_comma(long v, char *out, int n);

#endif
