/* ANetPRISM -- the A-Net shared lobby (hub chat), the same lobby the other
 * A-Net doors use.  A background thread keeps this caller's presence alive
 * and fetches new lines; the game only reads the copies kept here, so a slow
 * or missing hub never stalls a frame.
 *
 * Uses the door's hub identity (hub/sync.json).  The chat address defaults
 * to <hub url>/v1/chat; "chat_url" in sync.json overrides it, and
 * "chat": false turns the lobby off. */
#ifndef APR_CHAT_H
#define APR_CHAT_H

#include <stddef.h>

#define CHAT_LINES 80
#define CHAT_TEXT_MAX 160

int  chat_start(const char *player);     /* 0 when there's no hub identity */
void chat_stop(void);                    /* says goodbye; waits at most ~3s */
int  chat_on(void);
void chat_set_location(int in_lobby);    /* 1: the lobby screen, 0: playing */
int  chat_send(const char *text);        /* queues it; 0 if refused locally */
/* newest line within the last few minutes, for the in-game ticker */
int  chat_ticker(char *out, size_t n);
/* copies up to max lines (oldest first) into out[i]; returns the count */
int  chat_lines(char out[][96], int max, unsigned *serial);
void chat_counts(int *players, int *bbses, int *chatting);
const char *chat_status(void);           /* "" when fine */
int  chat_cli(int argc, char *argv[]);   /* --chat-test NAME */

#endif
