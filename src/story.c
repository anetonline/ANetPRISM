/* ANetPRISM -- Story mode: the world map, the camp, the battles, and
 * winning back the world's color one region at a time. */
#include "modes.h"
#include "battle.h"
#include "player.h"
#include "term.h"
#include "pad.h"
#include "gfx.h"
#include "fx.h"
#include "ui.h"
#include "chat.h"
#include "lobby.h"
#include "ibbs.h"
#include "pal.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* where each region sits on the 80x48 pixel map */
static const uint8_t RB[6] = { LRED, YELLOW, LGREEN, LCYAN, LBLUE, LMAGENTA };
static const int NODE_X[NREGIONS] = { 10, 24, 39, 53, 66, 74 };
static const int NODE_Y[NREGIONS] = { 31, 18, 31, 17, 31, 10 };

void record_career(Player *p, long points)
{
    if (points <= 0) return;
    p->career += points;
    player_save(p);
    ibbs_queue(p->name, p->career, IBBS_STORY);
    ibbs_nudge();
}

static int restored(const Player *p, int region)
{
    /* every region's guardian is the second of its two battles; the citadel the last */
    if (p->tier > 0) return 1;
    if (region == NREGIONS - 1) return p->stage >= NSTAGES;
    return p->stage >= region * 2 + 2;
}

static uint8_t grayed(uint8_t c)
{
    static const uint8_t G[16] = { BLACK, BLACK, DGRAY, DGRAY, DGRAY, DGRAY, DGRAY, GRAY,
                                   DGRAY, DGRAY, GRAY, GRAY, GRAY, GRAY, GRAY, WHITE };
    return c == PX_NONE ? c : G[c & 15];
}

/* the little world of each region, drawn around (x, y) */
static void draw_region(int r, int x, int y, unsigned frame)
{
    int i;
    switch (r) {
        case 0:   /* Ember Wastes: a volcano with a lava lip */
            gfx_tri(x - 7, y + 3, x, y - 5, x + 7, y + 3, BROWN);
            gfx_tri(x - 3, y + 3, x, y - 5, x + 1, y + 3, RED);
            gfx_hline(y - 4, x - 1, x + 1, LRED);
            gfx_plot(x, y - 6 - (int)(frame / 3 % 2), (frame / 2) % 2 ? YELLOW : LRED);
            gfx_hline(y + 3, x - 8, x + 8, RED);
            break;
        case 1:   /* Tidemere: a lighthouse on waves */
            for (i = -8; i <= 8; i++) gfx_plot(x + i, y + 2 + ((i + (int)frame / 2) % 4 == 0), (i + (int)frame) % 3 ? BLUE : LBLUE);
            gfx_hline(y + 3, x - 8, x + 8, BLUE);
            gfx_rect(x - 1, y - 4, 3, 6, WHITE);
            gfx_hline(y - 2, x - 1, x + 1, LRED);
            gfx_rect(x - 1, y - 6, 3, 2, (frame / 4) % 2 ? YELLOW : BROWN);
            break;
        case 2:   /* Verdant Hollow: three trees */
            for (i = -1; i <= 1; i++) {
                int tx = x + i * 5, ty = y - (i == 0 ? 2 : 0);
                gfx_tri(tx - 3, ty + 1, tx, ty - 5, tx + 3, ty + 1, i ? GREEN : LGREEN);
                gfx_plot(tx, ty + 2, BROWN);
            }
            gfx_hline(y + 3, x - 8, x + 8, GREEN);
            break;
        case 3:   /* Sunspire: a golden spire under a sun */
            gfx_rect(x - 2, y - 3, 5, 6, BROWN);
            gfx_tri(x - 2, y - 3, x, y - 8, x + 2, y - 3, YELLOW);
            gfx_plot(x, y, BLACK);
            gfx_rect(x + 5, y - 7, 2, 2, YELLOW);
            if ((frame / 3) % 2) { gfx_plot(x + 4, y - 8, YELLOW); gfx_plot(x + 7, y - 4, YELLOW); }
            gfx_hline(y + 3, x - 7, x + 7, BROWN);
            break;
        case 4:   /* Violet Reach: crystals */
            gfx_tri(x - 5, y + 3, x - 3, y - 3, x - 1, y + 3, MAGENTA);
            gfx_tri(x - 1, y + 3, x + 1, y - 6, x + 3, y + 3, LMAGENTA);
            gfx_tri(x + 3, y + 3, x + 5, y - 2, x + 6, y + 3, MAGENTA);
            gfx_plot(x + 1, y - 4, (frame / 2) % 3 ? WHITE : LMAGENTA);
            gfx_hline(y + 3, x - 7, x + 7, MAGENTA);
            break;
        case 5:   /* the Pale Citadel */
            gfx_rect(x - 4, y - 2, 9, 6, GRAY);
            gfx_rect(x - 5, y - 5, 3, 9, WHITE);
            gfx_rect(x + 3, y - 5, 3, 9, WHITE);
            gfx_tri(x - 5, y - 5, x - 4, y - 7, x - 3, y - 5, GRAY);
            gfx_tri(x + 3, y - 5, x + 4, y - 7, x + 5, y - 5, GRAY);
            gfx_rect(x - 1, y + 1, 3, 3, BLACK);
            break;
    }
}

