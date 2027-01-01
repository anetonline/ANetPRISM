/* ANetPRISM -- battles.  See battle.h.
 *
 * Screen (80x24):
 *   row 1        title bar
 *   rows 3-20    the board (cols 1-50, gems at cols 2-49, rows 4-19)
 *   rows 21-22   battle log, under the board
 *   cols 52-79   enemy portrait (rows 4-10), name, health, intent;
 *                the player's health, shield, spark, prism; the spells
 *   row 23       lobby chat ticker
 *   row 24       keys */
#include "battle.h"
#include "board.h"
#include "play.h"
#include "term.h"
#include "gfx.h"
#include "fx.h"
#include "ui.h"
#include "chat.h"
#include "portraits.h"
#include "lobby.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

#define PX 52                           /* right panel column */
#define BTN_SPELL 100
#define BTN_BURST 110
#define BTN_HINT  120
#define BTN_QUIT  121
#define BTN_CHAT  122

typedef struct {
    Play pl;
    Player *p;
    BattleSetup *bs;
    const EnemyDef *e;
    int ehp, emax, eward, ip, countdown;
    Intent cur;
    double hp_scale, atk_scale;
    int hp, maxhp, shield, spark, prism, ruby, nspells;
    int shake, hurt, lunge;
    char log[2][80];
    uint8_t accent, dark;
    int over;
    long dealt, shards;
    int turn;
} Battle;

static void logmsg(Battle *b, uint8_t unused, const char *fmt, ...)
{
    va_list ap;
    (void)unused;
    memcpy(b->log[0], b->log[1], sizeof b->log[0]);
    va_start(ap, fmt);
    vsnprintf(b->log[1], sizeof b->log[1], fmt, ap);
    va_end(ap);
}

static int scaled(const Battle *b, int v) { return (int)(v * b->atk_scale + 0.5); }

/* ------------------------------------------------------------------ */
/*  Drawing                                                            */
/* ------------------------------------------------------------------ */
static void draw_portrait(Battle *b)
{
    int x = PX - 1, y = 6, i, j, dx = b->shake ? ((b->shake & 1) ? 1 : -1) : 0;
    /* backdrop: night sky over the region's glow */
    gfx_rect(x, y, 28, 14, BLACK);
    for (j = 9; j < 14; j++)
        for (i = 0; i < 28; i++)
            if ((i * 7 + j * 3) % (14 - j + 1) == 0 || j >= 12) gfx_plot(x + i, y + j, b->dark);
    gfx_plot(x + 3, y + 1, DGRAY); gfx_plot(x + 23, y + 2, DGRAY); gfx_plot(x + 12, y, DGRAY);
    if (b->hurt > 0 && (b->hurt & 1)) gfx_sprite_tint(b->e->portrait, x + dx - b->lunge, y, WHITE);
    else if (b->ehp <= 0) gfx_sprite_tint(b->e->portrait, x, y, DGRAY);
    else gfx_sprite(b->e->portrait, x + dx - b->lunge, y, 0);
    gfx_resolve_rect(x, y, 28, 7, PX, 4);
}

