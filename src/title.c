/* ANetPRISM -- the title screen and the menus around the game. */
#include "title.h"
#include "modes.h"
#include "player.h"
#include "term.h"
#include "gfx.h"
#include "fx.h"
#include "ui.h"
#include "chat.h"
#include "lobby.h"
#include "ibbs.h"
#include "portraits.h"
#include "pal.h"
#include <stdio.h>
#include <string.h>

static const uint8_t RB[6] = { LRED, YELLOW, LGREEN, LCYAN, LBLUE, LMAGENTA };

/* the logo: the word PRISM, each letter one of the gem colors, lit from
 * above with a glint that sweeps across; under it a white beam enters a
 * glass prism and fans out into six colors */
/* the same picture in 256 colors: twinkling stars, a glass prism, a fan of
 * twelve hues sliding round the wheel, and letters shaded top to bottom */
static void draw_logo256(unsigned t)
{
    static const int RAMP[5] = { RAMP_RED, RAMP_GOLD, RAMP_GREEN, RAMP_CYAN, RAMP_VIOLET };
    int k, i, r;
    gfx_clear(BLACK);
    for (i = 0; i < 30; i++) {
        int x = (i * 53 + 7) % 80, y = 4 + (i * 29 + 3) % 28, tw = (int)((t / 2 + (unsigned)i * 7) % 16);
        gfx_plot(x, y, XGRAY(tw < 8 ? 4 + tw * 2 : 4 + (15 - tw) * 2));
    }
    for (i = 0; i <= 28; i++) gfx_plot(i, 26 - i / 8, ((unsigned)i + t) % 8 == 0 ? 229 : ((unsigned)i + t) % 8 == 1 ? 230 : 231);
    gfx_tri(28, 30, 34, 17, 40, 30, 30);
    gfx_tri(30, 29, 34, 20, 38, 29, 23);
    gfx_tri(32, 28, 34, 23, 36, 28, 24);
    gfx_line(28, 30, 34, 17, 116);
    gfx_line(34, 17, 40, 30, 231);
    gfx_hline(30, 28, 40, 80);
    gfx_plot(33, 21, 231);
    gfx_plot(33, 22, 195);
    for (k = 0; k < 12; k++) {
        int wob = (int)((t / 3 + (unsigned)k) % 6) / 3;
        gfx_line(38, 22 + k / 4, 79, 17 + k + wob, PAL_HUE[((unsigned)k * 2 + t / 2) % PAL_HUES]);
    }
    for (k = 0; k < 5; k++) {
        Color grad[14];
        const uint8_t *ramp = PAL_RAMP[RAMP[k]];
        int glint = (int)(t % 40) - k * 3;
        for (r = 0; r < 14; r++) grad[r] = r < 2 ? ramp[6] : r < 5 ? ramp[5] : r < 9 ? ramp[4] : r < 12 ? ramp[3] : ramp[2];
        if (glint >= 0 && glint < 14) grad[glint] = 231;
        if (glint - 1 >= 0 && glint - 1 < 14) grad[glint - 1] = ramp[6];
        gfx_text_grad(11 + k * 12, 2, (const char[]){ "PRISM"[k], 0 }, 2, 2, grad, XGRAY(3));
    }
    gfx_resolve_all();
}

/* 24-bit: a night sky fading to black, a beam that warms as it nears the
 * glass, the fan as a continuous spectrum turning slowly, and letters with
 * a smooth top-to-bottom light and a soft glint */
