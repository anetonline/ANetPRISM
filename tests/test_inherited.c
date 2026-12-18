#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "storage.h"
#include <assert.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
int main(void){AprLock l=APR_LOCK_INIT,other=APR_LOCK_INIT;assert(apr_lock(&l,"inherit.guard",0));
 /* CRT descriptors were created non-inheritable; no child can unlock this handle. */
 {DWORD flags;assert(GetHandleInformation((HANDLE)_get_osfhandle(l.fd),&flags));assert(!(flags&HANDLE_FLAG_INHERIT));}
 assert(!apr_lock(&other,"inherit.guard",0));apr_unlock(&other);assert(!apr_lock(&other,"inherit.guard",0));apr_unlock(&l);assert(apr_lock(&other,"inherit.guard",1000));apr_unlock(&other);puts("Windows noninheritance and unauthorized release: PASS");return 0;}
#else
#include <sys/wait.h>
#include <unistd.h>
int main(void){AprLock l=APR_LOCK_INIT,other=APR_LOCK_INIT;int pipefd[2],st;pid_t p;char c;
 assert(pipe(pipefd)==0);assert(apr_lock(&l,"inherit.guard",0));p=fork();assert(p>=0);
 if(!p){close(pipefd[0]);apr_unlock(&l);assert(!apr_lock(&other,"inherit.guard",0));assert(write(pipefd[1],"a",1)==1);close(l.fd);_exit(0);}
 close(pipefd[1]);assert(read(pipefd[0],&c,1)==1);close(pipefd[0]);assert(waitpid(p,&st,0)==p && WIFEXITED(st) && WEXITSTATUS(st)==0);
 assert(!apr_lock(&other,"inherit.guard",0));apr_unlock(&other);apr_unlock(&l);assert(apr_lock(&other,"inherit.guard",0));apr_unlock(&other);puts("fork inherited descriptor and unauthorized release: PASS");return 0;}
#endif
