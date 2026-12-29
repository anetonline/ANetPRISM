#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
/* ANetPRISM -- a match-three duel RPG door for BBS systems.
 * by StingRay - A-Net Online BBS
 *
 * Entry point: command-line tools, OpenDoors set-up, the caller's name and
 * record, then the title screen.  The modes are story.c, daily.c and the
 * Gauntlet (story.c); battles battle.c; the board board.c/play.c. */
#include "OpenDoor.h"
#include "dropfile.h"
#include "term.h"
#include "pad.h"
#include "fx.h"
#include "ui.h"
#include "game.h"
#include "modes.h"
#include "player.h"
#include "names.h"
#include "title.h"
#include "chat.h"
#include "ibbs.h"
#include "storage.h"
#ifndef _WIN32
#include "exepath.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#include <io.h>
#define getpid _getpid
#define strcasecmp _stricmp
#else
#include <strings.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static Player g_player;
static int    g_have_player = 0, g_locked = 0, g_term_up = 0;

/* ------------------------------------------------------------------ */
/*  Start in the door's own folder                                     */
/* ------------------------------------------------------------------ */
/* Every file the door keeps (data/, hub/sync.json) is relative to the
 * working directory.  Synchronet starts a door in its start-up directory,
 * but Mystic and some others start it in the BBS's own folder, where the
 * door would find no hub/sync.json (so "the lobby isn't set up") and would
 * scatter a data/ folder.  Unless the working directory holds the door's
 * hub/sync.json or its program, move to the folder the executable is in, first making the
 * drop-file path absolute so it still points at the right file. */
static char g_abs_drop[1024];

/* OpenDoors 6.4 also takes its drop file from DOORDROP_INI or BBSDEV_DRP.
 * A relative path there means the BBS's folder too: make it absolute before
 * the door moves. */
static void absolute_env(const char *var)
{
    static char keep[2][1600];
    static int used = 0;
    const char *v = getenv(var);
    char *slot;
    if (!v || !*v || used >= 2) return;
#ifdef _WIN32
    {
        char full[1024];
        if (!_fullpath(full, v, sizeof full) || !strcmp(full, v)) return;
        slot = keep[used++];
        snprintf(slot, sizeof keep[0], "%s=%s", var, full);
        _putenv(slot);
    }
#else
    {
        char cwd[512];
        if (v[0] == '/' || !getcwd(cwd, sizeof cwd) || strlen(cwd) + strlen(v) + 2 >= 1024) return;
        slot = keep[used++];
        snprintf(slot, sizeof keep[0], "%s/%s", cwd, v);
        setenv(var, slot, 1);
    }
#endif
}

static int exists(const char *p)
{
#ifdef _WIN32
    return _access(p, 0) == 0;
#else
    return access(p, F_OK) == 0;
#endif
}

static void go_home(int argc, char *argv[])
{
    char exe[1024], *slash;
    int i;
    if (exists("hub/sync.json")) return;     /* an enrolled door folder (Mystic's own never has one) */
#ifdef _WIN32
    {
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
        if (n == 0 || n >= sizeof exe) return;
        slash = strrchr(exe, '\\');
        if (!slash) slash = strrchr(exe, '/');
    }
#else
    {
        ssize_t n = apr_exe_path(exe, sizeof exe);
        if (n <= 0) return;
        exe[n] = 0;
        slash = strrchr(exe, '/');
    }
#endif
    if (!slash) return;
    if (exists(slash + 1)) return;          /* already in the executable's folder */
    slash[slash == exe ? 1 : 0] = 0;
    absolute_env("DOORDROP_INI");
    absolute_env("BBSDEV_DRP");
    for (i = 1; i < argc - 1; i++) {
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) {
#ifdef _WIN32
            if (_fullpath(g_abs_drop, argv[i + 1], sizeof g_abs_drop)) argv[i + 1] = g_abs_drop;
#else
            if (argv[i + 1][0] != '/') {
                char cwd[512];
                size_t a, b;
                if (getcwd(cwd, sizeof cwd) && (a = strlen(cwd)) + (b = strlen(argv[i + 1])) + 2 < sizeof g_abs_drop) {
                    memcpy(g_abs_drop, cwd, a);
                    g_abs_drop[a] = '/';
                    memcpy(g_abs_drop + a + 1, argv[i + 1], b + 1);
                    argv[i + 1] = g_abs_drop;
                }
            }
#endif
            break;
        }
    }
#ifdef _WIN32
    if (_chdir(exe) != 0) return;
#else
    if (chdir(exe) != 0) return;
#endif
}

/* ------------------------------------------------------------------ */
static int name_in_use(const char *name) { return player_exists(name); }
static void name_migrate(const char *from, const char *to) { player_rename(from, to); }
static const NamesHooks NAME_HOOKS = { "ANetPRISM", name_in_use, name_migrate };