static void draw_logo24(unsigned t)
{
    static const Color HUE[5] = { TC(240, 45, 60), TC(255, 200, 40), TC(45, 215, 95), TC(70, 215, 245), TC(185, 80, 250) };
    int k, i, r, y;
    for (y = 0; y < PX_H; y++) gfx_hline(y, 0, PX_W - 1, y < 32 ? pal_mix(TC(10, 12, 46), TC(0, 0, 0), y * 256 / 32) : TC(0, 0, 0));
    for (i = 0; i < 30; i++) {
        int x = (i * 53 + 7) % 80, sy = 4 + (i * 29 + 3) % 28, tw = pal_wave(t + (unsigned)i * 7, 22);
        gfx_plot(x, sy, pal_mix(TC(40, 44, 70), i % 7 ? TC(230, 232, 255) : TC(255, 225, 170), tw));
    }
    for (i = 0; i <= 28; i++) {
        int pulse = (int)(((unsigned)i + 40 - t % 40) % 40);
        Color c = pal_mix(TC(200, 205, 225), TC(255, 255, 255), i * 8);
        if (pulse < 4) c = pal_mix(c, TC(255, 236, 170), 256 - pulse * 60);
        gfx_plot(i, 26 - i / 8, c);
    }
    gfx_tri(28, 30, 34, 17, 40, 30, TC(20, 90, 110));
    gfx_tri(30, 29, 34, 20, 38, 29, TC(15, 55, 85));
    gfx_tri(32, 28, 34, 23, 36, 28, TC(25, 75, 120));
    gfx_line(28, 30, 34, 17, TC(120, 220, 240));
    gfx_line(34, 17, 40, 30, TC(240, 255, 255));
    gfx_hline(30, 28, 40, TC(90, 170, 200));
    gfx_plot(33, 21, TC(255, 255, 255));
    gfx_plot(33, 22, TC(190, 240, 255));
    for (k = 0; k < 18; k++) {
        int wob = (int)((t / 3 + (unsigned)k) % 6) / 3;
        gfx_line(38, 22 + k / 6, 79, 16 + k + wob, pal_hsv(k * 20 + (int)t * 3, 220, 255));
    }
    for (k = 0; k < 5; k++) {
        Color grad[14];
        int glint = (int)(t % 40) - k * 3;
        for (r = 0; r < 14; r++) {
            int l = 170 - r * 32;                        /* bright top, deep bottom */
            int d = glint - r;
            if (d < 0) d = -d;
            if (d < 3) l += (3 - d) * 70;
            grad[r] = pal_light(HUE[k], l > 240 ? 240 : l < -170 ? -170 : l);
        }
        gfx_text_grad(11 + k * 12, 2, (const char[]){ "PRISM"[k], 0 }, 2, 2, grad, TC(30, 30, 50));
    }
    gfx_resolve_all();
}

static void draw_logo(unsigned t)
{
    if (term_24bit()) { draw_logo24(t); return; }
    if (term_256()) { draw_logo256(t); return; }
    static const uint8_t HI[5] = { LRED, YELLOW, LGREEN, LCYAN, LMAGENTA };
    static const uint8_t LO[5] = { RED, BROWN, GREEN, CYAN, MAGENTA };
    int k, i, r;
    gfx_clear(BLACK);
    for (i = 0; i < 30; i++) {                                   /* stars */
        int x = (i * 53 + 7) % 80, y = 4 + (i * 29 + 3) % 28;
        if ((i + (int)t / 5) % 11) gfx_plot(x, y, i % 4 ? DGRAY : (i % 3 ? BLUE : GRAY));
    }
    /* the beam */
    for (i = 0; i <= 28; i++) gfx_plot(i, 26 - i / 8, ((unsigned)i + t) % 8 == 0 ? YELLOW : WHITE);
    /* the prism */
    gfx_tri(28, 30, 34, 17, 40, 30, CYAN);
    gfx_tri(30, 29, 34, 20, 38, 29, BLUE);
    gfx_line(28, 30, 34, 17, LCYAN);
    gfx_line(34, 17, 40, 30, WHITE);
    gfx_hline(30, 28, 40, LCYAN);
    gfx_plot(33, 21, WHITE);
    /* the fan of colors, wobbling */
    for (k = 0; k < 6; k++) {
        int wob = (int)((t / 3 + (unsigned)k) % 6) / 3;
        gfx_line(38, 22 + k / 2, 79, 18 + k * 2 + wob, RB[k]);
    }
    /* the word, letter by letter */
    for (k = 0; k < 5; k++) {
        Color grad[14];
        int glint = (int)(t % 40) - k * 3;               /* a bright row passing down each letter in turn */
        for (r = 0; r < 14; r++) grad[r] = r < 2 ? WHITE : r < 9 ? HI[k] : LO[k];
        if (glint >= 0 && glint < 14) grad[glint] = WHITE;
        gfx_text_grad(11 + k * 12, 2, (const char[]){ "PRISM"[k], 0 }, 2, 2, grad, DGRAY);
    }
    gfx_resolve_all();
}

