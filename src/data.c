/* ANetPRISM -- game data.  All names, lore and creatures are original. */
#include "game.h"
#include "board.h"
#include "term.h"
#include "portraits.h"
#include <stdio.h>

const Region REGIONS[NREGIONS] = {
    { "Ember Wastes",   "Cinder plains where the first red was stolen.",           LRED,     RED,     GEM_RUBY },
    { "Tidemere",       "A drowned harbor; its blue sank with the lanterns.",      LBLUE,    BLUE,    GEM_SAPPHIRE },
    { "Verdant Hollow", "A forest that forgot how to be green.",                   LGREEN,   GREEN,   GEM_EMERALD },
    { "Sunspire",       "A brass city that sold its gold for a crown of light.",   YELLOW,   BROWN,   GEM_TOPAZ },
    { "Violet Reach",   "Where violet sleeps inside a dreaming wyrm.",             LMAGENTA, MAGENTA, GEM_AMETHYST },
    { "Pale Citadel",   "The Hueless King's throne. Every color ends here.",       WHITE,    DGRAY,   GEM_DIAMOND },
};

#define A(p, t) { IN_ATTACK, p, t, 0 }
#define H(p, t) { IN_HEAVY, p, t, 0 }
#define G(p, t) { IN_GLOOM, p, t, 0 }
#define F(p, t) { IN_FROST, p, t, 0 }
#define D(p, t) { IN_DRAIN, p, t, 0 }
#define HL(p, t) { IN_HEAL, p, t, 0 }
#define W(p, t) { IN_WARD, p, t, 0 }
#define C(p, t, to) { IN_CONVERT, p, t, to }

const EnemyDef ENEMIES[NSTAGES] = {
    { "Cinder Imp", "a spark with a grudge",
      "Ooh, shiny! Gimme those reds!", "Fizzle... my fire...",
      70, { A(6, 2), A(6, 2), G(2, 2) }, 3, &PORTRAIT_IMP, 0, 0 },
    { "Ashmaw the Smoldering", "guardian of the Ember Wastes",
      "I swallowed the red. I'll swallow you too.", "The red... burns on the way out!",
      150, { A(9, 2), G(4, 3), H(16, 3) }, 3, &PORTRAIT_ASHMAW, 0, 1 },
    { "Drowned Lantern", "a light that went under",
      "Come down to the dark water...", "...the light... rises...",
      120, { F(3, 2), A(9, 2), D(3, 2) }, 3, &PORTRAIT_LANTERN, 1, 0 },
    { "Queen Brine", "sovereign of Tidemere",
      "Blue is mine. The tide answers ME.", "The sea... gives back what it took.",
      210, { C(5, 2, GEM_SAPPHIRE), A(12, 2), F(4, 2), H(20, 3) }, 4, &PORTRAIT_BRINE, 1, 1 },
    { "Thornling", "a bramble that bites",
      "Prick, prick, prick!", "Wilting... wilting...",
      160, { A(11, 2), A(11, 2), G(3, 2) }, 3, &PORTRAIT_THORN, 2, 0 },
    { "The Rootmother", "the hollow's oldest grief",
      "Sleep, child. Let the roots hold you.", "Green... I remember green.",
      270, { HL(25, 3), F(5, 2), A(14, 2), H(24, 3) }, 4, &PORTRAIT_ROOT, 2, 1 },
    { "Brass Sentinel", "a clockwork gatekeeper",
      "HALT. COLOR IS CONTRABAND.", "SYSTEM... GOLDEN... FAULT.",
      220, { W(20, 2), A(13, 2), A(13, 2) }, 3, &PORTRAIT_BRASS, 3, 0 },
    { "Solarch Vexx", "lord of the Sunspire",
      "Kneel before the only light that matters.", "My crown... is just brass?",
      330, { D(5, 2), H(28, 3), W(25, 2), A(16, 2) }, 4, &PORTRAIT_SOLARCH, 3, 1 },
    { "Moth of Dusk", "it eats the evening light",
      "Flutter... flutter... dim.", "Drawn... to your flame...",
      270, { C(4, 2, GEM_AMETHYST), G(4, 2), A(15, 2) }, 3, &PORTRAIT_MOTH, 4, 0 },
    { "The Dreaming Wyrm", "violet's sleeping keeper",
      "You walk inside my dream, little prism.", "...I wake... and the violet flies free.",
      420, { G(5, 2), H(30, 3), F(5, 2), A(18, 2), HL(30, 3) }, 5, &PORTRAIT_WYRM, 4, 1 },
    { "The Hueless King", "thief of every color",
      "Color is noise. I am the silence after.", "No... the light... it splits...!",
      620, { D(6, 2), G(6, 2), H(34, 3), C(6, 2, 0xFF), A(20, 2), F(6, 2) }, 6, &PORTRAIT_KING, 5, 1 },
};