/* 24-bit: a gray region keeps a ghost of its color, and the region being
 * restored blooms from that ghost to full color (restore_scene) */
#define GHOST_SAT 30
static int g_bloom_region = -1, g_bloom_sat = 256;

static void draw_map(const Player *p, unsigned frame, int show_label)
{
    int r, i, next = p->tier > 0 ? -1 : (p->stage >= NSTAGES ? -1 : p->stage / 2);
    if (next >= NREGIONS) next = NREGIONS - 1;
    gfx_clear(BLACK);
    /* a few stars */
    for (i = 0; i < 40; i++) {
        int sx = (i * 37 + 11) % 80, sy = 4 + (i * 23) % 30;
        if ((i + (int)frame / 6) % 9) gfx_plot(sx, sy, i % 5 ? DGRAY : (restored(p, 4) ? BLUE : DGRAY));
    }
    /* the road between regions */
    for (r = 0; r + 1 < NREGIONS; r++) {
        int x0 = NODE_X[r], y0 = NODE_Y[r] + 4, x1 = NODE_X[r + 1], y1 = NODE_Y[r + 1] + 4, k, n = 24;
        for (k = 0; k <= n; k++) {
            int x = x0 + (x1 - x0) * k / n, y = y0 + (y1 - y0) * k / n;
            if (k % 2) continue;
            gfx_plot(x, y, restored(p, r) ? (r == next - 1 && ((k / 2 + (int)frame) % 6) == 0 ? WHITE : BROWN) : DGRAY);
        }
    }
    /* the regions: each in color once restored, gray until then */
    for (r = 0; r < NREGIONS; r++) {
        int x, y;
        draw_region(r, NODE_X[r], NODE_Y[r], frame);
        if (term_24bit() && (!restored(p, r) || r == g_bloom_region)) {
            int sat = r == g_bloom_region ? g_bloom_sat : GHOST_SAT, dim = 170 + sat / 3;
            for (y = NODE_Y[r] - 9; y <= NODE_Y[r] + 4; y++)
                for (x = NODE_X[r] - 9; x <= NODE_X[r] + 9; x++)
                    if (x >= 0 && x < PX_W && y >= 0 && y < PX_H && g_px[y][x] != BLACK)
                        g_px[y][x] = pal_desat(g_px[y][x], sat, dim > 256 ? 256 : dim);
        } else if (!restored(p, r))
            for (y = NODE_Y[r] - 9; y <= NODE_Y[r] + 4; y++)
                for (x = NODE_X[r] - 9; x <= NODE_X[r] + 9; x++)
                    if (x >= 0 && x < PX_W && y >= 0 && y < PX_H) g_px[y][x] = grayed(g_px[y][x]);
        if (r == next && (frame / 4) % 2) {          /* the next region's marker */
            gfx_plot(NODE_X[r] - 9, NODE_Y[r] + 3, YELLOW);
            gfx_plot(NODE_X[r] + 9, NODE_Y[r] + 3, YELLOW);
            gfx_plot(NODE_X[r], NODE_Y[r] - 10, YELLOW);
        }
    }
    gfx_resolve_rect(0, 4, 80, 34, 1, 3);
    if (show_label)
        for (r = 0; r < NREGIONS; r++) {
            const char *nm = REGIONS[r].name;
            int lx = NODE_X[r] + 1 - (int)strlen(nm) / 2, ly = NODE_Y[r] / 2 + 4;
            if (lx < 1) lx = 1;
            if (lx + (int)strlen(nm) > 80) lx = 81 - (int)strlen(nm);
            scr_put(lx, ly, nm, restored(p, r) ? ATTR(REGIONS[r].bright, BLACK) : r == next ? ATTR(WHITE, BLACK) : ATTR(DGRAY, BLACK));
        }
}

/* ------------------------------------------------------------------ */
/* The campfire: a small heat simulation
 * (each cell takes the heat below it, a little cooler, nudged sideways)
 * colored black - red - orange - yellow - white, embers drifting up, smoke,
 * shaded logs in a ring of stones, and firelight that flickers on the
 * ground and the sky.  Drawn into the pixel canvas columns 0-25, rows 4-33. */