typedef struct { int key; const char *label, *hint; } Item;
static const Item MENU[] = {
    { 'S', "Story",       "Win back the world's color" },
    { 'D', "Daily Prism", "Today's puzzle, the same for everyone" },
    { 'G', "Gauntlet",    "Endless waves; how far can you go?" },
    { 'L', "Lobby",       "Chat with players on every A-Net board" },
    { 'H', "Hall of Fame","Scores here and across the network" },
    { 'I', "How to play", "Gems, specials, spells" },
    { 'O', "Options",     "Mouse, sound, music, colors" },
    { 'Q', "Quit",        "Back to the BBS" },
};
#define NMENU ((int)(sizeof MENU / sizeof MENU[0]))

/* the motto under the logo, in the colors of the beam; Codefenix's words */
static void draw_motto(unsigned t)
{
    static const char M[] = "\"Accept no Prismitations\"";
    static const uint8_t DOS[6] = { LRED, YELLOW, LGREEN, LCYAN, LBLUE, LMAGENTA };
    static const uint8_t X[12] = { 203, 209, 215, 221, 191, 156, 121, 123, 117, 147, 183, 213 };      /* none too dark to read */
    int i;
    for (i = 0; M[i]; i++) {
        if (term_24bit()) scr_putc2(4 + i, 10, (unsigned char)M[i], pal_hsv(i * 14 + (int)(t / 4) * 6, 120, 255), pal_mix(TC(10, 12, 46), TC(0, 0, 0), 18 * 256 / 32));
        else if (term_256()) scr_putc2(4 + i, 10, (unsigned char)M[i], X[((unsigned)i + t / 6) % sizeof X], BLACK);
        else scr_putc(4 + i, 10, (unsigned char)M[i], ATTR(DOS[(i / 4) % 6], BLACK));
    }
    if (term_24bit()) for (i = 0; i < 11; i++) scr_putc2(18 + i, 11, (unsigned char)"- Codefenix"[i], TC(150, 152, 175), pal_mix(TC(10, 12, 46), TC(0, 0, 0), 20 * 256 / 32));
    else scr_put(18, 11, "- Codefenix", ATTR(GRAY, BLACK));
}

static void draw_title(const Player *p, int sel, unsigned t)
{
    char s[100], d[40];
    int i;
    scr_clear(ATTR(GRAY, BLACK));
    ui_buttons_reset();
    draw_logo(t);
    for (i = 0; i < NMENU; i++) {
        int x = i < 4 ? 6 : 44, y = 16 + (i % 4) + (i % 4 > 0 ? 0 : 0);
        uint8_t bg = i == sel ? BLUE : BLACK;
        snprintf(s, sizeof s, " %c  %-13s", MENU[i].key, MENU[i].label);
        scr_put(x, y, s, ATTR(WHITE, bg));
        scr_putc(x + 1, y, (unsigned char)MENU[i].key, ATTR(YELLOW, bg));
        ui_button(x, y, (int)strlen(s), MENU[i].key);
    }
    scr_center(21, MENU[sel].hint, ATTR(LCYAN, BLACK));
    /* the status line: who, story progress, today's daily */
    today_text(d, sizeof d);
    if (p->tier && p->stage < NSTAGES) snprintf(s, sizeof s, "%s \xFA Prism+%d \xFA battle %d/%d", p->name, p->tier, p->stage + 1, NSTAGES);
    else if (p->stage >= NSTAGES) snprintf(s, sizeof s, "%s \xFA the world is restored", p->name);
    else snprintf(s, sizeof s, "%s \xFA %s \xFA battle %d/%d", p->name, REGIONS[ENEMIES[p->stage].region].name, p->stage + 1, NSTAGES);
    scr_put(2, 1, s, ATTR(GRAY, BLACK));
    scr_put(72, 9, "A-NET", ATTR(DGRAY, BLACK));
    draw_motto(t);
    snprintf(s, sizeof s, "Daily: %s%s", DAILY_RULES[daily_rule_today()].name,
             p->daily_date == today_utc() && p->daily_done ? " (played)" : " (new!)");
    scr_put(79 - (int)strlen(s), 1, s, p->daily_date == today_utc() && p->daily_done ? ATTR(DGRAY, BLACK) : ATTR(YELLOW, BLACK));
    if (chat_on()) {
        int a, b, c;
        chat_counts(&a, &b, &c);
        if (a) { snprintf(s, sizeof s, "%d playing A-Net doors on %d board%s \xFA %d in the lobby", a, b, b == 1 ? "" : "s", c); scr_center(22, s, ATTR(MAGENTA, BLACK)); }
    }
    ui_ticker(23);
    snprintf(s, sizeof s, "ANetPRISM v%s \xFA by StingRay \xFA A-Net Online", APR_VERSION);
    scr_put(2, 24, s, ATTR(DGRAY, BLACK));
    scr_put(79 - 22, 24, "Arrows/mouse + Enter", ATTR(DGRAY, BLACK));
    scr_flush();
}

