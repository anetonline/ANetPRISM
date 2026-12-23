/* ANetPRISM -- InterBBS score sharing through the A-Net Score Hub
 * (https://scores.a-net.online), the same hub and protocol PUMPKO uses.
 *
 * The door only appends to data/interbbs-outbox.tsv and reads the cached
 * leaderboards; the network work is done by `anetprism --sync`, which the door
 * starts in the background on launch and on exit (and a sysop may also run
 * from cron or the Task Scheduler).  Hub configuration: hub/sync.json. */
#ifndef APR_IBBS_H
#define APR_IBBS_H
#include <stddef.h>

#define IBBS_GAME     "anetprism"
#define IBBS_HUB      "https://scores.a-net.online"
#define IBBS_CONFIG   "hub/sync.json"
#define IBBS_OUTBOX   "data/interbbs-outbox.tsv"

/* the boards ANetPRISM keeps on the hub */
#define IBBS_STORY    "story"     /* career points (they only ever grow) */
#define IBBS_DAILY    "daily"     /* best Daily Prism score */
#define IBBS_GAUNTLET "gauntlet"  /* best Gauntlet run */
/* The hub keeps each player's best "daily" score for ever.  A hub that also
 * keeps it per UTC day answers ?mode=daily&day=yyyymmdd with that day's
 * board and echoes "day"; the door caches that as this board.  Against an
 * older hub there is no such board, and the Hall of Fame shows the daily
 * board for what it is: everyone's best Daily Prism, of any day. */
#define IBBS_DAILY_TODAY "daily-today"

typedef struct { char bbs[33], player[33]; long score; } IbbsRow;
typedef struct { char url[256], game[49], bbs[65], secret[160], chat_url[256]; } IbbsCfg;

int ibbs_queue_date(const char *player,long score,const char *board,long date);
int  ibbs_enabled(void);                                    /* hub/sync.json present */
int ibbs_queue(const char *player, long score, const char *board);
int  ibbs_board(const char *board, IbbsRow *rows, int max, long *age_s);   /* cached copy */
long ibbs_board_day(const char *board);                    /* yyyymmdd a per-day cache is for, 0 none */
void ibbs_spawn_sync(void);                                 /* background, never blocks */
void ibbs_nudge(void);                                      /* a sync soon after a new score (at most once a minute) */
void ibbs_quiet(void);                                      /* the door: never print */

/* command-line tools; returns the exit code, or -1 if argv isn't one */
int  ibbs_cli(int argc, char *argv[]);

/* shared with chat.c */
int   ibbs_load_cfg(IbbsCfg *c);
char *ibbs_http(const char *url, const char *body, const char *sig, long *status);
int   ibbs_json_str(const char *s, const char *key, char *out, size_t cap);
int   ibbs_json_num(const char *s, const char *key, long long *v);
int   ibbs_json_escape(const char *src, char *dst, size_t cap);

#endif