#define FIRE_W 14
#define FIRE_H 18
#define FIRE_X 6                         /* canvas column of the grid's left edge */
#define FIRE_BASE 28                     /* canvas row of the grid's bottom row */
#define FIRE_MAX 40
#define NEMBERS 12
typedef struct { float x, y, vx; int life; } Ember;
static unsigned char g_heat[FIRE_H][FIRE_W];
static Ember g_ember[NEMBERS];
static unsigned g_fire_seed = 12345u;
static int fire_rand(int n) { g_fire_seed = g_fire_seed * 1103515245u + 12345u; return (int)((g_fire_seed >> 16) % (unsigned)n); }

static Color fire_color(int heat)
{
    static const struct { int at; Color c; } P[] = {
        { 0, TC(20, 0, 0) }, { 6, TC(120, 12, 4) }, { 13, TC(200, 45, 6) }, { 20, TC(245, 105, 12) },
        { 27, TC(255, 165, 30) }, { 33, TC(255, 215, 80) }, { 37, TC(255, 245, 170) }, { FIRE_MAX, TC(255, 255, 235) },
    };
    int i;
    for (i = 1; i < (int)(sizeof P / sizeof P[0]); i++)
        if (heat <= P[i].at) return pal_mix(P[i - 1].c, P[i].c, (heat - P[i - 1].at) * 256 / (P[i].at - P[i - 1].at));
    return P[7].c;
}

static void fire_step(unsigned frame)
{
    int x, y, i;
    for (x = 0; x < FIRE_W; x++) {                     /* the fuel: hottest in the middle */
        int d = x * 2 - (FIRE_W - 1), base = FIRE_MAX - (d < 0 ? -d : d) * 3 - fire_rand(8);
        g_heat[FIRE_H - 1][x] = (unsigned char)(base < 0 ? 0 : base);
    }
    for (y = 0; y < FIRE_H - 1; y++)
        for (x = 0; x < FIRE_W; x++) {
            int r = fire_rand(4), src = g_heat[y + 1][x], to = x - (r & 1) + (r >> 1), h = src - (r & 1) - 1 - fire_rand(4);
            if (to < 0) to = 0;
            if (to >= FIRE_W) to = FIRE_W - 1;
            g_heat[y][to] = (unsigned char)(h < 0 ? 0 : h);
        }
    for (i = 0; i < NEMBERS; i++) {
        Ember *e = &g_ember[i];
        if (e->life <= 0) {
            if (fire_rand(5)) continue;
            e->x = (float)(FIRE_X + 3 + fire_rand(FIRE_W - 6)); e->y = (float)(FIRE_BASE - 8 - fire_rand(4));
            e->vx = (float)(fire_rand(5) - 2) / 8.0f; e->life = 12 + fire_rand(10);
            continue;
        }
        e->y -= 0.7f; e->x += e->vx + (float)((frame + (unsigned)i) % 4 == 0 ? (fire_rand(3) - 1) : 0) * 0.5f; e->life--;
    }
}