static void draw_panel(Battle *b)
{
    char t[64];
    int i, y;
    const Region *r = &REGIONS[b->e->region];
    /* region title over the portrait */
    snprintf(t, sizeof t, "%s", b->bs->mode == BT_GAUNTLET ? "THE GAUNTLET" : r->name);
    scr_put(PX + (28 - (int)strlen(t)) / 2, 3, t, ATTR(b->accent, BLACK));
    draw_portrait(b);
    scr_put(PX, 11, b->e->name, ATTR(WHITE, BLACK));
    if (b->e->boss) scr_put(PX + (int)strlen(b->e->name) + 1, 11, "\x04", ATTR(YELLOW, BLACK));
    ui_bar(PX, 12, 18, b->ehp, b->emax, LRED, RED);
    snprintf(t, sizeof t, "%d/%d", b->ehp < 0 ? 0 : b->ehp, b->emax);
    scr_put(PX + 19, 12, t, ATTR(LRED, BLACK));
    {
        Intent in = b->cur;
        in.power = (uint8_t)(in.kind == IN_ATTACK || in.kind == IN_HEAVY ? scaled(b, in.power) : in.power);
        intent_text(&in, t, sizeof t);
        scr_put(PX, 13, "\xAF ", ATTR(b->countdown <= 1 ? LRED : YELLOW, BLACK));
        scr_put(PX + 2, 13, t, ATTR(b->countdown <= 1 ? LRED : YELLOW, BLACK));
        snprintf(t, sizeof t, b->countdown <= 1 ? "NEXT!" : "in %d", b->countdown);
        scr_put(PX + 28 - (int)strlen(t), 13, t, ATTR(b->countdown <= 1 ? WHITE : GRAY, b->countdown <= 1 ? RED : BLACK));
        if (b->eward > 0) { snprintf(t, sizeof t, "\xFE%d", b->eward); scr_put(PX + 25 - (int)strlen(t), 11, t, ATTR(LBLUE, BLACK)); }
    }
    for (i = 0; i < 28; i++) scr_putc(PX + i, 14, i < 3 || i > 24 ? 0xC4 : 0xCD, ATTR(DGRAY, BLACK));
    scr_put(PX, 15, b->p->name, ATTR(LCYAN, BLACK));
    ui_bar(PX, 16, 18, b->hp, b->maxhp, b->hurt < 0 ? WHITE : LGREEN, GREEN);
    snprintf(t, sizeof t, "%d/%d", b->hp, b->maxhp);
    scr_put(PX + 19, 16, t, ATTR(LGREEN, BLACK));
    snprintf(t, sizeof t, "\xFE Shield %-3d  * Spark %d", b->shield, b->spark);
    scr_put(PX, 17, t, ATTR(GRAY, BLACK));
    scr_put(PX, 17, "\xFE", ATTR(LBLUE, BLACK));
    scr_put(PX + 14, 17, "*", ATTR(YELLOW, BLACK));
    /* prism meter */
    scr_put(PX, 18, "Prism", ATTR(LMAGENTA, BLACK));
    ui_bar(PX + 6, 18, PRISM_FULL, b->prism, PRISM_FULL, LMAGENTA, MAGENTA);
    if (b->prism >= PRISM_FULL) {
        uint8_t c = (b->pl.frame / 3) & 1 ? WHITE : LMAGENTA;
        scr_put(PX + 19, 18, "[P]BURST", ATTR(c, MAGENTA));
        ui_button(PX, 18, 28, BTN_BURST);
    }
    /* spells */
    for (i = 0, y = 19; i < NSPELLS && y <= 22; i++, y++) {
        int known = i < b->nspells, can = known && b->spark >= SPELLS[i].cost;
        if (!known) { snprintf(t, sizeof t, "%d  ???", i + 1); scr_put(PX, y, t, ATTR(DGRAY, BLACK)); continue; }
        snprintf(t, sizeof t, "%d %-10s", i + 1, SPELLS[i].name);
        scr_put(PX, y, t, can ? ATTR(SPELLS[i].color, BLACK) : ATTR(DGRAY, BLACK));
        snprintf(t, sizeof t, "%d*", SPELLS[i].cost);
        scr_put(PX + 13, y, t, can ? ATTR(YELLOW, BLACK) : ATTR(DGRAY, BLACK));
        if (can) ui_button(PX, y, 16, BTN_SPELL + i);
    }
    if (b->nspells == NSPELLS) {           /* the fifth spell: the panel ends at row 22, so Stillness sits beside */
        int can = b->spark >= SPELLS[4].cost;
        snprintf(t, sizeof t, "5 Still %d*", SPELLS[4].cost);
        scr_put(PX + 17, 19, t, can ? ATTR(LMAGENTA, BLACK) : ATTR(DGRAY, BLACK));
        if (can) ui_button(PX + 17, 19, 11, BTN_SPELL + 4);
    }
}

