/* ANetPRISM -- terminal layer: an 80x24 cell buffer that sends only what
 * changed since the last frame, input (keys, mouse, terminal replies), and
 * timing.  Screen output goes through od_disp_emu() so the sysop's local
 * window shows what the caller sees; invisible control strings (audio,
 * palette, queries) go to the caller only, through term_ctl(). */
#ifndef APR_TERM_H
#define APR_TERM_H

#include <stdint.h>
#include <stddef.h>

#define SCR_W 80
#define SCR_H 24

/* DOS color numbers. Attribute = fg | (bg << 4); bg 8-15 needs iCE color
 * (term_set_ice), otherwise it is shown as its dark twin. */
enum { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, GRAY,
       DGRAY, LBLUE, LGREEN, LCYAN, LRED, LMAGENTA, YELLOW, WHITE };
#define ATTR(fg, bg) ((uint8_t)((fg) | ((bg) << 4)))

/* 256-color mode.  An extended color is 0-15 (the DOS colors above) or
 * 16-254 (the xterm 256-color cube and gray ramp; 255 is left out so it can
 * stay "transparent" in the pixel layer).  Cells and pixels may always hold
 * extended colors: with 256-color output off they are shown as the nearest
 * DOS color, so a screen drawn for 256 colors still reads on any terminal. */
#define XC(r, g, b) ((uint8_t)(16 + 36 * (r) + 6 * (g) + (b)))   /* r, g, b: 0-5 */
#define XGRAY(n)    ((uint8_t)(232 + (n)))                       /* n: 0 (near black) - 22 */

/* 24-bit color.  A Color is an extended color (0-255, above) or, with bit
 * 24 set, an RGB one.  Shown as the nearest xterm color in 256-color mode,
 * and the nearest DOS color in 16. */
typedef uint32_t Color;
#define TC(r, g, b) ((Color)(0x1000000u | ((uint32_t)((r) & 255) << 16) | ((uint32_t)((g) & 255) << 8) | (uint32_t)((b) & 255)))
#define TC_IS(c)    (((c) & 0x1000000u) != 0)
#define TC_R(c)     ((int)(((c) >> 16) & 255))
#define TC_G(c)     ((int)(((c) >> 8) & 255))
#define TC_B(c)     ((int)((c) & 255))

enum { DEPTH_16 = 16, DEPTH_256 = 256, DEPTH_24BIT = 24 };
void     term_set_depth(int depth);      /* DEPTH_*: what SGR the terminal gets */
int      term_depth(void);
int      term_256(void);                 /* 256 colors or more */
int      term_24bit(void);               /* 24-bit color */
uint8_t  term_dos_of(uint8_t xc);        /* the nearest DOS color */
uint8_t  term_x256_of(Color c);          /* the nearest extended color */
void     term_rgb_of(Color c, int rgb[3]);   /* any color as RGB */
void     scr_putc2(int x, int y, unsigned char c, Color fg, Color bg);   /* extended / RGB colors */
void     scr_put2(int x, int y, const char *s, Color fg, Color bg);
void     scr_fill2(int x, int y, int w, int h, unsigned char c, Color fg, Color bg);

/* Pixel sprites (SyncTERM PRISM HD): rectangles pasted from the image in
 * SyncTERM's buffer 1 through its mask buffer, over the text.  Register
 * them while drawing a frame (scr_clear() starts a new list); scr_flush()
 * pastes the new or disturbed ones after the text, and redraws the text
 * where one has gone.  A cell that something else is drawn over after its
 * sprite was registered (a dialog, a popup) is left to the text.  All in
 * screen pixels; source and mask in the sheet's. */
void     term_set_blit(int on, int cell_w, int cell_h);
int      term_blit_on(void);
void     scr_blit(int dx, int dy, int w, int h, int sx, int sy, int mx, int my);

