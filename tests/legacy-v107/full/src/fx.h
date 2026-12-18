/* ANetPRISM -- terminal extras: mouse, bright backgrounds, palette, sound
 * and music.  Everything here is optional and switched on only for a
 * terminal that says it can do it:
 *
 *   any terminal answering Device Attributes  mouse (xterm SGR reports)
 *   SyncTERM (any)                            + hover, iCE color, palette
 *                                               rainbow, ANSI-music jingles
 *   SyncTERM 1.10+ (audio APCs)               + synthesized sound effects
 *   SyncTERM 2.0 with MIDI                    + background music
 *
 * A plain ANSI terminal that answers nothing gets none of it, so it never
 * sees a stray control string. */
#ifndef APR_FX_H
#define APR_FX_H

enum {
    SFX_SWAP, SFX_BAD, SFX_MATCH, SFX_SPECIAL, SFX_BLAST, SFX_HIT, SFX_HURT,
    SFX_SHIELD, SFX_HEAL, SFX_SPELL, SFX_CLICK, SFX_WIN, SFX_LOSE, SFX_COUNT
};
enum { MUS_NONE, MUS_TITLE, MUS_BATTLE, MUS_BOSS, MUS_COUNT };

typedef struct { int mouse, sound, music; } FxPrefs;
extern FxPrefs g_fx;

void fx_detect(void);          /* query the terminal (call once, after term_init) */
void fx_start(void);           /* switch on what's available */
void fx_stop(void);            /* put the caller's terminal back as it was */
void fx_apply_prefs(void);     /* after the player changes a setting */

int  fx_ice_on(void);
int  fx_mouse_on(void);
int  fx_hover_on(void);        /* pointer motion reports */
int  fx_rainbow_on(void);      /* palette cycling */
const char *fx_describe(void); /* one line for the settings screen */
int  fx_sound_kind(void);      /* 0 none, 1 ANSI music jingles, 2 synth */
int  fx_music_ok(void);

void fx_sfx(int id, int pitch);          /* pitch: 0.. for rising chimes */
void fx_jingle(int win);                 /* a short tune: victory / defeat */
void fx_music(int track);                /* MUS_NONE stops */
void fx_poll(void);                      /* call between frames: loops music */

void fx_rainbow(int phase);              /* palette entries 1-6 become a rainbow */
void fx_rainbow_off(void);

#endif