static void goodbye(void)
{
    int i;
    static const uint8_t RB[6] = { LRED, YELLOW, LGREEN, LCYAN, LBLUE, LMAGENTA };
    for (i = 0; i < 14; i++) {
        int k;
        scr_clear(ATTR(GRAY, BLACK));
        for (k = 0; k < 6; k++) scr_fill(1 + k * 14 - (13 - i) * 6 > 0 ? 1 + k * 14 - (13 - i) * 6 : 1, 11, i * 6 > 80 ? 80 : i * 6, 1, 0xDF, ATTR(RB[k], RB[(k + 1) % 6]));
        scr_center(9, "Thank you for bringing back the color.", ATTR(WHITE, BLACK));
        scr_center(14, "ANetPRISM \xFA A-Net Online BBS", ATTR(DGRAY, BLACK));
        scr_flush();
        term_sleep(60);
    }
    term_sleep(600);
}

/* OpenDoors calls this on every exit, a dropped line included */
static void before_exit(void)
{
    if (g_have_player) { daily_settle(); story_settle(); player_save(&g_player); }
    if (g_locked) player_unlock();
    chat_stop();
    ibbs_spawn_sync();
    if (g_term_up) { pad_stop(); fx_stop(); term_shutdown(); g_term_up = 0; }
}

#ifndef _WIN32
/* A BBS that ends the door with a signal on hangup: treat it as a lost line, so
 * the run in progress is scored and saved on the way out.  A hang-up can signal
 * more than once (a pty does); a second TERM or INT still ends the door at once. */
extern volatile sig_atomic_t g_term_hangup;     /* term.c */
static void on_signal(int sig)
{
    if (sig != SIGHUP) signal(sig, SIG_DFL);
    g_term_hangup = 1;
}
#endif

static void already_playing(void)
{
    const char *L[3];
    L[0] = "You're already playing ANetPRISM on another node.";
    L[1] = "Finish that game first, then come back!";
    L[2] = "";
    ui_dialog("One at a time", L, 2, LRED, 0, 20000);
}

int main(int argc, char *argv[])
{
    char name[64];
    go_home(argc, argv);
#ifndef _WIN32
    /* A caller hanging up must read as lost carrier, not kill the door: two of
     * OpenDoors' socket sends (ODCom.c, the would-block retry and the one-byte
     * send) don't pass MSG_NOSIGNAL, so a frame big enough to fill the socket
     * buffer at the wrong moment raised SIGPIPE and skipped every cleanup. */
    signal(SIGPIPE, SIG_IGN);
#endif
    (void)apr_directory("data");
    if (argc == 2 && (!strcmp(argv[1], "--version") || !strcmp(argv[1], "-V"))) {
        printf("ANetPRISM v%s\n", APR_VERSION);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--rebuild-scores")) {
        int ok=scores_rebuild();
        puts(ok ? "Scores rebuilt; historical indexes and names preserved." : "Scores were not replaced; inspect permissions and player records.");
        return !ok;
    }
    {
        int rc = ibbs_cli(argc, argv);       /* --enroll / --sync / --interbbs-test */
        if (rc >= 0) return rc;
        rc = chat_cli(argc, argv);           /* --chat-test */
        if (rc >= 0) return rc;
    }
    ibbs_quiet();
    atexit(dropfile_cleanup);
    dropfile_fix(argc, argv);
    od_parse_cmd_line(argc, argv);
    od_control.od_disable |= DIS_NAME_PROMPT | DIS_BPS_SETTING;
    snprintf(od_control.od_prog_name, sizeof od_control.od_prog_name, "ANetPRISM");
    od_init();
    dropfile_cleanup();
    od_control.od_page_pausing = FALSE;
    od_control.od_inactivity = 0;          /* the game keeps its own idle timers */
    od_control.od_disable_inactivity = TRUE;
    od_control.od_no_ra_codes = TRUE;      /* chat lines are shown as typed */
    od_set_statusline(STATUS_NONE);
    od_control.od_before_exit = before_exit;

    if (!od_control.user_ansi && !od_control.user_avatar && !od_control.user_rip) {
        od_disp_str("\r\nANetPRISM needs an ANSI terminal (80x24).\r\n"
                    "Press C to try anyway, any other key to go back.\r\n");
        if ((od_get_key(TRUE) | 0x20) != 'c') od_exit(0, FALSE);
    }

    term_init();
    g_term_up = 1;
    fx_detect();
    pad_start();
    names_choose(&NAME_HOOKS, name, sizeof name);
    if (!term_online()) od_exit(0, FALSE);
    if (!player_lock(name)) { already_playing(); od_exit(0, FALSE); }
    g_locked = 1;
#ifndef _WIN32
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGINT, on_signal);
#endif
    if (player_load(&g_player, name)<0) {
        const char *lines[]={"Your player record could not be safely read.",
                             "Please ask your sysop to check data/players.",
                             "Your existing progress has been kept."};
        ui_dialog("Player record unavailable",lines,3,LRED,0,20000);
        od_exit(1,FALSE);
        return 1;
    }
    g_have_player = 1;
    g_fx.mouse = g_player.pref_mouse;
    g_fx.sound = g_player.pref_sound;
    g_fx.music = g_player.pref_music;
    fx_start();
    ui_ticker_enable(&g_player.pref_ticker);
    ui_color_enable(&g_player.pref_color);
    player_save(&g_player);
    ibbs_spawn_sync();
    chat_start(g_player.name);
    title_loop(&g_player);
    if (term_online()) goodbye();
    od_exit(0, FALSE);
    return 0;
}
