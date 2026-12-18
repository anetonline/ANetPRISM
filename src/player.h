/* ANetPRISM -- player records (data/players/) and the local scores index
 * (data/scores.tsv). */
#ifndef APR_PLAYER_H
#define APR_PLAYER_H

#include "game.h"

void player_new(Player *p, const char *name);
int  player_load(Player *p, const char *name);           /* 1 loaded, 0 absent, -1 unsafe/unreadable */
int  player_save(const Player *p);                       /* atomically persists the authoritative record */
int  player_exists(const char *name);
void player_rename(const char *from, const char *to);    /* the names.c migrate hook */
/* one caller per record at a time (two nodes, one player) */
int  player_lock(const char *name);                      /* 0: in use elsewhere */
void player_unlock(void);

long today_utc(void);                                    /* yyyymmdd */
void today_text(char *out, int n);                       /* "Wed Dec 9" */

typedef struct { char name[41]; long career, daily, gauntlet; int stage, tier; long daily_date; } ScoreRow;
/* sorted by the field: 0 career, 1 today's daily, 2 gauntlet; returns the count */
int  scores_load(ScoreRow *rows, int max, int by);

int scores_rebuild(void);
int scores_daily_rank(const char *name, long score, long date, int *total);
#endif
