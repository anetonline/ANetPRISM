/* ANetPRISM -- a battle against one enemy (story and gauntlet). */
#ifndef APR_BATTLE_H
#define APR_BATTLE_H

#include "game.h"

enum { BT_STORY, BT_GAUNTLET };
enum { BR_WIN = 1, BR_LOSE = -1, BR_QUIT = 0 };

typedef struct {
    int  mode, stage, tier, wave;       /* stage: ENEMIES index */
    int  hp_in, hp_max;                 /* gauntlet carries health between waves */
    int  ruby_bonus, spark_bonus;       /* gauntlet boons */
    long dealt, shards, turns;          /* results */
    int  hp_out, won;                   /* dealt, shards and won are kept current during the fight */
} BattleSetup;

int battle_run(Player *p, BattleSetup *bs);

#endif
