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
void     term_flush_input(void);
void     term_drain(int max_ms, int want_audio);   /* on exit: swallow late terminal reports */
uint64_t term_now(void);                 /* milliseconds, monotonic */
void     term_sleep(int ms);
int      term_online(void);
int      term_local(void);               /* sysop's local session */

#endif