static void draw_campfire(unsigned frame)
{
    static const signed char WISP[12] = { 0, 1, 1, 2, 1, 1, 0, -1, -1, -2, -1, -1 };
    int x, y, i, flick = 200 + fire_rand(56);
    static const signed char STAR[14][2] = { {1,5},{4,9},{7,6},{10,11},{13,5},{16,8},{2,13},{24,13},{9,15},{18,12},{5,17},{22,16},{15,14},{11,7} };
    const int cx = FIRE_X + FIRE_W / 2, cy = FIRE_BASE;
    gfx_clear(BLACK);
    for (y = 4; y < 34; y++)                           /* sky, warmed near the fire; then the ground */
        for (x = 0; x < 26; x++) {
            int dx = x - cx, dy = (y - cy) * 2, d2 = dx * dx + dy * dy;
            Color c = y < 30 ? pal_mix(TC(6, 8, 28), TC(26, 16, 22), (y - 4) * 256 / 26) : pal_mix(TC(34, 22, 14), TC(18, 12, 8), (y - 30) * 256 / 4);
            int glow = d2 < 260 ? (260 - d2) * flick / 260 : 0;
            gfx_plot(x, y, pal_mix(c, TC(255, 120, 35), glow * (y < 30 ? 60 : 110) / 256));
        }
    for (i = 0; i < 14; i++)                           /* stars */
        gfx_plot(STAR[i][0], STAR[i][1], pal_mix(TC(30, 32, 60), TC(220, 225, 255), pal_wave(frame + (unsigned)i * 5, 18)));
    gfx_plot(21, 5, TC(30, 32, 62)); gfx_plot(19, 7, TC(30, 32, 62)); gfx_plot(23, 7, TC(30, 32, 62)); gfx_plot(21, 9, TC(26, 28, 56));
    gfx_rect(20, 6, 3, 3, TC(235, 230, 205));          /* the moon, with a soft halo */
    gfx_plot(20, 6, TC(150, 148, 140)); gfx_plot(21, 8, TC(205, 200, 180));
    for (i = 0; i < 3; i++) {                          /* smoke, drifting */
        int k;
        for (k = 0; k < 9; k++) {
            int sy = FIRE_BASE - FIRE_H - k - i * 3, sx = cx + WISP[(frame / 2 + (unsigned)k + (unsigned)i * 4) % 12];
            if (sy < 4) break;
            gfx_plot(sx, sy, pal_mix(gfx_get(sx, sy), TC(110, 105, 115), 80 - k * 8));
        }
    }
    for (y = 0; y < FIRE_H; y++)                       /* the flames */
        for (x = 0; x < FIRE_W; x++) {
            int h = g_heat[y][x], py = FIRE_BASE - (FIRE_H - 1) + y;
            if (h > 4) gfx_plot(FIRE_X + x, py, h < 10 ? pal_mix(gfx_get(FIRE_X + x, py), fire_color(h), (h - 4) * 40) : fire_color(h));
        }
    {                                                  /* crossed logs, bark and cut ends; coals between */
        static const int L[2][4] = { { 6, 31, 20, 28 }, { 6, 28, 20, 31 } };
        for (x = 9; x <= 17; x++) gfx_plot(x, 29 + (x & 1), pal_mix(TC(255, 80, 10), TC(255, 200, 60), flick - 150));
        for (i = 0; i < 2; i++) {
            gfx_line(L[i][0], L[i][1], L[i][2], L[i][3], TC(96, 56, 27));
            gfx_line(L[i][0], L[i][1] + 1, L[i][2], L[i][3] + 1, TC(56, 32, 15));
            gfx_plot(L[i][0], L[i][1], TC(196, 146, 88)); gfx_plot(L[i][2], L[i][3], TC(196, 146, 88));
        }
    }
    {                                                  /* the ring of stones, lit on the fire's side */
        static const int SX[6] = { 1, 3, 5, 21, 23, 25 };
        for (i = 0; i < 6; i++) {
            Color st = TC(84, 80, 86);
            gfx_rect(SX[i], 31, 2, 2, pal_mix(st, TC(255, 150, 70), flick / 6));
            gfx_plot(SX[i] + (SX[i] < cx), 31, pal_mix(TC(120, 114, 116), TC(255, 190, 110), flick / 3));
        }
    }
    for (i = 0; i < NEMBERS; i++)                      /* embers */
        if (g_ember[i].life > 0 && g_ember[i].y >= 4)
            gfx_plot((int)g_ember[i].x, (int)g_ember[i].y, pal_mix(TC(120, 30, 10), TC(255, 210, 90), g_ember[i].life * 12));
}

