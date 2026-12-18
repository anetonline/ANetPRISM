/* ANetPRISM -- the lobby screen.  See lobby.h. */
#include "lobby.h"
#include "chat.h"
#include "term.h"
#include "fx.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>

#define TOP 3
#define BOTTOM 20

/* "player @ bbs [game]: text": the name, the board, the game and the words
 * each get their own color.  Lobby notices are yellow, mail magenta. */
static void draw_line(int y, const char *s)
{
    const char *at = strstr(s, " @ "), *br = at ? strstr(at, " [") : NULL, *colon = br ? strstr(br, "]: ") : NULL;
    if (!strncmp(s, "[Lobby]", 7)) { scr_put(1, y, s, ATTR(YELLOW, BLACK)); return; }
    if (!strncmp(s, "[Mail", 5) || !strncmp(s, "[DM", 3)) { scr_put(1, y, s, ATTR(LMAGENTA, BLACK)); return; }
    if (s[0] == ' ' || !at || !br || !colon) { scr_put(1, y, s, ATTR(WHITE, BLACK)); return; }
    {
        char part[96];
        int x = 1;
        snprintf(part, sizeof part, "%.*s", (int)(at - s), s);
        scr_put(x, y, part, ATTR(LCYAN, BLACK)); x += (int)strlen(part);
        snprintf(part, sizeof part, "%.*s", (int)(br - at), at);
        scr_put(x, y, part, ATTR(DGRAY, BLACK)); x += (int)strlen(part);
        snprintf(part, sizeof part, "%.*s", (int)(colon + 1 - br), br);
        scr_put(x, y, part, strstr(part, "anetprism") ? ATTR(LMAGENTA, BLACK) : ATTR(MAGENTA, BLACK)); x += (int)strlen(part);
        scr_put(x, y, colon + 1, ATTR(WHITE, BLACK));
    }
}

void lobby_run(void)
{
    static char lines[CHAT_LINES][96];
    char input[CHAT_TEXT_MAX + 1] = "", t[96];
    int scroll = 0, dirty = 1;
    unsigned serial = 0, seen = ~0u;
    uint64_t last_draw = 0;
    if (!chat_on()) {
        const char *L[3];
        L[0] = "The A-Net lobby isn't set up on this BBS.";
        L[1] = "(Your sysop can join it by enrolling with the Score Hub.)";
        L[2] = chat_status();
        ui_dialog("Lobby", L, L[2][0] ? 3 : 2, LMAGENTA, 0, -1);
        return;
    }
    chat_set_location(1);
    for (;;) {
        int n = chat_lines(lines, CHAT_LINES, &serial), k, i, rows = BOTTOM - TOP + 1;
        if (serial != seen || dirty || term_now() - last_draw > 1000) {
            int p, b, c, first, maxscroll = n > rows ? n - rows : 0;
            if (serial != seen && seen != ~0u && scroll == 0) fx_sfx(SFX_CLICK, 3);
            seen = serial;
            if (scroll > maxscroll) scroll = maxscroll;
            scr_clear(ATTR(GRAY, BLACK));
            chat_counts(&p, &b, &c);
            snprintf(t, sizeof t, "%d online \xFA %d BBS%s \xFA %d chatting", p, b, b == 1 ? "" : "es", c);
            ui_header("The A-Net Lobby", t, LMAGENTA);
            for (i = 0; i < 80; i++) scr_putc(1 + i, 2, i % 2 ? 0xC4 : 0xC4, ATTR(i < 40 ? MAGENTA : BLUE, BLACK));
            first = n - rows - scroll;
            if (first < 0) first = 0;
            for (i = 0; i < rows && first + i < n - scroll; i++) draw_line(TOP + i, lines[first + i]);
            if (!n) scr_center(10, "No one has spoken yet. Say hello!", ATTR(DGRAY, BLACK));
            if (scroll) { snprintf(t, sizeof t, " \x18 %d more below \x18 ", scroll); scr_put(60, BOTTOM, t, ATTR(BLACK, BROWN)); }
            for (i = 0; i < 80; i++) scr_putc(1 + i, 21, 0xC4, ATTR(DGRAY, BLACK));
            if (chat_status()[0]) scr_put(3, 21, chat_status(), ATTR(LRED, BLACK));
            scr_put(1, 22, "\x10", ATTR(LMAGENTA, BLACK));
            ui_text_input(3, 22, 77, input, sizeof input, ATTR(WHITE, BLACK));
            snprintf(t, sizeof t, "%3d/%d", (int)strlen(input), CHAT_TEXT_MAX);
            scr_put(73, 23, t, ATTR(DGRAY, BLACK));
            ui_footer("~Enter send  ~P~g~U~p/~P~g~D~n scroll  ~/~h~e~l~p lobby commands  ~E~s~c back to the game");
            scr_flush();
            dirty = 0;
            last_draw = term_now();
        }
        k = term_key(150);
        fx_poll();
        if (k == KEY_NONE) continue;
        dirty = 1;
        if (k == KEY_HANGUP) break;
        if (k == KEY_ESC) break;
        if (k == KEY_MOUSE) {
            if (g_mouse.wheel) scroll += g_mouse.wheel < 0 ? 3 : -3;
            if (scroll < 0) scroll = 0;
            continue;
        }
        if (k == KEY_PGUP || k == KEY_UP) { scroll += k == KEY_UP ? 1 : 10; continue; }
        if (k == KEY_PGDN || k == KEY_DOWN) { scroll -= k == KEY_DOWN ? 1 : 10; if (scroll < 0) scroll = 0; continue; }
        if (k == KEY_BKSP || k == 8 || k == 127) { size_t l = strlen(input); if (l) input[l - 1] = 0; continue; }
        if (k == KEY_ENTER || k == '\r') {
            if (!strcmp(input, "/quit") || !strcmp(input, "/q") || !strcmp(input, "/exit")) break;
            if (input[0] && chat_send(input)) { input[0] = 0; scroll = 0; fx_sfx(SFX_SWAP, 0); }
            else if (input[0]) fx_sfx(SFX_BAD, 0);
            continue;
        }
        if (k >= 32 && k < 127 && k != '`' && strlen(input) < CHAT_TEXT_MAX) {
            size_t l = strlen(input);
            input[l] = (char)k; input[l + 1] = 0;
        }
    }
    chat_set_location(0);
    scr_invalidate();
}
