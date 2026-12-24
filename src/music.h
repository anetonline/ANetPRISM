/* ANetPRISM -- the soundtrack (src/music_data.c, made by tools/make_music.py) */
#ifndef APR_MUSIC_H
#define APR_MUSIC_H

#include <stddef.h>

typedef struct {
    const char *file;
    const unsigned char *data;
    size_t size;
    long ms;                     /* one time through, for queueing the next copy */
} MusicTrack;

/* MUS_TITLE, MUS_BATTLE, MUS_BOSS (fx.h); NULL for anything else */
const MusicTrack *music_track(int track);

#endif