static void redraw(void *ctx)
{
    Battle *b = ctx;
    char t[64];
    scr_clear(ATTR(GRAY, BLACK));
    ui_buttons_reset();
    if (b->bs->mode == BT_GAUNTLET) snprintf(t, sizeof t, "Gauntlet - wave %d", b->bs->wave);
    else if (b->bs->tier) snprintf(t, sizeof t, "Prism+%d - battle %d of %d", b->bs->tier, b->bs->stage + 1, NSTAGES);
    else snprintf(t, sizeof t, "Story - battle %d of %d", b->bs->stage + 1, NSTAGES);
    {
        char r[32];
        snprintf(r, sizeof r, "Turn %d", b->turn + 1);
        ui_header(t, r, YELLOW);
    }
    b->pl.frame_color = b->hurt < 0 && (b->pl.frame & 1) ? LRED : b->accent;
    play_draw(&b->pl);
    draw_panel(b);
    scr_printf(2, 21, ATTR(GRAY, BLACK), "%.49s", b->log[0]);       /* the panel starts at column 52 */
    scr_printf(2, 22, ATTR(WHITE, BLACK), "%.49s", b->log[1]);
    ui_ticker(23);
    if (pad_present()) ui_footer("~A pick/swap  ~X hint  ~Y burst  ~L~B ~R~B ~L~T ~R~T ~R~3 spells 1-5  START help  ~B quit");
    else ui_footer("~1-~5 spells  ~P burst  ~H hint  ~C chat  ~V colors  ~? help  ~Q quit");
    ui_button(2, 24, 0, -1);
    ui_pops_draw();
    scr_flush();
}

static void frames(Battle *b, int n, int ms)
{
    int i;
    for (i = 0; i < n; i++) { b->pl.frame++; redraw(b); fx_poll(); term_sleep(ms); }
}

/* ------------------------------------------------------------------ */
/*  Effects                                                            */
/* ------------------------------------------------------------------ */
static void damage_enemy(Battle *b, int dmg, const char *how)
{
    int through;
    if (dmg <= 0) return;
    through = dmg;
    if (b->eward > 0) {
        int soak = b->eward < dmg ? b->eward : dmg;
        b->eward -= soak; through -= soak;
        if (soak) ui_pop(PX + 18, 11, ATTR(LBLUE, BLACK), "-%d\xFE", soak);
    }
    b->ehp -= through;
    b->dealt += through;
    b->bs->dealt = b->dealt;                /* kept current: the line can drop at any moment */
    b->bs->won = b->ehp <= 0;
    if (through > 0) {
        ui_pop(PX + 10, 9, ATTR(WHITE, RED), "-%d", through);
        b->hurt = 4; b->shake = 4;
        fx_sfx(SFX_HIT, 0);
    }
    if (how) logmsg(b, 0, "%s hits %s for %d.", how, b->e->name, dmg);
}

static void on_step(void *ctx, const Clear *c, int step)
{
    Battle *b = ctx;
    double m = 1.0 + 0.25 * step;
    int dmg = (int)(c->gems[GEM_RUBY] * b->ruby * m + c->gems[GEM_DIAMOND] + c->gloom * 3 + 0.5);
    int sh = (int)(c->gems[GEM_SAPPHIRE] * 3 * m + 0.5), he = (int)(c->gems[GEM_EMERALD] * 3 * m + 0.5);
    int sp = c->gems[GEM_TOPAZ], pr = c->gems[GEM_AMETHYST];
    if (step > 0) ui_pop(20 + step * 3 % 12, 12 - step % 4, ATTR(YELLOW, BLACK), "x%g", m);
    if (sh) { b->shield += sh; if (b->shield > 60) b->shield = 60; ui_pop(PX + 2, 17, ATTR(LBLUE, BLACK), "+%d", sh); fx_sfx(SFX_SHIELD, 0); }
    if (he && b->hp < b->maxhp) {
        int was = b->hp;
        b->hp += he; if (b->hp > b->maxhp) b->hp = b->maxhp;
        ui_pop(PX + 19, 15, ATTR(LGREEN, BLACK), "+%d", b->hp - was); fx_sfx(SFX_HEAL, 0);
    }
    if (sp) { b->spark += sp; if (b->spark > 20) b->spark = 20; ui_pop(PX + 16, 17, ATTR(YELLOW, BLACK), "+%d", sp); }
    if (pr) {
        int was = b->prism;
        b->prism += pr; if (b->prism > PRISM_FULL) b->prism = PRISM_FULL;
        if (was < PRISM_FULL && b->prism >= PRISM_FULL) logmsg(b, 0, "The Prism is charged: press P (or click it) to BURST!");
    }
    if (c->gems[GEM_DIAMOND]) b->bs->shards = b->shards += c->gems[GEM_DIAMOND];
    if (c->made) logmsg(b, 0, "A special gem forms!");
    if (c->gloom) logmsg(b, 0, "Gloom shatters (%d).", c->gloom);
    if (dmg) damage_enemy(b, dmg, NULL);
}