/* ------------------------------------------------------------------ */
static void hall_of_fame(void)
{
    static const char *TITLE[3] = { "Career", "Today's Daily Prism", "Gauntlet" };
    static const char *BOARD[3] = { IBBS_STORY, IBBS_DAILY, IBBS_GAUNTLET };
    int which = 0, inter = 0;
    for (;;) {
        char t[100], sc[32];
        int i, n, k;
        /* InterBBS Daily: today's board when the hub keeps one per day (see
         * ibbs.h), else the hub's only daily board -- best of any day */
        long day = inter ? ibbs_board_day(IBBS_DAILY_TODAY) : 0;
        int all_time = inter && !day;
        scr_clear(ATTR(GRAY, BLACK));
        ui_buttons_reset();
        snprintf(t, sizeof t, "Hall of Fame \xFA %s", inter ? "InterBBS" : "this BBS");
        ui_header(t, NULL, YELLOW);
        for (i = 0; i < 3; i++) {
            int x = 4 + i * 26;
            snprintf(t, sizeof t, " %s ", i == 1 && all_time ? "Best Daily Prism" : TITLE[i]);
            scr_put(x, 3, t, i == which ? ATTR(BLACK, YELLOW) : ATTR(GRAY, BLUE));
            ui_button(x, 3, (int)strlen(t), 100 + i);
        }
        if (inter) {
            IbbsRow rows[15];
            long age;
            if (which == 1 && day) n = ibbs_board(IBBS_DAILY_TODAY, rows, day == today_utc() ? 15 : 0, &age);
            else n = ibbs_board(BOARD[which], rows, 15, &age);
            scr_put(4, 5, "  #  Player                          BBS                         Score", ATTR(DGRAY, BLACK));
            for (i = 0; i < n; i++) {
                ui_comma(rows[i].score, sc, sizeof sc);
                snprintf(t, sizeof t, "%3d  %-30.30s  %-24.24s %10s", i + 1, rows[i].player, rows[i].bbs, sc);
                scr_put(4, 6 + i, t, i == 0 ? ATTR(YELLOW, BLACK) : i < 3 ? ATTR(WHITE, BLACK) : ATTR(GRAY, BLACK));
            }
            if (!n) scr_center(10, age < 0 ? "No InterBBS scores fetched yet." : which == 1 && day ? "No InterBBS Daily Prism scores yet today." : "No scores on this board yet.", ATTR(DGRAY, BLACK));
            if (which == 1 && all_time) scr_center(21, "Each player's best Daily Prism of any day (this hub keeps no daily boards).", ATTR(DGRAY, BLACK));
            if (age >= 0) { snprintf(t, sizeof t, "Updated %ld min ago", age / 60); scr_put(4, 22, t, ATTR(DGRAY, BLACK)); }
        } else {
            static ScoreRow rows[15];
            n = scores_load(rows, 15, which);
            scr_put(4, 5, "  #  Player                                   Progress           Score", ATTR(DGRAY, BLACK));
            for (i = 0; i < n; i++) {
                long v = which == 0 ? rows[i].career : which == 1 ? rows[i].daily : rows[i].gauntlet;
                char prog[32];
                ui_comma(v, sc, sizeof sc);
                if (rows[i].tier) snprintf(prog, sizeof prog, "Prism+%d", rows[i].tier);
                else if (rows[i].stage >= NSTAGES) snprintf(prog, sizeof prog, "World restored");
                else snprintf(prog, sizeof prog, "%s", REGIONS[ENEMIES[rows[i].stage].region].name);
                snprintf(t, sizeof t, "%3d  %-38.38s  %-15.15s %10s", i + 1, rows[i].name, prog, sc);
                scr_put(4, 6 + i, t, i == 0 ? ATTR(YELLOW, BLACK) : i < 3 ? ATTR(WHITE, BLACK) : ATTR(GRAY, BLACK));
            }
            if (!n) scr_center(10, "Nobody yet - be the first!", ATTR(DGRAY, BLACK));
        }
        ui_footer(ibbs_enabled() ? "~Left/~Right board   ~I this BBS / InterBBS   ~Q back" : "~Left/~Right board   ~Q back");
        scr_flush();
        k = ui_wait(-1);
        if (k == KEY_MOUSE) { int id = ui_button_at(g_mouse.x, g_mouse.y); if (id >= 100) which = id - 100; continue; }
        if (k == KEY_HANGUP || k == KEY_ESC || k == 'q' || k == 'Q') return;
        if (k == KEY_LEFT) which = (which + 2) % 3;
        else if (k == KEY_RIGHT || k == KEY_TAB) which = (which + 1) % 3;
        else if ((k == 'i' || k == 'I') && ibbs_enabled()) inter = !inter;
    }
}

