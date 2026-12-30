#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "dropfile.h"
#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#define strcasecmp _stricmp
#else
#include <unistd.h>
#include <strings.h>
#include <fcntl.h>
#endif
/* ------------------------------------------------------------------ */
/*  DOOR32.SYS fix-ups (the same as ANetRACE's and ANetFLIGHT's)       */
/* ------------------------------------------------------------------ */
/* 1. A negative handle (written by some BBSes for "use stdio") becomes a
 *    local/stdio session: lines 1-2 become 0 / 0.
 * 2. On Windows, comm type 0 still carries a baud rate, which makes
 *    OpenDoors try a serial port; line 3 becomes 0.
 * 3. OpenDoors keeps only 59 characters of the drop file's path, so a
 *    longer one was "Unable to read door information (drop) file": it gets
 *    a copy with a short name.
 * A real handle is never touched; OpenDoors gets a copy, not the BBS's file.
 * Only a file named *door32.sys is ever rewritten: a DOOR.SYS starts with
 * "COM0:", which also reads as 0. */
static char g_fixed_drop[128];
static int active;
#ifndef _WIN32
static char g_drop_dir[64];
#endif

void dropfile_cleanup(void)
{
    int ok=1;
    if(!active) return;
    if(g_fixed_drop[0] && remove(g_fixed_drop) && errno!=ENOENT) ok=0;
#ifndef _WIN32
    if(g_drop_dir[0] && rmdir(g_drop_dir) && errno!=ENOENT) ok=0;
#endif
    if(ok) active=0;
}

static int is_door32(const char *path)
{
    size_t n = strlen(path);
    return n >= 10 && strcasecmp(path + n - 10, "door32.sys") == 0;
}

void dropfile_fix(int argc, char *argv[])
{
    int i;
    dropfile_cleanup();
    if(active) return;
    g_fixed_drop[0]=0;
#ifndef _WIN32
    g_drop_dir[0]=0;
#endif
    for (i = 1; i < argc - 1; i++) {
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) {
            FILE *in = fopen(argv[i + 1], "r"), *out;
            char line[256], l1[64] = "", l2[64] = "", l3[64] = "";
            int n = 0, neg, local_win = 0, no_speed;
            int too_long = strlen(argv[i + 1]) >= 60;      /* sizeof od_control.info_path */
            if (!in) return;
            if (!is_door32(argv[i + 1])) { fclose(in); return; }
            if (!fgets(l1, sizeof l1, in) || !fgets(l2, sizeof l2, in)) { fclose(in); return; }
            if (!fgets(l3, sizeof l3, in)) l3[0] = 0;
            neg = atoi(l2) < 0;
            /* a caller on a socket whose speed is 0: OpenDoors would take that for
             * a local session, and the caller would see nothing */
            no_speed = atoi(l1) == 2 && atoi(l2) > 0 && atoi(l3) == 0;
#ifdef _WIN32
            local_win = neg || atoi(l1) == 0;
#endif
            if (!neg && !local_win && !too_long && !no_speed) { fclose(in); return; }
            if(apr_fault("drop_open")) {fclose(in); return;}
            rewind(in);
#ifdef _WIN32
            snprintf(g_fixed_drop, sizeof g_fixed_drop, "od%ddoor32.sys", (int)apr_pid());
#else
            strcpy(g_drop_dir,"/tmp/anetprism-drop-XXXXXX");
            if(!mkdtemp(g_drop_dir)) {fclose(in); g_drop_dir[0]=0; return;}
            snprintf(g_fixed_drop,sizeof g_fixed_drop,"%s/door32.sys",g_drop_dir);
            active=1;
#endif
#ifdef _WIN32
            out = fopen(g_fixed_drop, "w");
            if(out) active=1;
#else
            { int fd=open(g_fixed_drop,O_WRONLY|O_CREAT|O_EXCL,0600); out=fd<0 || apr_fault("drop_fdopen") ? NULL : fdopen(fd,"w");
              if(fd>=0 && !out) {close(fd); remove(g_fixed_drop);} }
#endif
            if (!out) { fclose(in); dropfile_cleanup(); return; }
            while (fgets(line, sizeof line, in)) {
                n++;
                if (n <= 2) fputs(neg ? "0\n" : line, out);
                else if (n == 3 && local_win) fputs("0\n", out);
                else if (n == 3 && no_speed) fputs("38400\n", out);
                else fputs(line, out);
            }
            { int ok=!ferror(in) && !ferror(out) && !apr_fault("drop_write");
              if(fclose(in)) ok=0;
              if(fclose(out)) ok=0;
              if(!ok) {dropfile_cleanup(); return;}
            }
            argv[i + 1] = g_fixed_drop;
            return;
        }
    }
}