const char *intent_name(int kind)
{
    static const char *N[IN_COUNT] = { "Attack", "Heavy blow", "Gloom", "Frost", "Drain", "Mend", "Ward", "Recolor" };
    return kind >= 0 && kind < IN_COUNT ? N[kind] : "?";
}

void intent_text(const Intent *in, char *out, int n)
{
    static const char *GEMN[NCOLORS] = { "Ruby", "Sapphire", "Emerald", "Topaz", "Amethyst", "Diamond" };
    switch (in->kind) {
        case IN_ATTACK:  snprintf(out, (size_t)n, "Attack %d", in->power); break;
        case IN_HEAVY:   snprintf(out, (size_t)n, "Heavy blow %d", in->power); break;
        case IN_GLOOM:   snprintf(out, (size_t)n, "Gloom %d gems", in->power); break;
        case IN_FROST:   snprintf(out, (size_t)n, "Freeze %d gems", in->power); break;
        case IN_DRAIN:   snprintf(out, (size_t)n, "Drain %d spark", in->power); break;
        case IN_HEAL:    snprintf(out, (size_t)n, "Mend %d", in->power); break;
        case IN_WARD:    snprintf(out, (size_t)n, "Ward %d", in->power); break;
        case IN_CONVERT:
            if (in->arg < NCOLORS) snprintf(out, (size_t)n, "%d gems to %s", in->power, GEMN[in->arg]);
            else snprintf(out, (size_t)n, "Unmake %d gems", in->power);
            break;
        default: snprintf(out, (size_t)n, "?");
    }
}

const SpellDef SPELLS[NSPELLS] = {
    { "Firebolt",  "Deal 14 damage (+2 per Ruby Edge)",          5, LRED },
    { "Tide Ward", "Gain 16 shield",                              4, LBLUE },
    { "Bloom",     "Restore 20 health",                           5, LGREEN },
    { "Sunburst",  "Clear all gloom and frost, deal 8",           7, YELLOW },
    { "Stillness", "The enemy waits 2 more turns",                6, LMAGENTA },
};

const UpgradeDef UPGRADES[NUPGRADES] = {
    { "Vitality",     "+10 maximum health",                 20, 8 },
    { "Ruby Edge",    "+1 damage per Ruby, Firebolt +2",    30, 5 },
    { "Sapphire Skin","Start each battle with +6 shield",   25, 5 },
    { "Spark Well",   "Start each battle with +1 spark",    25, 4 },
};

int upgrade_cost(int which, int level) { return UPGRADES[which].base_cost * (level + 1) + 5 * level * level; }

const DailyRule DAILY_RULES[NDAILY] = {
    { "Ruby Rush",        "Rubies score triple." },
    { "Gloomfall",        "Ten gloom stones to break, 150 each." },
    { "Frost Morning",    "Fourteen frozen gems; thaw them for 80 each." },
    { "Prism Day",        "Start with two Prisms on the board." },
    { "Diamond Vein",     "Diamonds fall twice as often, 60 each." },
    { "Cascade Carnival", "Cascades multiply twice as fast." },
    { "Sapphire Sea",     "A sea of blue: Sapphires everywhere, worth double." },
};

int player_max_hp(const Player *p) { return 80 + 10 * p->up[UP_VITALITY] + 10 * (p->tier > 3 ? 3 : p->tier) + 2 * p->heart; }
int heart_open(const Player *p)
{
    int i;
    for (i = 0; i < NUPGRADES; i++) if (p->up[i] < UPGRADES[i].max) return 0;
    return 1;
}
int heart_cost(int level) { return 60 + 15 * level; }
int player_ruby_power(const Player *p) { return 4 + p->up[UP_EDGE]; }
int player_spells(const Player *p)
{
    /* Firebolt from the start; each restored color teaches one more */
    int n = 1 + p->stage / 2;
    if (p->tier > 0) n = NSPELLS;
    return n > NSPELLS ? NSPELLS : n;
}
