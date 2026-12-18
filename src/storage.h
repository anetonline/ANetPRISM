#ifndef APR_STORAGE_H
#define APR_STORAGE_H
#include <stdio.h>
/* Lock files are persistent: never unlink them (doing so splits the lock). */
typedef struct { int fd; long owner; } AprLock;
#define APR_LOCK_INIT { -1, 0 }
int apr_lock(AprLock *lock, const char *path, int wait_ms);
void apr_unlock(AprLock *lock);
long apr_pid(void);
FILE *apr_temp(const char *path, char *tmp, size_t cap);
int apr_directory(const char *path);
int apr_sync_dir(const char *path);
int apr_atomic_bytes(const char *path, const void *data, size_t n);
int apr_atomic(const char *path, const char *text);
int apr_atomic_private(const char *path, const char *text);   /* a new file is owner-only */
/* Let the account that owns the folder use a file another account made there.
 * fresh: this process just created it. No-op on Windows (ACLs are inherited). */
void apr_share(int fd, const char *path, int fresh);
int apr_number(const char *s, long *n);
/* Faults exist only in regression binaries, never in release builds. */
#ifdef APR_FAULT_TESTING
int apr_fault(const char *point);
#else
#define apr_fault(point) 0
#endif
#endif
