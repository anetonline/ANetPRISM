#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
#if !defined(_WIN32) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "../src/dropfile.c"
#include <assert.h>
#include <sys/stat.h>
static void put(const char *path,const char *text){FILE*f=fopen(path,"wb");assert(f);assert(fputs(text,f)>=0);assert(!fclose(f));}
static void expect(const char *path,const char *text){char b[1024];FILE*f=fopen(path,"r");size_t n;assert(f);n=fread(b,1,sizeof b-1,f);b[n]=0;assert(!ferror(f));assert(!fclose(f));assert(!strcmp(b,text));}
static void fault(const char *point){
#ifdef _WIN32
 _putenv_s("APR_FAIL",point);
#else
 if(*point)assert(!setenv("APR_FAIL",point,1));else assert(!unsetenv("APR_FAIL"));
#endif
}
int main(void){char *original="input-door32.sys";char *a[]={"door","-D",original};const char *text="2\n-1\n38400\nSynthetic BBS\n1\nSynthetic Player\nAlias\n100\n10\n1\n1\n";
#ifndef _WIN32
 char legacy[128],victim[1024],cwd[900];int made;struct stat st;
 assert(getcwd(cwd,sizeof cwd));snprintf(victim,sizeof victim,"%s/victim",cwd);put(victim,"untouched\n");snprintf(legacy,sizeof legacy,"/tmp/od%ddoor32.sys",(int)apr_pid());made=symlink(victim,legacy)==0;
#endif
 put(original,text);dropfile_fix(3,a);assert(a[2]!=original);assert(strstr(a[2],"door32.sys"));expect(original,text);
#ifdef _WIN32
 {FILE*f=fopen(a[2],"r");char b[16];assert(f);assert(fgets(b,sizeof b,f)&&!strcmp(b,"0\n"));assert(fgets(b,sizeof b,f)&&!strcmp(b,"0\n"));assert(fgets(b,sizeof b,f)&&!strcmp(b,"0\n"));fclose(f);}
#else
 assert(!stat(a[2],&st)&&(st.st_mode&0777)==0600);assert(!stat(g_drop_dir,&st)&&(st.st_mode&0777)==0700);expect(victim,"untouched\n");if(made)assert(!unlink(legacy));
#endif
 dropfile_cleanup();{FILE*f=fopen(a[2],"r");assert(!f);}assert(!active);
 {const char *points[]={"drop_open","drop_write"
#ifndef _WIN32
 ,"drop_fdopen"
#endif
 };size_t i;for(i=0;i<sizeof points/sizeof points[0];i++){a[2]=original;fault(points[i]);dropfile_fix(3,a);assert(a[2]==original);assert(!active);expect(original,text);}}
 fault("");a[2]=original;put(original,"2\n");dropfile_fix(3,a);assert(a[2]==original&&!active);
 put(original,"2\n42\n38400\n");dropfile_fix(3,a);assert(a[2]==original&&!active);
 /* a real handle on a path OpenDoors has no room for: copied unchanged */
 {char longpath[]="a-path-that-is-longer-than-the-59-characters-OpenDoors-keeps-door32.sys";const char *real="2\n42\n38400\nSynthetic BBS\n";
  put(longpath,real);a[2]=longpath;dropfile_fix(3,a);assert(a[2]!=longpath&&active&&strlen(a[2])<60);
#ifndef _WIN32
  expect(a[2],real);
#endif
  expect(longpath,real);dropfile_cleanup();assert(!active);}
 put("input-DOOR.SYS",text);a[2]="input-DOOR.SYS";dropfile_fix(3,a);assert(!strcmp(a[2],"input-DOOR.SYS")&&!active);
 puts("DOOR32 original preservation, recognized basename, exclusive private copy, failure cleanup and real handles: PASS");return 0;}