static void camp(Player *p)
{
    unsigned frame = 0;
    uint64_t anim = 0;
    int sel = 0;
    for (;;) {
        int i, k;
        char t[90];
        scr_clear(ATTR(GRAY, BLACK));
        ui_buttons_reset();
        snprintf(t, sizeof t, "%ld shards", p->shards);
        ui_header("Camp", t, LCYAN);
        /* the campfire */
        draw_campfire(frame);
        gfx_resolve_rect(0, 4, 26, 30, 1, 3);
        scr_put(3, 19, "Rest a while.", ATTR(GRAY, BLACK));
        scr_put(3, 20, "Spend the shards", ATTR(DGRAY, BLACK));
        scr_put(3, 21, "you carry.", ATTR(DGRAY, BLACK));
        scr_put(30, 3, "UPGRADES", ATTR(LCYAN, BLACK));
        for (i = 0; i < NUPGRADES; i++) {
            int lv = p->up[i], max = UPGRADES[i].max, cost = upgrade_cost(i, lv), y = 5 + i * 3, j;
            int can = lv < max && p->shards >= cost;
            uint8_t bg = i == sel ? BLUE : BLACK;
            scr_fill(30, y, 48, 2, ' ', ATTR(GRAY, bg));
            snprintf(t, sizeof t, "%d %s", i + 1, UPGRADES[i].name);
            scr_put(31, y, t, ATTR(can ? WHITE : GRAY, bg));
            for (j = 0; j < max; j++) scr_putc(52 + j * 2, y, j < lv ? 0xFE : 0xFA, ATTR(j < lv ? YELLOW : DGRAY, bg));
            scr_put(33, y + 1, UPGRADES[i].desc, ATTR(DGRAY == 0 ? GRAY : GRAY, bg));
            if (lv >= max) scr_put(68, y, "  MAXED", ATTR(LGREEN, bg));
            else { snprintf(t, sizeof t, "%5d \x04", cost); scr_put(70, y, t, ATTR(can ? YELLOW : DGRAY, bg)); }
            ui_button(30, y, 48, 100 + i);
            ui_button(30, y + 1, 48, 100 + i);
        }
        {                                              /* and one that never ends, for a player with everything */
            int y = 5 + NUPGRADES * 3, open = heart_open(p), cost = heart_cost(p->heart), can = open && p->shards >= cost && p->heart < HEART_MAX;
            uint8_t bg = sel == NUPGRADES ? BLUE : BLACK;
            scr_fill(30, y, 48, 2, ' ', ATTR(GRAY, bg));
            snprintf(t, sizeof t, "%d Prism Heart", NUPGRADES + 1);
            scr_put(31, y, t, ATTR(can ? WHITE : open ? GRAY : DGRAY, bg));
            if (p->heart) { snprintf(t, sizeof t, "level %d", p->heart); scr_put(52, y, t, ATTR(YELLOW, bg)); }
            scr_put(33, y + 1, open ? "+2 maximum health, as often as you like" : "Opens when the four above are maxed", ATTR(open ? GRAY : DGRAY, bg));
            if (open) { snprintf(t, sizeof t, "%5d \x04", cost); scr_put(70, y, t, ATTR(can ? YELLOW : DGRAY, bg)); }
            ui_button(30, y, 48, 100 + NUPGRADES);
            ui_button(30, y + 1, 48, 100 + NUPGRADES);
        }
        snprintf(t, sizeof t, "Health %d   Ruby power %d   Spells known %d of %d", player_max_hp(p), player_ruby_power(p), player_spells(p), NSPELLS);
        scr_put(30, 21, t, ATTR(GRAY, BLACK));
        ui_ticker(23);
        ui_footer("~1 ~2 ~3 ~4 ~5 buy   ~Up/~Down choose   ~Enter buy   ~Q back to the map");
        scr_flush();
        k = term_key(ui_tick_left(&anim, 90));
        fx_poll();
        {
            int n = ui_ticks(&anim, 90);
            frame += (unsigned)n;
            while (n-- > 0) fire_step(frame);
        }
        if (k == KEY_NONE) continue;
        if (k == KEY_HANGUP || k == 'q' || k == 'Q' || k == KEY_ESC) return;
        if (k == KEY_MOUSE) {
            int id;
            if (!g_mouse.press) continue;
            id = ui_button_at(g_mouse.x, g_mouse.y);
            if (id < 100) continue;
            if (sel != id - 100) { sel = id - 100; continue; }
            k = KEY_ENTER;
        }
        if (k == KEY_UP) sel = (sel + NUPGRADES) % (NUPGRADES + 1);
        else if (k == KEY_DOWN) sel = (sel + 1) % (NUPGRADES + 1);
        else if (k >= '1' && k <= '1' + NUPGRADES) { sel = k - '1'; k = KEY_ENTER; }
        if ((k == KEY_ENTER || k == ' ') && sel == NUPGRADES) {
            int cost = heart_cost(p->heart);
            if (heart_open(p) && p->shards >= cost && p->heart < HEART_MAX) {
                p->shards -= cost;
                p->heart++;
                player_save(p);
                fx_sfx(SFX_SPECIAL, 0);
            } else fx_sfx(SFX_BAD, 0);
        } else if (k == KEY_ENTER || k == ' ') {
            int lv = p->up[sel], cost = upgrade_cost(sel, lv);
            if (lv < UPGRADES[sel].max && p->shards >= cost) {
                p->shards -= cost;
                p->up[sel]++;
                player_save(p);
                fx_sfx(SFX_SPECIAL, 0);
            } else fx_sfx(SFX_BAD, 0);
        }
    }
}

/* the color floods back into a region */
static void restore_scene(Player *p, int region)
{
    char t[80];
    int i;
    Player before = *p;
    before.stage = region * 2 + 1;           /* the map as it was a moment ago */
    fx_jingle(1);
    for (i = 0; i < 36; i++) {
        scr_clear(ATTR(GRAY, BLACK));
        ui_header("Color restored", NULL, REGIONS[region].bright);
        if (term_24bit()) {                  /* the color floods back */
            g_bloom_region = region;
            g_bloom_sat = i < 12 ? GHOST_SAT : GHOST_SAT + (i - 12) * 18 > 256 ? 256 : GHOST_SAT + (i - 12) * 18;
            draw_map(p, (unsigned)i, 1);
            g_bloom_region = -1;
        } else
        draw_map(i < 12 ? &before : p, (unsigned)i, 1);
        if (i >= 12) {
            snprintf(t, sizeof t, "  %s blooms with color again!  ", REGIONS[region].name);
            scr_center(20, t, ATTR(i % 2 ? WHITE : REGIONS[region].bright, BLACK));
        }
        if (i >= 20 && region < NSPELLS - 1) {
            snprintf(t, sizeof t, "You learned %s: %s.", SPELLS[region + 1].name, SPELLS[region + 1].desc);
            scr_center(21, t, ATTR(SPELLS[region + 1].color, BLACK));
        }
        if (fx_rainbow_on()) fx_rainbow(i);
        scr_flush();
        term_sleep(i < 12 ? 70 : 90);
    }
    if (fx_rainbow_on()) fx_rainbow_off();
    scr_put(1, 22, "", 0);
    scr_center(23, "Press a key", ATTR(DGRAY, BLACK));
    scr_flush();
    ui_wait(15000);
}