/* ------------------------------------------------------------------ */
static void how_to_play(void)
{
    static const char *const PAGES[3][14] = {
        { "THE GEMS",
          "Swap two neighboring gems to make a line of three or more of",
          "one color. Each color does something different in a battle:",
          "",
          "  \x1e Ruby       attacks the enemy",
          "  \xFE Sapphire   raises your shield (it soaks up blows)",
          "  \x03 Emerald    heals you",
          "  \x04 Topaz      gives spark, the fuel for spells",
          "  \xE9 Amethyst   charges the Prism meter (press P when full)",
          "  \x1f Diamond    shards to spend at camp, and a little damage",
          "",
          "Gems that fall into new lines cascade, and every cascade step",
          "multiplies what it does. Mouse: click a gem, then a neighbor,",
          "or drag. Keys: arrows to move, Space to pick, arrow to swap." },
        { "SPECIAL GEMS AND HAZARDS",
          "",
          "  4 in a line     a Flare: when matched it clears its whole",
          "                  row (or column)",
          "  an L or a T     a Nova: blasts the 3x3 around it",
          "  5 in a line     a Prism: swap it with any gem to clear",
          "                  every gem of that color",
          "",
          "  Gloom stones    can't be moved or matched; a match next to",
          "                  one shatters it (and hits the enemy)",
          "  Frozen gems     can't be moved, but still match: matching",
          "                  one thaws it",
          "",
          "Sunburst (a spell) burns away all gloom and frost at once." },
        { "BATTLES, SPELLS AND MODES",
          "The enemy shows its next move and a countdown: each of your",
          "moves counts it down. Plan your shield for the heavy blows!",
          "Spells (keys 1-5, or click them) spend spark. You learn a new",
          "one each time you restore a region's color.",
          "",
          "STORY     eleven battles across six regions. Lose, and you keep",
          "          your shards: spend them at camp and try again.",
          "DAILY     the same puzzle for everyone today: 30 moves for the",
          "          best score. Your first run is the one that counts.",
          "GAUNTLET  endless waves; health carries over between them.",
          "",
          "Scores go to this BBS's Hall of Fame and, if your sysop has",
          "joined, the A-Net InterBBS boards. C opens the lobby anywhere." },
    };
    int page = 0;
    for (;;) {
        int i, k;
        char t[40];
        scr_clear(ATTR(GRAY, BLACK));
        ui_buttons_reset();
        snprintf(t, sizeof t, "page %d of 3", page + 1);
        ui_header("How to play", t, LCYAN);
        scr_put(6, 3, PAGES[page][0], ATTR(YELLOW, BLACK));
        for (i = 1; i < 14; i++) scr_put(6, 4 + i, PAGES[page][i], ATTR(GRAY, BLACK));
        if (page == 0) {
            static const uint8_t C[6] = { LRED, LBLUE, LGREEN, YELLOW, LMAGENTA, LCYAN };
            for (i = 0; i < 6; i++) scr_putc(8, 8 + i, (unsigned char)PAGES[0][4 + i][2], ATTR(C[i], BLACK));
        }
        if (page == 2) scr_center(20, "\"Accept no Prismitations\" - Codefenix, ConstructiveChaos BBS", ATTR(LMAGENTA, BLACK));
        ui_footer("~Left/~Right or click: page   ~Q back");
        scr_flush();
        k = ui_wait(-1);
        if (k == KEY_HANGUP || k == KEY_ESC || k == 'q' || k == 'Q') return;
        if (k == KEY_LEFT || k == KEY_PGUP) page = (page + 2) % 3;
        else if (k == KEY_RIGHT || k == KEY_PGDN || k == ' ' || k == KEY_ENTER || k == KEY_MOUSE) {
            if (page == 2 && k != KEY_RIGHT && k != KEY_PGDN) return;
            page = (page + 1) % 3;
        }
    }
}

