/* ANetPRISM -- the modes: Story (map, camp), Daily Prism, Gauntlet. */
#ifndef APR_MODES_H
#define APR_MODES_H
#include "game.h"

void story_run(Player *p);
void daily_run(Player *p);
void gauntlet_run(Player *p);
/* record an unfinished run when the door is ending (before_exit) */
void daily_settle(void);
void story_settle(void);              /* a Story battle or a Gauntlet run */
int  daily_rule_today(void);            /* index into DAILY_RULES */
void record_career(Player *p, long points);   /* adds, saves, queues the hub */

#endif