static void ending(Player *p)
{
    static const char *L[] = {
        "The Hueless King shatters like a dropped lens.",
        "Light pours through the Pale Citadel and splits -",
        "red, blue, green, gold, violet, and the bright white of diamonds -",
        "and runs back out across the world, into every lantern and leaf.",
        "",
        "The world has its color back. For now.",
        "",
        "Prism+ unlocked: the journey begins again, harder, with",
        "every spell known and your upgrades kept. Career points grow.",
    };
    int i;
    long bonus = 2000L * (p->tier + 1);
    for (i = 0; i < 40; i++) {
        scr_clear(ATTR(GRAY, BLACK));
        gfx_clear(BLACK);
        {   /* a beam through a prism, splitting into the six colors */
            int k, reach = i * 3 > 34 ? 34 : i * 3;
            gfx_line(0, 17, 34, 17, WHITE);
            gfx_tri(34, 23, 40, 11, 46, 23, GRAY);
            gfx_tri(36, 22, 40, 14, 44, 22, LCYAN);
            for (k = 0; k < 6; k++) gfx_line(43, 17, 44 + reach, 10 + k * 2 + reach / 8, RB[(k + i / 2) % 6]);
        }
        {
            int k;
            for (k = 0; k < 7; k++) gfx_text(19 + k * 6, 1, (const char[]){ "THE END"[k], 0 }, 1, 1, RB[(k + i / 3) % 6], BLUE);
        }
        gfx_resolve_all();
        if (fx_rainbow_on()) fx_rainbow(i);
        if (i > 15) {
            int j;
            for (j = 0; j < 9; j++) scr_center(14 + j, L[j], ATTR(j >= 7 ? YELLOW : WHITE, BLACK));
        }
        scr_flush();
        term_sleep(90);
    }
    if (fx_rainbow_on()) fx_rainbow_off();
    {
        char t[60];
        ui_comma(bonus, t, sizeof t);
        scr_put(1, 23, "", 0);
        scr_printf(30, 23, ATTR(LGREEN, BLACK), "+%s career points!", t);
        scr_flush();
    }
    p->tier++;
    p->stage = 0;
    record_career(p, bonus);
    ui_wait(30000);
}

/* The fight being fought.  OpenDoors can end the door inside any call (a dropped
 * line, the time limit), so before_exit() settles it too: story_settle(). */
static BattleSetup *g_fight;
static Player *g_fighter;
static long g_run_score;                    /* the Gauntlet's earlier waves */

static void record_dropped(Player *p, const BattleSetup *bs, int won)
{
    g_fight = NULL;                         /* once only */
    if (won) { p->wins++; p->stage++; }
    p->shards += bs->shards;
    record_career(p, won ? bs->dealt : bs->dealt / 4);
    player_save(p);
}

static int record_gauntlet(Player *p, long score, int wave)
{
    int best = score > p->gauntlet_best;
    g_fight = NULL;
    if (best) { p->gauntlet_best = score; p->gauntlet_wave = wave; }
    player_save(p);
    if (best) ibbs_queue(p->name, score, IBBS_GAUNTLET);
    ibbs_nudge();
    record_career(p, score / 10);
    return best;
}

void story_settle(void)
{
    if (!g_fight) return;
    if (g_fight->mode == BT_GAUNTLET) record_gauntlet(g_fighter, g_run_score + g_fight->dealt, g_fight->wave);
    else { g_fighter->battles++; record_dropped(g_fighter, g_fight, g_fight->won); }
}