/* ------------------------------------------------------------------ */
static void options(Player *p)
{
    int sel = 0;
    for (;;) {
        static const char *NAMES[5] = { "Mouse", "Sound effects", "Music", "Lobby chat ticker", "Colors" };
        int *val[4];
        int i, k;
        char t[100];
        val[0] = &p->pref_mouse; val[1] = &p->pref_sound; val[2] = &p->pref_music; val[3] = &p->pref_ticker;
        scr_clear(ATTR(GRAY, BLACK));
        ui_buttons_reset();
        ui_header("Options", NULL, LCYAN);
        scr_put(6, 3, "Your terminal:", ATTR(DGRAY, BLACK));
        scr_printf(21, 3, ATTR(LCYAN, BLACK), "%.58s", fx_describe());
        for (i = 0; i < 5; i++) {
            uint8_t bg = i == sel ? BLUE : BLACK;
            const char *v = i < 4 ? (*val[i] ? "ON " : "OFF") : ui_color_name(p->pref_color);
            snprintf(t, sizeof t, " %d  %-20s %-19s ", i + 1, NAMES[i], v);
            scr_put(10, 6 + i * 2, t, ATTR(WHITE, bg));
            scr_put(35, 6 + i * 2, v, ATTR(i == 4 ? LCYAN : *val[i] ? LGREEN : LRED, bg));
            ui_button(10, 6 + i * 2, (int)strlen(t), '1' + i);
        }
        if (term_24bit()) {                            /* a taste of what it switches on */
            for (i = 0; i < 23; i++) scr_putc2(57 + i, 14, 0xDD, pal_hsv(i * 16, 230, 255), pal_hsv(i * 16 + 8, 230, 255));
        } else if (term_256()) {
            for (i = 0; i < 23; i++) scr_putc2(57 + i, 14, 0xDB, PAL_HUE[i], BLACK);
        }
        if (fx_hd_why_not()) scr_put(10, 15, fx_hd_why_not(), ATTR(YELLOW, BLACK));
        scr_put(10, 17, "Colors: Auto picks the most your terminal says it can show.", ATTR(DGRAY, BLACK));
        scr_put(10, 18, "V in any game cycles 16 / 256 / 24-bit / HD (SyncTERM).", ATTR(DGRAY, BLACK));
        scr_put(10, 20, "Mouse, sound and music need SyncTERM (music: SyncTERM 2.0).", ATTR(DGRAY, BLACK));
        scr_put(10, 21, "Every part of the game also works with the keyboard alone.", ATTR(DGRAY, BLACK));
        ui_footer("~1 ~2 ~3 ~4 ~5 switch   ~Q back");
        scr_flush();
        k = ui_wait(-1);
        if (k == KEY_MOUSE) k = ui_button_at(g_mouse.x, g_mouse.y);
        if (k == KEY_HANGUP || k == KEY_ESC || k == 'q' || k == 'Q') break;
        if (k == KEY_UP) sel = (sel + 4) % 5;
        else if (k == KEY_DOWN) sel = (sel + 1) % 5;
        else if (k == KEY_ENTER || k == ' ') k = '1' + sel;
        else if (k == 'v' || k == 'V') k = '5';
        if (k == '5') {
            sel = 4;
            p->pref_color = (p->pref_color + 1) % NCOLOR_PREFS;   /* Auto -> 16 -> 256 -> 24-bit -> HD -> Auto */
            fx_set_color(p->pref_color);
            fx_sfx(SFX_CLICK, 0);
        } else if (k >= '1' && k <= '4') {
            sel = k - '1';
            *val[sel] = !*val[sel];
            g_fx.mouse = p->pref_mouse; g_fx.sound = p->pref_sound; g_fx.music = p->pref_music;
            fx_apply_prefs();
            if (sel == 2 && p->pref_music) fx_music(MUS_TITLE);
            fx_sfx(SFX_CLICK, 0);
        }
    }
    player_save(p);
}