/* term_key() results.  Printable keys come back as typed (0x20-0x7E). */
enum {
    KEY_NONE = 0,
    KEY_UP = 256, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_HOME, KEY_END, KEY_PGUP, KEY_PGDN, KEY_DEL,
    KEY_ENTER, KEY_ESC, KEY_BKSP, KEY_TAB,
    KEY_F1,
    KEY_MOUSE,      /* details in g_mouse */
    KEY_HANGUP      /* carrier lost: leave now */
};

typedef struct {
    int x, y;        /* 1-based screen cell */
    int button;      /* 0 left, 1 middle, 2 right, -1 none (motion) */
    int press;       /* a button went down */
    int release;     /* a button came up */
    int motion;      /* the pointer moved */
    int wheel;       /* -1 up, +1 down, 0 none */
} Mouse;
extern Mouse g_mouse;

/* What the caller's terminal told us about itself (see fx.c). */
typedef struct {
    int answered;        /* replied to Device Attributes at all */
    int cterm;           /* SyncTERM (CTerm) */
    int rev_major, rev_minor;
    int ctda;            /* CTerm feature list received */
    int pal, ice_ok, pixels, mouse_ok;
    int pads;            /* CTerm feature 9: it can report gamepads (pad.h) */
    int ext_pal;         /* CTerm feature 6: the 256-color (extended) palette */
    int da2, da2_kind, da2_ver;   /* answered Secondary DA (CSI > c): a modern terminal */
    char ident[48];      /* SyncTERM:VER reply, or XTVERSION ("xterm(390)", "WezTerm ...") */
    int cell_w, cell_h;  /* one character cell in pixels (CSI 16 t), 0 unknown */
    char cache[256];     /* the last SyncTERM:C;L listing (names, one per line) */
    int cache_replies;
    int midi;            /* 0 no / unknown, 1 yes */
    int audio_chan, audio_state, audio_events;   /* last channel report, and a count */
} TermCaps;
extern TermCaps g_caps;

void     term_init(void);
void     term_shutdown(void);
void     term_set_ice(int on);           /* bright backgrounds available */
void     term_set_sync(int on);          /* wrap frames in synchronized updates */

void     scr_clear(uint8_t attr);
void     scr_put(int x, int y, const char *s, uint8_t attr);      /* 1-based; CP437 bytes */
void     scr_putc(int x, int y, unsigned char c, uint8_t attr);
void     scr_center(int y, const char *s, uint8_t attr);
void     scr_fill(int x, int y, int w, int h, unsigned char c, uint8_t attr);
void     scr_box(int x, int y, int w, int h, uint8_t attr, const char *title);
void     scr_dbox(int x, int y, int w, int h, uint8_t attr, const char *title);
void     scr_printf(int x, int y, uint8_t attr, const char *fmt, ...);
void     scr_cprintf(int y, uint8_t attr, const char *fmt, ...);
uint8_t  scr_attr(int x, int y);
unsigned char scr_char(int x, int y);
void     scr_flush(void);
void     scr_invalidate(void);           /* next flush repaints everything */

/* Control strings for the caller's terminal only (never the local screen). */
void     term_ctl(const char *s);
void     term_ctl_n(const char *s, size_t n);

int      term_key(int wait_ms);          /* KEY_NONE on timeout */
/* Click targets that stand for a key (the footer's "Q back"): a left click
 * there comes back from term_key() as that key.  Cleared by scr_clear(). */
void     term_hot_add(int x, int y, int w, int key);
int      term_hot_at(int x, int y);       /* the key, or 0 */
void     term_hot_clear_row(int y);
int      term_hot_on_row(int y);          /* any targets on that row */
void     term_flush_input(void);
void     term_drain(int max_ms, int want_audio);   /* on exit: swallow late terminal reports */
uint64_t term_now(void);                 /* milliseconds, monotonic */
void     term_sleep(int ms);
int      term_online(void);
int      term_local(void);               /* sysop's local session */

#endif
