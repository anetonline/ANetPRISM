/* ANetPRISM -- game data shared by the modes: regions, the cast, spells,
 * upgrades, and the player's record. */
#ifndef APR_GAME_H
#define APR_GAME_H

#include <stdint.h>
#include "gfx.h"

#define APR_VERSION "1.2.1"
#define APR_NAME    "ANetPRISM"

/* ---------------------------------------------------------------- world */
#define NREGIONS 6                      /* five colors, then the Pale Citadel */
typedef struct {
    const char *name, *lore;
    uint8_t bright, dark;               /* its color when restored */
    int gem;                            /* the gem color it gives back */
} Region;
extern const Region REGIONS[NREGIONS];

/* ---------------------------------------------------------------- enemies */
enum { IN_ATTACK, IN_HEAVY, IN_GLOOM, IN_FROST, IN_DRAIN, IN_HEAL, IN_WARD, IN_CONVERT, IN_COUNT };
typedef struct { uint8_t kind, power, turns, arg; } Intent;   /* arg: CONVERT target color */

typedef struct {
    const char *name, *title, *taunt, *defeat;
    int hp;
    Intent pattern[6];
    int npattern;
    const Sprite *portrait;
    int region, boss;
} EnemyDef;

#define NSTAGES 11                      /* story battles, in order */
extern const EnemyDef ENEMIES[NSTAGES];
const char *intent_name(int kind);
void intent_text(const Intent *in, char *out, int n);   /* "Claw 9" etc. */

/* ---------------------------------------------------------------- spells */
enum { SP_FIREBOLT, SP_TIDEWARD, SP_BLOOM, SP_SUNBURST, SP_STILLNESS, NSPELLS };
typedef struct { const char *name, *desc; int cost; uint8_t color; } SpellDef;
extern const SpellDef SPELLS[NSPELLS];
#define PRISM_FULL 12                   /* Amethyst charge for a Prism Burst */

/* ---------------------------------------------------------------- upgrades */
enum { UP_VITALITY, UP_EDGE, UP_WARD, UP_WELL, NUPGRADES };
typedef struct { const char *name, *desc; int base_cost, max; } UpgradeDef;
extern const UpgradeDef UPGRADES[NUPGRADES];
int upgrade_cost(int which, int level);

/* ---------------------------------------------------------------- daily */
typedef struct { const char *name, *desc; } DailyRule;
#define NDAILY 7
extern const DailyRule DAILY_RULES[NDAILY];
#define DAILY_MOVES 30

/* ---------------------------------------------------------------- player */
typedef struct {
    char name[41];
    int  stage;                         /* next story battle (NSTAGES = all done) */
    int  tier;                          /* story run: 0 first, 1+ harder replays */
    long career;                        /* lifetime points (InterBBS "story" board) */
    long shards;                        /* camp currency */
    int  up[NUPGRADES];
    int  heart;                 /* Prism Heart: +2 health a level in Story, without end, once the upgrades are maxed */
    long wins, losses, battles;
    long gauntlet_best;                 /* best Gauntlet score */
    int  gauntlet_wave;                 /* waves in that run */
    long daily_date;                    /* yyyymmdd of the last scored Daily Prism */
    long daily_score;                   /* score on that day */
    long daily_best;                    /* best Daily Prism ever */
    int  daily_done;                    /* scored attempt used today */
    /* settings */
    int  pref_mouse, pref_sound, pref_music, pref_ticker;
    int  pref_color;                    /* 0 auto, 1 16, 2 256, 3 24-bit, 4 HD (fx.h COLOR_*) */
    long first_seen, last_seen;
} Player;

int  player_max_hp(const Player *p);
#define HEART_MAX 9999         /* only so a damaged record can't be absurd */
int  heart_open(const Player *p);
int  heart_cost(int level);
int  player_ruby_power(const Player *p);
int  player_spells(const Player *p);    /* how many spells are known (1..NSPELLS) */

#endif