/* ------------------------------------------------------------------ */
void title_loop(Player *p)
{
    int sel = 0;
    unsigned t = 0;
    uint64_t anim = 0;
    uint64_t last = term_now();
    fx_music(MUS_TITLE);
    for (;;) {
        int k, i;
        draw_title(p, sel, t);
        k = term_key(ui_tick_left(&anim, 110));
        fx_poll();
        t += (unsigned)ui_ticks(&anim, 110);
        if (k == KEY_NONE) {
            if (term_now() - last > 5 * 60 * 1000) return;     /* idle at the title */
            continue;
        }
        last = term_now();
        if (k == KEY_HANGUP) return;
        if (k == KEY_MOUSE) {
            int id;
            if (g_mouse.motion || !g_mouse.press) {
                id = ui_button_at(g_mouse.x, g_mouse.y);
                for (i = 0; i < NMENU; i++) if (MENU[i].key == id) sel = i;
                continue;
            }
            k = ui_button_at(g_mouse.x, g_mouse.y);
            if (k < 0) continue;
        }
        if (k == KEY_UP) { sel = (sel + NMENU - 1) % NMENU; continue; }
        if (k == KEY_DOWN) { sel = (sel + 1) % NMENU; continue; }
        if (k == KEY_LEFT || k == KEY_RIGHT) { sel = (sel + 4) % NMENU; continue; }
        if (k == KEY_ENTER || k == ' ') k = MENU[sel].key;
        if (k >= 'a' && k <= 'z') k -= 32;
        if (k == KEY_ESC) {                           /* Esc can be half of a garbled report: ask */
            if (!ui_confirm("Leave ANetPRISM and go back to the BBS?")) { if (!term_online()) return; scr_invalidate(); continue; }
            k = 'Q';
        }
        for (i = 0; i < NMENU; i++) if (MENU[i].key == k) sel = i;
        switch (k) {
            case 'S': fx_sfx(SFX_CLICK, 0); story_run(p); break;
            case 'D': fx_sfx(SFX_CLICK, 0); daily_run(p); break;
            case 'G': fx_sfx(SFX_CLICK, 0); gauntlet_run(p); break;
            case 'L': lobby_run(); break;
            case 'H': hall_of_fame(); break;
            case 'I': how_to_play(); break;
            case 'O': options(p); break;
            case 'V': ui_color_toggle(); break;
            case 'Q': return;
        }
        if (!term_online()) return;
        fx_music(MUS_TITLE);
        scr_invalidate();
    }
}
