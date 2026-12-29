/* ANetPRISM -- the Daily Prism.  Every caller on every board gets the same
 * starting board, the same falling gems and the same twist each UTC day:
 * 30 moves, score as much as you can.  The first finished run is the one
 * that counts; after that it's practice. */
#include "modes.h"
#include "player.h"
#include "board.h"
#include "play.h"
#include "term.h"
#include "gfx.h"
#include "fx.h"
#include "ui.h"
#include "chat.h"
#include "lobby.h"
#include "ibbs.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define PX 52

typedef struct {
    Play pl;
    Player *p;
    int rule, moves, practice;
    long date;
    char date_text[32];
    long score, best_combo;
    int combo;
    char log[80];
    int burst;                           /* frames of the big-number flash */
} Daily;

static long days_since_epoch(long ymd)
{
    /* days from civil (Howard Hinnant's algorithm) */
    long y = ymd / 10000, m = (ymd / 100) % 100, d = ymd % 100, era, yoe, doy, doe;
    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

int daily_rule_today(void) { return (int)(days_since_epoch(today_utc()) % NDAILY); }

static void redraw(void *ctx)
{
    Daily *d = ctx;
    char t[80], day[32];
    int i, x;
    const DailyRule *r = &DAILY_RULES[d->rule];
    scr_clear(ATTR(GRAY, BLACK));
    ui_buttons_reset();
    snprintf(day,sizeof day,"%s",d->date_text);
    snprintf(t, sizeof t, "Daily Prism%s", d->practice ? " (practice)" : "");
    ui_header(t, day, YELLOW);
    play_draw(&d->pl);
    /* the panel */
    scr_put(PX, 3, "TODAY'S TWIST", ATTR(DGRAY, BLACK));
    scr_put(PX, 4, r->name, ATTR(YELLOW, BLACK));
    ui_wrap(PX, 5, 28, r->desc, ATTR(GRAY, BLACK), 2);
    scr_put(PX, 8, "SCORE", ATTR(DGRAY, BLACK));
    ui_comma(d->score, t, sizeof t);
    scr_printf(PX + (28 - (int)strlen(t)) / 2, 10, d->burst & 1 ? ATTR(WHITE, BLACK) : ATTR(YELLOW, BLACK), "%s", t);
    for (i = 0; i < 28; i++) { scr_putc(PX + i, 9, 0xC4, ATTR(BROWN, BLACK)); scr_putc(PX + i, 11, 0xC4, ATTR(BROWN, BLACK)); }
    scr_put(PX, 14, "MOVES LEFT", ATTR(DGRAY, BLACK));
    for (i = 0, x = PX; i < (DAILY_MOVES + 1) / 2; i++, x++) {      /* one cell per two moves */
        int left = d->moves - 2 * i;
        uint8_t on = ATTR(d->moves <= 5 ? LRED : LCYAN, BLACK);
        if (left >= 2) scr_putc(x, 15, 0xDB, on);
        else if (left == 1) scr_putc(x, 15, 0xDD, on);
        else scr_putc(x, 15, 0xFA, ATTR(DGRAY, BLACK));
    }
    snprintf(t, sizeof t, "%d", d->moves);
    scr_put(PX + 25, 14, t, ATTR(d->moves <= 5 ? LRED : WHITE, BLACK));
    if (d->best_combo > 1) { snprintf(t, sizeof t, "Best cascade x%ld", d->best_combo); scr_put(PX, 17, t, ATTR(LMAGENTA, BLACK)); }
    if (d->practice && d->p->daily_date == d->date && d->p->daily_done) {
        ui_comma(d->p->daily_score, t, sizeof t);
        scr_put(PX, 18, "Today's scored run:", ATTR(DGRAY, BLACK));
        scr_put(PX + 20, 18, t, ATTR(GRAY, BLACK));
    }
    {
        static const uint8_t C[6] = { LRED, LBLUE, LGREEN, YELLOW, LMAGENTA, LCYAN };
        for (i = 0; i < 6; i++) scr_putc(PX + i, 20, (unsigned char)"\x1e\xFE\x03\x04\xE9\x1f"[i], ATTR(C[i], BLACK));
        scr_put(PX + 7, 20, "every gem scores", ATTR(DGRAY, BLACK));
    }
    scr_printf(2, 21, ATTR(WHITE, BLACK), "%.49s", d->log);
    ui_ticker(23);
    if (pad_present()) ui_footer("Stick moves   ~A pick, then the stick swaps   ~X hint   START help   ~B give up");
    else ui_footer("~H hint  ~C chat  ~V colors  ~? help  ~Q give up   mouse: click two gems, or drag");
    ui_pops_draw();
    if (d->burst) d->burst--;
    scr_flush();
}

static void on_step(void *ctx, const Clear *c, int step)
{
    Daily *d = ctx;
    int i;
    double m = d->rule == 5 ? 1.0 + 1.0 * step : 1.0 + 0.5 * step;
    long pts = 0;
    for (i = 0; i < NCOLORS; i++) {
        long each = 10;
        if (d->rule == 0 && i == GEM_RUBY) each = 30;
        if (d->rule == 4 && i == GEM_DIAMOND) each = 60;
        if (d->rule == 6 && i == GEM_SAPPHIRE) each = 20;
        pts += c->gems[i] * each;
    }
    pts += c->gloom * (d->rule == 1 ? 150 : 25);
    pts += c->frost * (d->rule == 2 ? 80 : 15);
    pts += c->made * 40 + c->fired * 60 + c->prisms * 150;
    if (c->longest >= 5) pts += 200;
    pts = (long)(pts * m + 0.5);
    d->score += pts;
    if (step + 1 > d->combo) d->combo = step + 1;
    if (d->combo > d->best_combo) d->best_combo = d->combo;
    if (pts) {
        int col = (int)(d->pl.b.g[0][0].t);
        (void)col;
        ui_pop(18 + (step * 7) % 20, 10 - step % 5, step ? ATTR(YELLOW, BLACK) : ATTR(WHITE, BLACK), "+%ld%s", pts, step ? "!" : "");
        d->burst = 4;
    }
    if (step >= 2) snprintf(d->log, sizeof d->log, "Cascade x%d!  %s", step + 1, step >= 4 ? "INCREDIBLE!" : step >= 3 ? "Brilliant!" : "Nice!");
    if (c->prisms) snprintf(d->log, sizeof d->log, "A Prism splits the light!");
}

static void setup_board(Daily *d)
{
    long day = d->date;
    Board *b = &d->pl.b;
    int x, y, n;
    board_seed(b, (uint32_t)(day * 2654435761u) ^ 0x5eed1e55u);
    if (d->rule == 4) b->weight[GEM_DIAMOND] = 20;
    if (d->rule == 6) b->weight[GEM_SAPPHIRE] = 22;
    board_fill(b);
    if (d->rule == 1) board_add_gloom(b, 10);
    if (d->rule == 2) board_add_frost(b, 14);
    if (d->rule == 3) {
        for (n = 0; n < 2; ) {
            x = board_rand_n(b, BW); y = board_rand_n(b, BH);
            if (b->g[y][x].t < NCOLORS) { b->g[y][x].t = GEM_PRISM; b->g[y][x].sp = SP_NONE; n++; }
        }
    }
    board_ensure_move(b);       /* draws from the board's own generator: still the same board everywhere */
}

/* The scored run being played.  OpenDoors can end the door inside any call (a
 * dropped line, the time limit), so before_exit() settles it too. */
static Daily *g_run;

static void record_run(Daily *d)
{
    Player *p = d->p;
    g_run = NULL;                           /* once only */
    p->daily_date = d->date;
    p->daily_done = 1;
    p->daily_score = d->score;
    if (d->score > p->daily_best) p->daily_best = d->score;
    player_save(p);
    ibbs_queue_date(p->name, d->score, IBBS_DAILY, d->date);
    ibbs_nudge();
    record_career(p, d->score / 20);
}

void daily_settle(void) { if (g_run) record_run(g_run); }

static void results(Daily *d, int finished)
{
    char t[100], sc[32];
    const char *L[7];
    char l0[80], l1[80], l2[80], l3[80];
    int n = 0, rank = 0, total = 0;
    ui_comma(d->score, sc, sizeof sc);
    if (term_online()) redraw(d);           /* clear away any dialog under the results */
    if (!d->practice) {
        record_run(d);
        rank = scores_daily_rank(d->p->name,d->score,d->date,&total);
        if (finished) fx_jingle(1);
    }
    if (!term_online()) return;
    snprintf(l0, sizeof l0, "Final score: %s", sc);
    L[n++] = l0;
    snprintf(l1, sizeof l1, "Best cascade: x%ld", d->best_combo);
    L[n++] = l1;
    if (rank) {
        snprintf(l2, sizeof l2, "You're #%d of %d on this BBS today.", rank, total);
        L[n++] = l2;
        snprintf(l3, sizeof l3, "+%ld career points.%s", d->score / 20, ibbs_enabled() ? " Sent to the InterBBS board." : "");
        L[n++] = l3;
    } else if (d->practice) L[n++] = "Practice run: today's score is already in.";
    else {
        L[n++] = "Not ranked: score must be above zero.";
        snprintf(l3, sizeof l3, "+%ld career points.", d->score / 20);
        L[n++] = l3;
    }
    if (!finished && !d->practice) L[n++] = "(You stopped early: this is today's scored run.)";
    L[n++] = "";
    L[n++] = "A new Daily Prism arrives at midnight UTC.";
    snprintf(t, sizeof t, "%s", finished ? "Daily Prism complete!" : "Daily Prism ended");
    ui_dialog(t, L, n, YELLOW, 0, -1);
}

void daily_run(Player *p)
{
    Daily D, *d = &D;
    long today = today_utc();
    int k;
    uint64_t last_key, anim = 0;
    memset(d, 0, sizeof *d);
    d->p = p;
    d->date=today;
    { static const char *days[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
      static const char *months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
      snprintf(d->date_text,sizeof d->date_text,"%s %s %ld",days[(days_since_epoch(today)+4)%7],months[today/100%100-1],today%100); }
    d->rule = (int)(days_since_epoch(d->date) % NDAILY);
    d->moves = DAILY_MOVES;
    d->practice = p->daily_date==today && p->daily_done;
    {
        const char *L[8];
        char l1[80], l2[80];
        int n = 0;
        snprintf(l1, sizeof l1, "Today's twist: %s", DAILY_RULES[d->rule].name);
        snprintf(l2, sizeof l2, "  %s", DAILY_RULES[d->rule].desc);
        L[n++] = "Everyone on every A-Net board gets this exact puzzle today.";
        L[n++] = "You have 30 moves. Big matches, specials and cascades score most.";
        L[n++] = "";
        L[n++] = l1;
        L[n++] = l2;
        L[n++] = "";
        L[n++] = d->practice ? "You've played today's scored run: this one is practice."
                             : "Only your first run today counts - even if you stop early!";
        k = ui_dialog("The Daily Prism", L, n, YELLOW, 0, -1);
        if (k == KEY_HANGUP || k == KEY_ESC || k == 'q' || k == 'Q') return;
    }
    if (!d->practice) { Player before=*p; p->daily_date=d->date; p->daily_done = 1; p->daily_score = 0; if(!player_save(p)) {*p=before; return;} }   /* the attempt starts now */
    if (!d->practice) g_run = d;
    setup_board(d);
    play_init(&d->pl, 2, 4, redraw, d);
    d->pl.frame_color = YELLOW;
    ui_pops_clear();
    snprintf(d->log, sizeof d->log, "Make your first move!");
    fx_music(MUS_BATTLE);
    chat_set_location(0);
    last_key = term_now();
    while (d->moves > 0) {
        Move mv;
        int r, n;
        pad_play_keys(PLAY_PAD); pad_mode(PAD_PLAY);
        k = term_key(ui_tick_left(&anim, 90));
        pad_mode(PAD_MENU);
        fx_poll();
        if (k == KEY_HANGUP) { results(d, 0); return; }
        if ((n = ui_ticks(&anim, 90)) > 0) {          /* animate by the clock, not per wake-up */
            play_idle_tick(&d->pl);
            d->pl.frame += (unsigned)n;
            redraw(d);
        }
        if (k == KEY_NONE) {
            if (term_now() - last_key > 5 * 60 * 1000) { results(d, 0); return; }
            continue;
        }
        last_key = term_now();
        r = play_input(&d->pl, k, &mv);
        if (r == MV_KEY) {
            int c = mv.key < 256 ? toupper(mv.key) : mv.key;
#ifdef APR_TESTING
            if (c == '!') {
                int x1, y1, x2, y2;
                if (board_find_move(&d->pl.b, &x1, &y1, &x2, &y2)) { mv.kind = MV_SWAP; mv.x1 = x1; mv.y1 = y1; mv.x2 = x2; mv.y2 = y2; r = MV_SWAP; }
            } else
#endif
            if (c == 'H') { if (board_find_move(&d->pl.b, &d->pl.h1x, &d->pl.h1y, &d->pl.h2x, &d->pl.h2y)) d->pl.hint = 1; }
            else if (c == 'C') { lobby_run(); }
            else if (c == 'V') ui_color_toggle();
            else if (c == '?' || c == KEY_F1) {
                static const char *L[] = {
                    "Swap neighboring gems to make lines of 3 or more.",
                    "Every gem is worth points; today's twist changes some.",
                    "4 in a line makes a Flare, an L or T a Nova, 5 a Prism.",
                    "Cascades multiply: x1.5, x2, x2.5 ...",
                    "You have 30 moves. A swap that doesn't match is free.",
                    "V cycles 16 / 256 / 24-bit / HD color at any time.",
                };
                ui_dialog("Daily Prism", L, 6, YELLOW, 0, -1);
            } else if (c == 'Q' || c == KEY_ESC) {
                if (ui_confirm(d->practice ? "Stop practicing?" : "End today's scored run now? (Your score so far counts.)")) { results(d, 0); return; }
            }
        }
        if (r == MV_SWAP) {
            long before = d->score;
            d->combo = 0;
            d->log[0] = 0;
            if (play_resolve(&d->pl, mv.x1, mv.y1, mv.x2, mv.y2, on_step) > 0) {
                d->moves--;
                if (!d->log[0]) snprintf(d->log, sizeof d->log, "+%ld points.", d->score - before);
                if (d->moves == 5) snprintf(d->log, sizeof d->log, "Five moves left!");
            } else snprintf(d->log, sizeof d->log, "No match there - that swap was free.");
        }
        redraw(d);
    }
    { int i; for (i = 0; i < 12; i++) { d->pl.frame++; redraw(d); term_sleep(60); } }
    results(d, 1);
}