static void enemy_acts(Battle *b)
{
    Intent in = b->cur;
    int n, i;
    char t[64];
    intent_text(&in, t, sizeof t);
    b->lunge = 0;
    switch (in.kind) {
        case IN_ATTACK: case IN_HEAVY: {
            int dmg = scaled(b, in.power), soak = b->shield < dmg ? b->shield : dmg;
            for (i = 1; i <= 3; i++) { b->lunge = i; frames(b, 1, 30); }
            b->shield -= soak; dmg -= soak;
            b->hp -= dmg;
            b->lunge = 0;
            if (soak) ui_pop(PX + 2, 17, ATTR(LBLUE, BLACK), "-%d", soak);
            if (dmg > 0) { ui_pop(PX + 19, 15, ATTR(WHITE, RED), "-%d", dmg); b->hurt = -6; fx_sfx(SFX_HURT, 0); }
            logmsg(b, 0, "%s: %s! %s", b->e->name, intent_name(in.kind), dmg > 0 ? "Ouch." : "Your shield holds!");
            for (i = 0; i < 6; i++) { b->hurt = b->hurt < 0 ? b->hurt + 1 : b->hurt; frames(b, 1, 45); }
            b->hurt = 0;
            break;
        }
        case IN_GLOOM: n = board_add_gloom(&b->pl.b, in.power); logmsg(b, 0, "%s spreads gloom over %d gems.", b->e->name, n); break;
        case IN_FROST: n = board_add_frost(&b->pl.b, in.power); logmsg(b, 0, "%s freezes %d gems.", b->e->name, n); break;
        case IN_DRAIN: n = b->spark < in.power ? b->spark : in.power; b->spark -= n; logmsg(b, 0, "%s drains %d spark.", b->e->name, n); break;
        case IN_HEAL: n = b->emax - b->ehp < in.power ? b->emax - b->ehp : in.power; b->ehp += n; ui_pop(PX + 10, 9, ATTR(LGREEN, BLACK), "+%d", n); logmsg(b, 0, "%s mends %d.", b->e->name, n); break;
        case IN_WARD: b->eward += in.power; logmsg(b, 0, "%s raises a ward of %d.", b->e->name, in.power); break;
        case IN_CONVERT:
            if (in.arg < NCOLORS) n = board_convert(&b->pl.b, -1, in.arg, in.power);
            else n = board_add_gloom(&b->pl.b, in.power);
            logmsg(b, 0, "%s: %s!", b->e->name, t);
            play_settle(&b->pl, on_step);
            break;
    }
    if (in.kind == IN_GLOOM || in.kind == IN_FROST) {
        frames(b, 4, 40);
        if (board_ensure_move(&b->pl.b)) { logmsg(b, 0, "The gems shift and settle."); frames(b, 2, 60); }
    }
    b->ip = (b->ip + 1) % b->e->npattern;
    b->cur = b->e->pattern[b->ip];
    b->countdown = b->cur.turns;
}

static void cast(Battle *b, int s)
{
    if (s >= b->nspells || b->spark < SPELLS[s].cost) { fx_sfx(SFX_BAD, 0); return; }
    b->spark -= SPELLS[s].cost;
    fx_sfx(SFX_SPELL, 0);
    switch (s) {
        case SP_FIREBOLT: damage_enemy(b, 14 + 2 * (b->ruby - 4), "Firebolt"); break;
        case SP_TIDEWARD: b->shield += 16; if (b->shield > 60) b->shield = 60; ui_pop(PX + 2, 17, ATTR(LBLUE, BLACK), "+16"); logmsg(b, 0, "Tide Ward: +16 shield."); break;
        case SP_BLOOM: { int was = b->hp; b->hp += 20; if (b->hp > b->maxhp) b->hp = b->maxhp; ui_pop(PX + 19, 15, ATTR(LGREEN, BLACK), "+%d", b->hp - was); logmsg(b, 0, "Bloom restores %d.", b->hp - was); break; }
        case SP_SUNBURST: {
            int gl, fr;
            board_clear_hazards(&b->pl.b, &gl, &fr);
            logmsg(b, 0, "Sunburst! %d gloom and %d frost burn away.", gl, fr);
            damage_enemy(b, 8, NULL);
            play_settle(&b->pl, on_step);
            break;
        }
        case SP_STILLNESS: b->countdown += 2; logmsg(b, 0, "Stillness: %s must wait.", b->e->name); break;
    }
    frames(b, 4, 40);
}

