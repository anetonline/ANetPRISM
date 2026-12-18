/* ANetPRISM -- terminal extras.  See fx.h.
 *
 * SyncTERM reference: docs/cterm.adoc in the SyncTERM source (Device
 * Attributes, CTerm Device Attributes, DECSET 1003/1006/33/2026, OSC 4/104,
 * the Audio APCs, "ANSI" music).  Every string here was checked against it. */
#include "fx.h"
#include "term.h"
#include "music.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

FxPrefs g_fx = { 1, 1, 1 };

static int s_started = 0, s_mouse = 0, s_hover = 0, s_ice = 0, s_pal = 0, s_synth = 0, s_ansi = 0, s_midi = 0;
static int s_rainbow_active = 0;
static int s_track = MUS_NONE, s_track_uploaded[MUS_COUNT];
static int s_chan = 0, s_temp = 0, s_seen_events = 0;

#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"

/* ------------------------------------------------------------------ */
/*  Detection                                                          */
/* ------------------------------------------------------------------ */
static void collect(int ms)
{
    uint64_t end = term_now() + (uint64_t)ms;
    while (term_now() < end) {
        int k = term_key(50);
        if (k == KEY_HANGUP) return;
        /* replies are consumed inside term_key(); a real key typed this early is dropped */
    }
}

void fx_detect(void)
{
    if (term_local()) {
        /* a local session talks to whatever runs the door: under SyncTERM's
         * shell: connection (the developer's test set-up) that's SyncTERM, so ask
         * anyway; a plain console simply doesn't answer */
    }
    term_ctl("\x1b[c");                               /* Device Attributes */
    {
        uint64_t end = term_now() + 1500;
        while (!g_caps.answered && term_now() < end) collect(50);
    }
    if (!g_caps.cterm) return;
    term_ctl("\x1b[<c");                               /* CTerm feature list */
    if (g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 333))
        term_ctl(APC "Q;midi" ST);                     /* can this session play MIDI? */
    {
        uint64_t end = term_now() + 1200;
        while (!g_caps.ctda && term_now() < end) collect(50);
        collect(300);                                  /* the MIDI answer comes after */
    }
}

/* Audio APCs arrived in SyncTERM 1.10; its CTerm revisions before that are
 * 1.3xx with xx < 29.  2.0 reports revision 2.x. */
static int has_audio_apc(void) { return g_caps.cterm && (g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 329)); }

int fx_ice_on(void) { return s_ice; }
int fx_mouse_on(void) { return s_mouse; }
int fx_hover_on(void) { return s_hover; }
int fx_rainbow_on(void) { return s_pal; }
int fx_sound_kind(void) { return !g_fx.sound ? 0 : s_synth ? 2 : s_ansi ? 1 : 0; }
int fx_music_ok(void) { return s_midi; }

const char *fx_describe(void)
{
    static char buf[90];
    if (g_caps.cterm) snprintf(buf, sizeof buf, "SyncTERM (CTerm %d.%d)%s%s%s", g_caps.rev_major, g_caps.rev_minor,
                               s_synth ? ", synth audio" : s_ansi ? ", ANSI music" : "", s_midi ? ", MIDI" : "",
                               s_ice ? ", iCE color" : "");
    else if (g_caps.answered) snprintf(buf, sizeof buf, "ANSI terminal with mouse reporting");
    else snprintf(buf, sizeof buf, "ANSI terminal (keyboard)");
    return buf;
}

/* ------------------------------------------------------------------ */
/*  Sound                                                              */
/* ------------------------------------------------------------------ */
/* Patch slots 1-40 hold the masters; a sound plays a copy (Queue empties
 * the slot it plays) from slots 100-163, on channels 2-9 in turn so short
 * sounds overlap instead of waiting in one channel's queue. */
typedef struct { const char *wave; int hz, ms, vol; } Patch;
static const Patch PATCHES[SFX_COUNT] = {
    { "SINE_SAW",       330,  45, 35 },   /* swap */
    { "SQ",             110, 140, 30 },   /* not a move */
    { "SINE_HARM",      784, 110, 45 },   /* match (pitched per cascade) */
    { "SINE_SAW_HARM", 1047, 220, 45 },   /* special made */
    { "SINE_SAW_CHORD", 147, 260, 60 },   /* blast */
    { "SINE_SAW_CHORD", 196, 180, 55 },   /* hit the enemy */
    { "SQ",              82, 260, 45 },   /* hurt */
    { "SIN",            660, 160, 40 },   /* shield */
    { "SINE_HARM",      523, 220, 40 },   /* heal */
    { "SINE_SAW_HARM",  440, 320, 50 },   /* spell */
    { "SIN",           1319,  25, 25 },   /* click */
    { "SINE_HARM",      523, 160, 45 },   /* win (a tune: see fx_jingle) */
    { "SINE_SAW",       196, 400, 45 },   /* lose */
};
/* the match chime climbs a pentatonic scale as cascades go on */
static const int CHIME_HZ[8] = { 784, 880, 1047, 1175, 1319, 1568, 1760, 2093 };
#define CHIME_SLOT 60