static void fight(Player *p)
{
    BattleSetup bs;
    int r, st = p->stage;
    long pts, shards;
    const EnemyDef *e = &ENEMIES[st];
    char t[3][80];
    const char *L[4];
    memset(&bs, 0, sizeof bs);
    bs.mode = BT_STORY;
    bs.stage = st;
    bs.tier = p->tier;
    g_fighter = p; g_fight = &bs;
    r = battle_run(p, &bs);
    fx_music(MUS_TITLE);
    g_fight = NULL;                         /* recorded below from here on */
    p->battles++;
    if (!term_online()) {
        /* dropped: keep what they earned */
        record_dropped(p, &bs, r == BR_WIN);
        return;
    }
    if (r == BR_WIN) {
        pts = (bs.dealt + 60L * (st + 1) + (e->boss ? 250 : 0)) * (1 + p->tier);
        shards = bs.shards + 8 + 3L * st + (e->boss ? 15 : 0);
        p->wins++;
        p->shards += shards;
        p->stage++;
        record_career(p, pts);
        snprintf(t[0], sizeof t[0], "%s: \"%s\"", e->name, e->defeat);
        snprintf(t[1], sizeof t[1], "+%ld career points    +%ld shards", pts, shards);
        snprintf(t[2], sizeof t[2], "Won in %ld turns.", bs.turns);
        L[0] = t[0]; L[1] = ""; L[2] = t[1]; L[3] = t[2];
        ui_dialog("Victory!", L, 4, LGREEN, 0, -1);
        if (e->boss && st == NSTAGES - 1) ending(p);
        else if (e->boss) restore_scene(p, e->region);
    } else {
        pts = bs.dealt / 4;
        p->losses++;
        p->shards += bs.shards;
        record_career(p, pts);
        player_save(p);
        snprintf(t[0], sizeof t[0], "%s %s", e->name, r == BR_LOSE ? "drives you back." : "watches you go.");
        snprintf(t[1], sizeof t[1], "You keep %ld shards and %ld career points.", bs.shards, pts);
        L[0] = t[0]; L[1] = t[1]; L[2] = ""; L[3] = "Visit the camp to grow stronger, then try again.";
        ui_dialog(r == BR_LOSE ? "Defeat" : "Fled", L, 4, LRED, 0, -1);
    }
}