static void burst(Battle *b)
{
    Mask mk;
    int x, y;
    if (b->prism < PRISM_FULL) { fx_sfx(SFX_BAD, 0); return; }
    b->prism = 0;
    fx_sfx(SFX_BLAST, 0);
    logmsg(b, 0, "PRISM BURST! Light splits across the board!");
    damage_enemy(b, 20 + 2 * b->ruby, NULL);
    /* an X across the board, and every hazard */
    memset(&mk, 0, sizeof mk);
    for (y = 0; y < BH; y++) for (x = 0; x < BW; x++)
        if (x == y || x == BW - 1 - y || b->pl.b.g[y][x].t == GEM_GLOOM || b->pl.b.g[y][x].ice) mk.m[y][x] = 1;
    play_blast(&b->pl, &mk, on_step);
}

/* ------------------------------------------------------------------ */
static void show_help(Battle *b)
{
    static const char *L[] = {
        "Swap two neighboring gems to line up 3 or more of a color.",
        "Mouse: click a gem, then its neighbor (or drag). Keys: arrows",
        "move, Space picks a gem, then an arrow swaps it that way.",
        "",
        "\x1e Ruby  attacks      \xFE Sapphire  shields   \x03 Emerald heals",
        "\x04 Topaz  sparks spells \xE9 Amethyst  charges the Prism",
        "\x1f Diamond  shards to spend at camp (and a little damage)",
        "",
        "4 in a line: a Flare (clears a row or column). L or T: a Nova",
        "(3x3). 5 in a line: a Prism - swap it to clear one color.",
        "Gloom stones break when a gem beside them clears. Frozen gems",
        "can't be moved, but still match. Cascades multiply everything.",
        "",
        "V cycles 16 / 256 / 24-bit / HD color at any time.",
    };
    (void)b;
    ui_dialog("How to fight", L, (int)(sizeof L / sizeof L[0]), LCYAN, 0, -1);
}

static void victory(Battle *b)
{
    int i;
    b->ehp = 0;
    fx_jingle(1);
    for (i = 0; i < 10; i++) frames(b, 1, 60);
}