static void synth(int slot, const char *wave, int hz, int ms)
{
    char b[160];
    snprintf(b, sizeof b, APC "A;Synth;S=%d;W=%s;F=%d;T=%d" ST, slot, wave, hz, ms);
    term_ctl(b);
}

static void play_slot(int slot, int vol)
{
    char b[200];
    int temp = 100 + (s_temp++ % 64), chan = 2 + (s_chan++ % 8);
    snprintf(b, sizeof b, APC "A;Copy;S=%d;D=%d" ST APC "A;Queue;C=%d;S=%d;I=3;O=25;V=%d" ST, slot, temp, chan, temp, vol);
    term_ctl(b);
}

void fx_sfx(int id, int pitch)
{
    if (!s_started || !g_fx.sound || !s_synth || id < 0 || id >= SFX_COUNT) return;
    if (id == SFX_MATCH) {
        if (pitch < 0) pitch = 0;
        if (pitch > 7) pitch = 7;
        play_slot(CHIME_SLOT + pitch, PATCHES[id].vol);
        return;
    }
    play_slot(1 + id, PATCHES[id].vol);
}

/* "ANSI" music: CSI | <music> SO, then SI to undo SO on terminals that
 * don't play it (the CTerm manual's own advice).  MB: background. */
static void ansi_music(const char *tune)
{
    char b[200];
    snprintf(b, sizeof b, "\x1b[|MB%s\x0e\x0f", tune);
    term_ctl(b);
}

void fx_jingle(int win)
{
    if (!s_started || !g_fx.sound) return;
    if (s_synth) {
        static const int up[5] = { 523, 659, 784, 1047, 1319 }, down[4] = { 392, 330, 262, 196 };
        int i;
        char b[200];
        /* queued on one channel, so the notes follow each other */
        for (i = 0; i < (win ? 5 : 4); i++) {
            synth(170 + i, win ? "SINE_HARM" : "SINE_SAW", win ? up[i] : down[i], win ? (i == 4 ? 520 : 130) : 230);
            snprintf(b, sizeof b, APC "A;Queue;C=10;S=%d;I=3;O=30;V=%d" ST, 170 + i, win ? 45 : 40);
            term_ctl(b);
        }
    } else if (s_ansi) {
        ansi_music(win ? "T180L16O4CEG>C8.<G>C2" : "T120L8O3GE-C<G2");
    }
}

/* ------------------------------------------------------------------ */
/*  Music (SyncTERM 2.0 MIDI)                                          */
/* ------------------------------------------------------------------ */
static void b64(const unsigned char *in, size_t n, char *out)
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i, o = 0;
    for (i = 0; i + 2 < n; i += 3) {
        out[o++] = T[in[i] >> 2]; out[o++] = T[((in[i] & 3) << 4) | (in[i + 1] >> 4)];
        out[o++] = T[((in[i + 1] & 15) << 2) | (in[i + 2] >> 6)]; out[o++] = T[in[i + 2] & 63];
    }
    if (n - i == 1) { out[o++] = T[in[i] >> 2]; out[o++] = T[(in[i] & 3) << 4]; out[o++] = '='; out[o++] = '='; }
    else if (n - i == 2) { out[o++] = T[in[i] >> 2]; out[o++] = T[((in[i] & 3) << 4) | (in[i + 1] >> 4)]; out[o++] = T[(in[i + 1] & 15) << 2]; out[o++] = '='; }
    out[o] = 0;
}

static void queue_track(int track)
{
    const MusicTrack *m = music_track(track);
    char b[200];
    if (!m) return;
    if (!s_track_uploaded[track]) {
        /* store the file in this BBS's SyncTERM cache, once per session */
        size_t n = strlen(APC "C;S;") + strlen(m->file) + 1 + (m->size + 2) / 3 * 4 + strlen(ST) + 1;
        char *s = malloc(n);
        if (!s) return;
        snprintf(s, n, APC "C;S;%s;", m->file);
        b64(m->data, m->size, s + strlen(s));
        strcat(s, ST);
        term_ctl(s);
        free(s);
        s_track_uploaded[track] = 1;
    }
    snprintf(b, sizeof b, APC "A;QueueMIDI;%s" ST APC "A;Update;C=0" ST, m->file);
    term_ctl(b);
}

void fx_music(int track)
{
    if (!s_started || !s_midi) return;
    if (!g_fx.music) track = MUS_NONE;
    if (track == s_track) return;
    s_track = MUS_NONE;
    term_ctl(APC "A;Flush;C=0;O=400" ST);
    if (track != MUS_NONE) { s_track = track; queue_track(track); }
}

