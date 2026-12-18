#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "storage.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <sys/stat.h>
#define close _close
#define fdopen _fdopen
#else
#include <unistd.h>
#include <sys/file.h>
#include <time.h>
#endif
long apr_pid(void) {
#ifdef _WIN32
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}
#ifdef APR_FAULT_TESTING
int apr_fault(const char *point) {
    const char *p = getenv("APR_FAIL"); return p && !strcmp(p, point);
}
#endif
int apr_lock(AprLock *l, const char *path, int wait_ms) {
    int elapsed;
    if (l->fd >= 0) return 0;
#ifdef _WIN32
    l->fd = _open(path, _O_RDWR|_O_CREAT|_O_BINARY|_O_NOINHERIT, _S_IREAD|_S_IWRITE);
#else
    l->fd = open(path, O_RDWR|O_CREAT|O_CLOEXEC, 0600);
#endif
    if (l->fd < 0) return 0;
    for (elapsed=0;;elapsed+=10) {
#ifdef _WIN32
        OVERLAPPED o = {0};
        if (LockFileEx((HANDLE)_get_osfhandle(l->fd), LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&o)) break;
        if (GetLastError()!=ERROR_LOCK_VIOLATION) goto fail;
#else
        if (!flock(l->fd, LOCK_EX|LOCK_NB)) break;
        if (errno!=EAGAIN && errno!=EWOULDBLOCK && errno!=EINTR) goto fail;
#endif
        if(elapsed >= wait_ms) goto fail;
#ifdef _WIN32
        Sleep(10);
#else
        { struct timespec t={0,10000000}; nanosleep(&t,NULL); }
#endif
    }
    l->owner=apr_pid(); return 1;
fail: close(l->fd); l->fd=-1; return 0;
}
void apr_unlock(AprLock *l) {
    if(l->fd < 0 || l->owner != apr_pid()) return;
    /* close releases only this descriptor's lock; inherited children never unlock it. */
    close(l->fd); l->fd=-1; l->owner=0;
}
FILE *apr_temp(const char *path, char *tmp, size_t cap) {
    int fd;
    if(snprintf(tmp,cap,"%s.XXXXXX",path)<0 || strlen(path)+8>cap) return NULL;
#ifdef _WIN32
    /* _mktemp_s alone is not secure; exclusive create handles collisions. */
    { int i; for(i=0;i<100;i++) {
        snprintf(tmp,cap,"%s.%ld.%lu.%d.tmp",path,apr_pid(),(unsigned long)GetTickCount(),i);
        fd=_open(tmp,_O_RDWR|_O_CREAT|_O_EXCL|_O_BINARY|_O_NOINHERIT,_S_IREAD|_S_IWRITE);
        if(fd>=0) break;
        if(errno!=EEXIST) return NULL;
      } if(i==100) return NULL;
    }
#else
    fd=mkstemp(tmp);
    if(fd>=0 && fcntl(fd,F_SETFD,FD_CLOEXEC)<0) {close(fd); remove(tmp); return NULL;}
#endif
    if(fd<0) return NULL;
    { FILE *f=fdopen(fd,"wb"); if(!f) {close(fd); remove(tmp);} return f; }
}
int apr_directory(const char *path) {
    int rc;
#ifdef _WIN32
    rc=CreateDirectoryA(path,NULL) ? 0 : -1;
    if(rc && GetLastError()!=ERROR_ALREADY_EXISTS) return 0;
#else
    rc=mkdir(path,0755);
    if(rc && errno!=EEXIST) return 0;
#endif
    return rc==0 ? apr_sync_dir(path) : 1;
}
int apr_sync_dir(const char *path) {
#ifdef _WIN32
    /* MoveFileEx WRITE_THROUGH supplies the supported rename guarantee.
     * Windows does not expose POSIX directory fsync semantics here. */
    (void)path; return !apr_fault("dirsync");
#else
    char parent[1024], *slash; int fd,ok;
    if(strlen(path)>=sizeof parent) return 0;
    strcpy(parent,path); slash=strrchr(parent,'/');
    if(slash) *slash=0; else strcpy(parent,".");
    fd=open(*parent ? parent : "/",O_RDONLY|O_DIRECTORY|O_CLOEXEC);
    if(fd<0) return 0;
    ok=!apr_fault("dirsync") && fsync(fd)==0;
    if(close(fd)) ok=0;
    return ok;
#endif
}
int apr_atomic(const char *path,const char *text) {return apr_atomic_bytes(path,text,strlen(text));}
int apr_atomic_bytes(const char *path, const void *data, size_t n) {
    char tmp[1024]; FILE *f; int ok;
    if(apr_fault("open")) return 0;
    f=apr_temp(path,tmp,sizeof tmp); if(!f) return 0;
#ifndef _WIN32
    { struct stat old;
      if(stat(path,&old)==0) {
          if(fchmod(fileno(f),old.st_mode & 0777)) {fclose(f);remove(tmp);return 0;}
      } else if(errno!=ENOENT) {fclose(f);remove(tmp);return 0;}
    }
#endif
    ok=!apr_fault("write") && fwrite(data,1,n,f)==n;
    if(fflush(f)) ok=0;
#ifdef _WIN32
    if(apr_fault("fsync") || _commit(_fileno(f))) ok=0;
#else
    if(apr_fault("fsync") || fsync(fileno(f))) ok=0;
#endif
    if(fclose(f) || apr_fault("close")) ok=0;
    if(ok && apr_fault("before_replace")) exit(93);
    if(ok && !apr_fault("rename")) {
#ifdef _WIN32
        ok=MoveFileExA(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        ok=rename(tmp,path)==0;
#endif
    } else ok=0;
    if(ok && apr_fault("after_replace")) exit(94);
    if(!ok) remove(tmp);
    else ok=apr_sync_dir(path);
    return ok;
}
int apr_number(const char *s, long *n) {
    char *e; long v;
    if(!s || !*s) return 0;
    errno=0; v=strtol(s,&e,10);
    if(errno==ERANGE || *e) return 0;
    *n=v; return 1;
}