void story_run(Player *p)
{
    unsigned frame = 0;
    uint64_t anim = 0;
    int dirty = 1;
    if (p->stage == 0 && p->battles == 0 && p->tier == 0) {
        static const char *L[] = {
            "Once the world was every color at once.",
            "Then the Hueless King drank it down, region by region,",
            "and left a gray map behind.",
            "",
            "You are a Prismwright: you can wake color from gems.",
            "Match them, and their light becomes your weapon.",
            "",
            "Win back the Ember Wastes first. Then the rest.",
        };
        if (ui_dialog("The Gray World", L, 8, LCYAN, 0, -1) == KEY_HANGUP) return;
    }
    fx_music(MUS_TITLE);
    for (;;) {
        int k, next;
        const EnemyDef *e;
        /* The King fell but the caller dropped before the ending: show it now,
         * with its reward, and go on to Prism+. There is no twelfth battle. */
        if (p->stage >= NSTAGES) { ending(p); if (!term_online()) return; fx_music(MUS_TITLE); continue; }
        next = p->stage;
        e = &ENEMIES[next];
        char t[100];
        (void)dirty;
        scr_clear(ATTR(GRAY, BLACK));
        ui_buttons_reset();
        if (p->tier) snprintf(t, sizeof t, "Prism+%d  \xFA  %ld shards", p->tier, p->shards);
        else snprintf(t, sizeof t, "%ld shards", p->shards);
        ui_header("The World Map", t, LCYAN);
        draw_map(p, frame, 1);
        snprintf(t, sizeof t, "Next: %s", e->name);
        scr_put(3, 20, t, ATTR(WHITE, BLACK));
        snprintf(t, sizeof t, "%s \xFA %s \xFA battle %d of %d", e->title, REGIONS[e->region].name, next + 1, NSTAGES);
        scr_put(3, 21, t, ATTR(REGIONS[e->region].bright, BLACK));
        scr_put(58, 20, " [F] Fight ", ATTR(WHITE, RED));
        ui_button(58, 20, 11, 'F');
        scr_put(70, 20, " [C] Camp ", ATTR(BLACK, CYAN));
        ui_button(70, 20, 10, 'C');
        ui_ticker(23);
        ui_footer(pad_present() ? "~A fight  ~X camp  ~B back to the title" : "~F fight  ~C camp  ~L lobby  ~Q back to the title");
        scr_flush();
        {
            static const PadKey KEYS[] = { { PAD_A, 'F' }, { PAD_START, 'F' }, { PAD_X, 'C' }, { PAD_B, KEY_ESC }, { PAD_SELECT, KEY_ESC }, { 0, 0 } };
            pad_play_keys(KEYS); pad_mode(PAD_PLAY);
            k = term_key(ui_tick_left(&anim, 150));
            pad_mode(PAD_MENU);
        }
        fx_poll();
        frame += (unsigned)ui_ticks(&anim, 150);
        if (k == KEY_NONE) continue;
        if (k == KEY_HANGUP) return;
        if (k == KEY_MOUSE) { if (!g_mouse.press) continue; k = ui_button_at(g_mouse.x, g_mouse.y); }
        if (k >= 'a' && k <= 'z') k -= 32;
        if (k == 'Q' || k == KEY_ESC) return;
        if (k == 'C') camp(p);
        else if (k == 'L') lobby_run();
        else if (k == 'F' || k == KEY_ENTER) {
            fight(p);
            if (!term_online()) return;
            fx_music(MUS_TITLE);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  The Gauntlet: wave after wave, health carried over, no camp.       */
/* ------------------------------------------------------------------ */
static int boon(BattleSetup *bs)
{
    static const char *L[] = {
        "Choose a blessing:",
        "",
        "  [1] Fortify   +20 maximum health, and heal fully",
        "  [2] Sharpen   +1 damage per Ruby",
        "  [3] Kindle    +2 spark at the start of each wave",
    };
    for (;;) {
        static const char *PL[] = {
            "Choose a blessing:",
            "",
            "  X: Fortify   +20 maximum health, and heal fully",
            "  Y: Sharpen   +1 damage per Ruby",
            "  B: Kindle    +2 spark at the start of each wave",
        };
        static const PadKey KEYS[] = { { PAD_X, '1' }, { PAD_Y, '2' }, { PAD_B, '3' }, { 0, 0 } };
        int k, pad = pad_present();
        pad_play_keys(KEYS); g_ui_pad_keys = 1;
        k = ui_dialog("A shrine glows", pad ? PL : L, 5, YELLOW, 0, -1);
        g_ui_pad_keys = 0;
        if (pad) switch (k) {                        /* the button's letter, typed */
            case 'x': case 'X': k = '1'; break;
            case 'y': case 'Y': k = '2'; break;
            case 'b': case 'B': k = '3'; break;
        }
        if (k == KEY_HANGUP) return 0;
        if (k == '1') { bs->hp_max += 20; bs->hp_in = bs->hp_max; return 1; }
        if (k == '2') { bs->ruby_bonus++; return 1; }
        if (k == '3') { bs->spark_bonus += 2; return 1; }
    }
}

void gauntlet_run(Player *p)
{
    BattleSetup bs;
    long score = 0;
    int wave, r = BR_WIN;
    uint32_t seed = (uint32_t)term_now();
    {
        static const char *L[] = {
            "Fight wave after wave of the King's creatures.",
            "Your health carries from wave to wave (you mend a little",
            "between them), and every third wave a shrine blesses you.",
            "",
            "How far can you get? Your best run goes on the boards.",
        };
        int k = ui_dialog("The Gauntlet", L, 5, LRED, 0, -1);
        if (k == KEY_HANGUP || k == KEY_ESC || k == 'q' || k == 'Q') return;
    }
    memset(&bs, 0, sizeof bs);
    bs.mode = BT_GAUNTLET;
    bs.hp_max = bs.hp_in = 100;
    g_run_score = 0; g_fighter = p; g_fight = &bs;
    for (wave = 1; ; wave++) {
        seed = seed * 1103515245u + 12345u;
        bs.wave = wave;
        bs.stage = wave % 5 == 0 ? 1 + 2 * (int)((seed >> 8) % 5) : 2 * (int)((seed >> 8) % 5);   /* a guardian every fifth wave */
        if (wave >= 15 && wave % 5 == 0) bs.stage = NSTAGES - 1;
        r = battle_run(p, &bs);
        score += bs.dealt;
        bs.dealt = 0;
        g_run_score = score;
        if (r != BR_WIN) break;
        score += 150L * wave;
        g_run_score = score;
        bs.hp_in = bs.hp_out + bs.hp_max / 4;
        if (bs.hp_in > bs.hp_max) bs.hp_in = bs.hp_max;
        if (!term_online()) break;
        {
            char a[80], b[80];
            const char *L[3];
            snprintf(a, sizeof a, "Score so far: %ld", score);
            snprintf(b, sizeof b, "Health: %d/%d (mended a quarter)", bs.hp_in, bs.hp_max);
            L[0] = a; L[1] = b; L[2] = "Press a key for the next wave.";
            fx_jingle(1);
            if (ui_dialog("Wave cleared!", L, 3, LGREEN, 0, -1) == KEY_HANGUP) break;
        }
        if (wave % 3 == 0 && !boon(&bs)) break;
    }
    fx_music(MUS_TITLE);
    {
        int best = record_gauntlet(p, score, wave);
        char a[80], b[80];
        const char *L[4];
        if (!term_online()) return;
        snprintf(a, sizeof a, "You fell on wave %d with %ld points.", wave, score);
        snprintf(b, sizeof b, "+%ld career points.", score / 10);
        L[0] = a; L[1] = b; L[2] = ""; L[3] = best ? "A NEW PERSONAL BEST!" : "";
        ui_dialog("The Gauntlet ends", L, best ? 4 : 2, best ? YELLOW : LRED, 0, -1);
    }
}