void fx_poll(void)
{
    if (!s_started) return;
    /* channel 0 went idle: the track ended, so start it again */
    if (g_caps.audio_events != s_seen_events) {
        s_seen_events = g_caps.audio_events;
        if (g_caps.audio_chan == 0 && g_caps.audio_state == 0 && s_track != MUS_NONE && s_midi && g_fx.music)
            queue_track(s_track);
    }
}

/* ------------------------------------------------------------------ */
/*  Palette rainbow                                                    */
/* ------------------------------------------------------------------ */
static const char *HUES[12] = {
    "ff/30/30", "ff/70/20", "ff/b0/20", "ff/e8/40", "b0/f0/30", "40/e0/50",
    "30/e0/c0", "40/c0/ff", "50/80/ff", "80/60/ff", "c0/50/ff", "ff/40/b0" };
/* entries 4 6 2 3 1 5 = red brown green cyan blue magenta: a rainbow in
 * that order, drawn by art.c with those dark colors */
static const int RAINBOW_IDX[6] = { 4, 6, 2, 3, 1, 5 };

void fx_rainbow(int phase)
{
    char b[300];
    size_t n = 0;
    int i;
    if (!s_started || !s_pal) return;
    n += (size_t)snprintf(b + n, sizeof b - n, "\x1b]4");
    for (i = 0; i < 6; i++)
        n += (size_t)snprintf(b + n, sizeof b - n, ";%d;rgb:%s", RAINBOW_IDX[i], HUES[((i * 2) + 12 - (phase % 12)) % 12]);
    snprintf(b + n, sizeof b - n, ST);
    term_ctl(b);
    s_rainbow_active = 1;
}

void fx_rainbow_off(void)
{
    if (!s_rainbow_active) return;
    term_ctl("\x1b]104" ST);
    s_rainbow_active = 0;
}

/* ------------------------------------------------------------------ */
/*  On / off                                                           */
/* ------------------------------------------------------------------ */
void fx_apply_prefs(void)
{
    if (!s_started) return;
    if (s_mouse && !g_fx.mouse) { term_ctl("\x1b[?1003l\x1b[?1000l\x1b[?1006l"); s_mouse = s_hover = 0; }
    else if (!s_mouse && g_fx.mouse && g_caps.answered) {
        s_mouse = 1;
        s_hover = g_caps.cterm;                       /* any-event tracking: SyncTERM only */
        term_ctl(s_hover ? "\x1b[?1003h\x1b[?1006h" : "\x1b[?1000h\x1b[?1006h");
    }
    if (!g_fx.music && s_track != MUS_NONE) fx_music(MUS_NONE);
}

void fx_start(void)
{
    int i;
    s_started = 1;
    s_mouse = s_hover = 0;
    fx_apply_prefs();
    if (g_caps.cterm) {
        s_ice = 1;                                    /* every CTerm does DECSET 33 */
        /* 33: blink means bright background.  35: and doesn't blink the
           text as well -- SyncTERM 2.0 treats the two separately, so without
           it every bright-background cell flashes its text on and off. */
        term_ctl("\x1b[?33h\x1b[?35h");
        term_set_ice(1);
        s_pal = !g_caps.ctda || g_caps.pal;
        if (g_caps.rev_major >= 2) term_set_sync(1);  /* synchronized output: 2.0 */
        s_synth = has_audio_apc();
        s_ansi = !s_synth;
        s_midi = g_caps.midi == 1;
    }
    if (s_synth) {
        for (i = 0; i < SFX_COUNT; i++) synth(1 + i, PATCHES[i].wave, PATCHES[i].hz, PATCHES[i].ms);
        for (i = 0; i < 8; i++) synth(CHIME_SLOT + i, "SINE_HARM", CHIME_HZ[i], 120);
    }
}

void fx_stop(void)
{
    if (!s_started) return;
    if (s_mouse) term_ctl("\x1b[?1003l\x1b[?1000l\x1b[?1006l");
    if (s_ice) term_ctl("\x1b[?35l\x1b[?33l");
    if (s_rainbow_active || s_pal) term_ctl("\x1b]104" ST);
    {
        int music = s_midi && s_track != MUS_NONE;
        if (music) term_ctl(APC "A;Flush;C=0;O=300" ST);
        s_track = MUS_NONE;
        /* SyncTERM answers the fade with "channel idle" (ESC[=7;0;0n), and
         * mouse reports may be in flight: read them here, or the BBS's menu
         * gets them as typed keys after the door has gone (a stray "7") */
        if (music || s_mouse) term_drain(music ? 1500 : 300, music);
    }
    s_started = 0;
    s_mouse = s_hover = s_ice = 0;
    term_set_ice(0);
    term_set_sync(0);
}