int battle_run(Player *p, BattleSetup *bs)
{
    Battle B, *b = &B;
    const EnemyDef *e = &ENEMIES[bs->stage];
    int k;
    uint64_t last_key, anim = 0;
    memset(b, 0, sizeof *b);
    b->p = p; b->bs = bs; b->e = e;
    bs->dealt = bs->shards = 0; bs->won = 0;
    b->hp_scale = 1.0 + 0.35 * bs->tier;
    b->atk_scale = 1.0 + 0.25 * bs->tier;
    if (bs->mode == BT_GAUNTLET) {
        b->hp_scale = 0.55 + 0.13 * bs->wave;
        b->atk_scale = 0.7 + 0.09 * bs->wave;
        b->maxhp = bs->hp_max; b->hp = bs->hp_in;
        b->ruby = 5 + bs->ruby_bonus; b->nspells = NSPELLS; b->spark = 2 + bs->spark_bonus;
    } else {
        b->maxhp = player_max_hp(p); b->hp = b->maxhp;
        b->ruby = player_ruby_power(p);
        b->nspells = player_spells(p);
        b->shield = 6 * p->up[UP_WARD];
        b->spark = p->up[UP_WELL];
    }
    b->emax = b->ehp = (int)(e->hp * b->hp_scale + 0.5);
    b->cur = e->pattern[0];
    b->countdown = b->cur.turns + 1;            /* a free turn to start */
    b->accent = REGIONS[e->region].bright;
    b->dark = REGIONS[e->region].dark;
    if (b->dark == DGRAY) b->dark = BLUE;
    board_seed(&b->pl.b, (uint32_t)(term_now() ^ (uint64_t)bs->stage * 2654435761u ^ (uint64_t)bs->wave * 40503u));
    board_fill(&b->pl.b);
    play_init(&b->pl, 2, 4, redraw, b);
    b->pl.frame_color = b->accent;
    ui_pops_clear();
    logmsg(b, 0, "%s, %s, appears!", e->name, e->title);
    logmsg(b, 0, "\"%s\"", e->taunt);
    fx_music(e->boss ? MUS_BOSS : MUS_BATTLE);
    chat_set_location(0);
    redraw(b);
    last_key = term_now();

    while (!b->over) {
        Move mv;
        int r, n;
        pad_play_keys(PLAY_PAD); pad_mode(PAD_PLAY);
        k = term_key(ui_tick_left(&anim, 90));
        pad_mode(PAD_MENU);
        fx_poll();
        if (k == KEY_HANGUP) { b->over = 2; break; }
        if ((n = ui_ticks(&anim, 90)) > 0) {          /* animate by the clock, not per wake-up */
            play_idle_tick(&b->pl);
            b->pl.frame += (unsigned)n;
            b->shake = b->shake > n ? b->shake - n : 0;
            b->hurt = b->hurt > n ? b->hurt - n : 0;
            redraw(b);
        }
        if (k == KEY_NONE) {
            if (term_now() - last_key > 5 * 60 * 1000) { b->over = 2; break; }   /* walked away */
            continue;
        }
        last_key = term_now();
        r = play_input(&b->pl, k, &mv);
        if (r == MV_CLICK) {
            int id = ui_button_at(mv.mx, mv.my);
            if (id >= BTN_SPELL && id < BTN_SPELL + NSPELLS) cast(b, id - BTN_SPELL);
            else if (id == BTN_BURST) burst(b);
        } else if (r == MV_KEY) {
            int c = mv.key < 256 ? toupper(mv.key) : mv.key;
            if (c >= '1' && c <= '5') cast(b, c - '1');
            else if (c == 'P') burst(b);
#ifdef APR_TESTING
            else if (c == '!') {                 /* test builds only: play the hint */
                int x1, y1, x2, y2;
                if (board_find_move(&b->pl.b, &x1, &y1, &x2, &y2)) { mv.kind = MV_SWAP; mv.x1 = x1; mv.y1 = y1; mv.x2 = x2; mv.y2 = y2; r = MV_SWAP; b->eward = 0; damage_enemy(b, 1, NULL); }   /* always earns something to keep */
            } else if (c == '~' || c == 'Z') b->ehp = 0;      /* test builds only: win (z: for X keymaps) */
#endif
            else if (c == 'H') { if (board_find_move(&b->pl.b, &b->pl.h1x, &b->pl.h1y, &b->pl.h2x, &b->pl.h2y)) b->pl.hint = 1; }
            else if (c == '?' || c == KEY_F1) show_help(b);
            else if (c == 'C') { lobby_run(); scr_invalidate(); }
            else if (c == 'V') ui_color_toggle();
            else if (c == 'Q' || c == KEY_ESC) {
                if (ui_confirm(bs->mode == BT_GAUNTLET ? "End this Gauntlet run here?" : "Flee this battle? (It counts as a loss.)")) { b->over = 2; break; }
                scr_invalidate();
            }
        }
        if (r == MV_SWAP) {
            if (play_resolve(&b->pl, mv.x1, mv.y1, mv.x2, mv.y2, on_step) > 0) {
                b->turn++;
                if (b->ehp <= 0) { victory(b); b->over = 1; break; }
                if (--b->countdown <= 0) {
                    enemy_acts(b);
                    if (b->hp <= 0) { b->hp = 0; fx_jingle(0); frames(b, 8, 70); b->over = -1; break; }
                }
                if (b->ehp <= 0) { victory(b); b->over = 1; break; }
            }
        }
        if (b->ehp <= 0) { victory(b); b->over = 1; break; }
        redraw(b);
    }
    if (term_online()) redraw(b);           /* a clean last frame under whatever comes next */
    bs->dealt = b->dealt;
    bs->shards = b->shards;
    bs->turns = b->turn;
    bs->hp_out = b->hp;
    return b->over == 1 ? BR_WIN : b->over == -1 ? BR_LOSE : BR_QUIT;
}
