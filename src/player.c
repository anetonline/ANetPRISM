/* ANetPRISM -- player records.  See player.h.
 *
 * A record is a small text file of key=value lines, data/players/<file>.ply,
 * where <file> is the name made filename-safe plus a hash (so "Bob!" and
 * "Bob?" never share one).  Writes go to a temp file and are renamed over. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(__APPLE__) && !defined(__FreeBSD__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "player.h"
#include "sha256.h"
#include "storage.h"
#include <limits.h>
#ifndef _WIN32
#include <dirent.h>
#include <strings.h>
#else
#define strcasecmp _stricmp
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#define MKDIR(p) mkdir((p), 0755)
#define RMDIR(p) rmdir(p)
#endif

#define PDIR "data/players"
#define INDEX "data/scores.tsv"
#define INDEX_LOCK "data/scores.lock"

static void file_for(const char *name, char *out, size_t n, const char *ext)
{
    char base[24], h[65], low[64];
    size_t i, j = 0;
    for (i = 0; name[i] && i < sizeof low - 1; i++) low[i] = (char)((name[i] >= 'A' && name[i] <= 'Z') ? name[i] + 32 : name[i]);
    low[i] = 0;
    for (i = 0; low[i] && j < 16; i++) {
        char c = low[i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) base[j++] = c;
        else if (j && base[j - 1] != '_') base[j++] = '_';
    }
    base[j] = 0;
    sha_hex(low, strlen(low), h);               /* case-insensitive: "bob" and "Bob" are one player */
    snprintf(out, n, PDIR "/%s-%.8s.%s", base[0] ? base : "p", h, ext);
}

static int ensure_dirs(void) { (void)hmac_hex; return apr_directory("data") && apr_directory(PDIR); }

long today_utc(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    if (!tm) return 20260101L;
    return (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday;
}

void today_text(char *out, int n)
{
    static const char *D[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char *M[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    if (!tm) { snprintf(out, (size_t)n, "today"); return; }
    snprintf(out, (size_t)n, "%s %s %d", D[tm->tm_wday], M[tm->tm_mon], tm->tm_mday);
}

void player_new(Player *p, const char *name)
{
    memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", name);
    p->pref_mouse = p->pref_sound = p->pref_music = p->pref_ticker = 1;
    p->first_seen = p->last_seen = (long)time(NULL);
}

/* A missing record with historical score evidence must not become a fresh
 * character. Reservations survive derived-index reconstruction and renames. */
static int name_in_file(const char *path,const char *name)
{
    char line[512]; FILE *f=fopen(path,"r"); int found=0;
    if(!f) return errno==ENOENT ? 0 : -1;
    while(fgets(line,sizeof line,f)) {
        size_t n;
        if(!strchr(line,'\n')) {found=-1;break;}
        n=strcspn(line,"\t\r\n");if(n>40)n=40;line[n]=0;
        if(!strcasecmp(line,name)) {found=1;break;}
    }
    if(ferror(f)) found=-1;
    if(fclose(f)) found=-1;
    return found;
}
static int historical_name(const char *name)
{
    int a=name_in_file("data/scores-reserved.txt",name),b;
    if(a) return a;
    b=name_in_file(INDEX,name);return b;
}

int player_exists(const char *name)
{
    char path[200];
    struct stat st;
    file_for(name, path, sizeof path, "ply");
    return stat(path, &st) == 0 || historical_name(name)!=0;
}

/* key=value; unknown keys are ignored, missing ones keep player_new's values */
int player_load(Player *p, const char *name)
{
    char path[200], line[200];
    FILE *f;
    Player parsed; int seen_name=0, seen_stage=0, seen_career=0, seen_last=0, bad=0;
    player_new(&parsed, name);
    file_for(name, path, sizeof path, "ply");
    f = fopen(path, "r");
    if (!f) { if(errno==ENOENT && historical_name(name)==0) { player_new(p,name); return 0; } return -1; }
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '='), *v;
        long n;
        if (!strchr(line, '\n')) { bad=1; break; }
        if (!eq) { bad=1; break; }
        *eq = 0;
        v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
        n = 0;
#define L(k, field) if (!strcmp(line, k)) { if(!apr_number(v,&n)) bad=1; else parsed.field=n; }
#define I(k, field) if (!strcmp(line, k)) { if(!apr_number(v,&n) || n<INT_MIN || n>INT_MAX) bad=1; else parsed.field=(int)n; }
        if (!strcmp(line, "name")) {
            if(!*v || strlen(v)>=sizeof parsed.name || strcasecmp(v,name)) bad=1;
            else { strcpy(parsed.name,v); seen_name=1; }
        }
        I("stage", stage); I("tier", tier); L("career", career); L("shards", shards);
        I("prism_heart", heart);
        I("up_vitality", up[UP_VITALITY]); I("up_edge", up[UP_EDGE]); I("up_ward", up[UP_WARD]); I("up_well", up[UP_WELL]);
        L("wins", wins); L("losses", losses); L("battles", battles);
        L("gauntlet_best", gauntlet_best); I("gauntlet_wave", gauntlet_wave);
        L("daily_date", daily_date); L("daily_score", daily_score); L("daily_best", daily_best); I("daily_done", daily_done);
        I("pref_mouse", pref_mouse); I("pref_sound", pref_sound); I("pref_music", pref_music); I("pref_ticker", pref_ticker);
        I("pref_color", pref_color);
        L("first_seen", first_seen); L("last_seen", last_seen);
#undef L
#undef I
        if(!strcmp(line,"stage")) seen_stage=1;
        if(!strcmp(line,"career")) seen_career=1;
        if(!strcmp(line,"last_seen")) seen_last=1;
    }
    if(ferror(f)) bad=1;
    if(fclose(f)) bad=1;
    if(bad || !seen_name || !seen_stage || !seen_career || !seen_last) return -1;
    /* Do not silently normalize persisted progress. Invalid ranges fail closed. */
    if(parsed.stage<0 || parsed.stage>NSTAGES || parsed.tier<0 || parsed.shards<0) return -1;
    if(parsed.heart<0 || parsed.heart>HEART_MAX) return -1;
    {int i; for(i=0;i<NUPGRADES;i++) if(parsed.up[i]<0 || parsed.up[i]>UPGRADES[i].max) return -1;}
    *p=parsed;
    return 1;
}

/* Player files are authoritative. Always rebuild while holding the index lock.
 * No shared dirty bit is cleared: a concurrent save can never lose its marker.
 * Readers scan player files even if a previous index update failed. */
static int visit_players(int (*visit)(const Player *, void *), void *ctx)
{
    int ok=1;
#ifdef _WIN32
    WIN32_FIND_DATAA ent; HANDLE d=FindFirstFileA(PDIR "/*.ply", &ent);
    if(d==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND || GetLastError()==ERROR_PATH_NOT_FOUND;   /* nobody has played yet */
    do {
        const char *nm=ent.cFileName;
#else
    struct dirent *ent; DIR *d=opendir(PDIR);
    if(!d) return errno==ENOENT;
    errno=0;
    while((ent=readdir(d))!=NULL) {
        const char *nm=ent->d_name;
#endif
        char path[512], line[200], name[41]=""; FILE *f; Player p;
        size_t len=strlen(nm);
        if(len<4 || strcmp(nm+len-4,".ply")) continue;
        snprintf(path,sizeof path,PDIR "/%s",nm);
        f=fopen(path,"r");
        if(!f) { ok=0; continue; }
        while(fgets(line,sizeof line,f)) if(!strncmp(line,"name=",5)) {
            line[strcspn(line,"\r\n")]=0;
            if(strlen(line+5)<sizeof name) strcpy(name,line+5);
            break;
        }
        if(ferror(f)) ok=0;
        if(fclose(f)) ok=0;
        if(!*name || player_load(&p,name)!=1) { ok=0; continue; }
        { char expected[200]; file_for(name,expected,sizeof expected,"ply");
          if(strcmp(expected,path)) {ok=0; continue;} }
        if(!visit(&p,ctx)) {ok=0; break;}
#ifndef _WIN32
        errno=0;
#endif
    }
#ifdef _WIN32
    while(FindNextFileA(d,&ent));
    if(GetLastError()!=ERROR_NO_MORE_FILES) ok=0;
    FindClose(d);
#else
    if(errno) ok=0;
    if(closedir(d)) ok=0;
#endif
    return ok;
}
typedef struct { char *s; size_t used, cap; } IndexText;
static int index_row(const Player *p, void *ctx)
{
    IndexText *t=ctx; char line[300]; size_t len;
    int n=snprintf(line,sizeof line,"%s\t%ld\t%ld\t%ld\t%d\t%d\t%ld\n",p->name,p->career,p->daily_score,p->gauntlet_best,p->stage,p->tier,p->daily_date);
    if(n<0 || (size_t)n>=sizeof line) return 0;
    len=(size_t)n;
    if(t->used+len+1>t->cap) {
        size_t cap=(t->used+len+1)*2; char *next;
        if(apr_fault("alloc")) return 0;
        next=realloc(t->s,cap); if(!next) return 0; t->s=next; t->cap=cap;
    }
    memcpy(t->s+t->used,line,len+1); t->used+=len; return 1;
}
static int cmp_line(const void *a,const void *b) {return strcmp(*(const char *const *)a,*(const char *const *)b);}
static int reconciliation(char *old,const char *current)
{
    char *fresh=NULL,*report=NULL,**a=NULL,**b=NULL,*p;size_t na=0,nb=0,i=0,j=0,used=0,cap;
    int ok=0;
    if(!old) old="";
    fresh=malloc(strlen(current)+1); if(!fresh) goto done; strcpy(fresh,current);
    for(p=old;*p;p++) if(*p=='\n') na++;
    for(p=fresh;*p;p++) if(*p=='\n') nb++;
    a=malloc((na+1)*sizeof *a); b=malloc((nb+1)*sizeof *b);
    cap=strlen(old)+strlen(current)+(na+nb+2)*32+1024;report=malloc(cap);
    if(!a || !b || !report) goto done;
    na=nb=0;
    for(p=old;*p;) {char *e=strchr(p,'\n');a[na++]=p;if(!e) break;*e=0;p=e+1;}
    for(p=fresh;*p;) {char *e=strchr(p,'\n');b[nb++]=p;if(!e) break;*e=0;p=e+1;}
    qsort(a,na,sizeof *a,cmp_line);qsort(b,nb,sizeof *b,cmp_line);
    used=(size_t)snprintf(report,cap,"Previous index bytes are preserved in data/scores-history/. Previous-only rows need review for orphan, duplicate, stale or corrupted values; authoritative-only rows are recovered from player files. Scores are never recovered by inventing player progress.\n");
    while(i<na || j<nb) {
        int order=i==na ? 1 : j==nb ? -1 : strcmp(a[i],b[j]);int n;
        if(!order) {i++;j++;continue;}
        n=snprintf(report+used,cap-used,"%s: %s\n",order<0 ? "previous-only" : "authoritative-only",order<0 ? a[i++] : b[j++]);
        if(n<0 || (size_t)n>=cap-used) goto done;
        used+=(size_t)n;
    }
    ok=apr_atomic("data/scores-reconciliation.txt",report);
done:free(a);free(b);free(fresh);free(report);return ok;
}
typedef char ReservedName[41];
static int cmp_reserved(const void *a,const void *b) {return strcasecmp((const char *)a,(const char *)b);}
static int reserve_names(const char *previous,size_t previous_len,const char *current)
{
    FILE *f; char *existing=NULL,*out=NULL; ReservedName *names=NULL;
    size_t lengths[3]={0,previous_len,strlen(current)},n=0,cap=0,i,j,used=0; const char *sources[3]; int ok=0;
    f=fopen("data/scores-reserved.txt","rb");
    if(f) {
        long size;
        if(fseek(f,0,SEEK_END) || (size=ftell(f))<0 || fseek(f,0,SEEK_SET)) {fclose(f);return 0;}
        existing=malloc((size_t)size+1);
        if(!existing || fread(existing,1,(size_t)size,f)!=(size_t)size) {free(existing);fclose(f);return 0;}
        if(fclose(f)) {free(existing);return 0;}
        if(memchr(existing,0,(size_t)size) || (size && existing[size-1]!='\n')) {free(existing);return 0;}
        existing[size]=0;lengths[0]=(size_t)size;
    } else if(errno!=ENOENT) return 0;
    sources[0]=existing;sources[1]=previous;sources[2]=current;
    for(i=0;i<3;i++) {
        size_t offset=0;
        while(offset<lengths[i]) {
            const char *p=sources[i]+offset,*end=memchr(p,'\n',lengths[i]-offset);
            size_t len=end ? (size_t)(end-p) : lengths[i]-offset,k;
            offset+=len+(end!=NULL);
            for(k=0;k<len && k<40 && p[k] && p[k]!='\t' && p[k]!='\r';k++);
            if(!k)continue;
            if(n==cap) {
                size_t next=cap ? cap*2 : 128; ReservedName *b;
                if(next<cap || next>SIZE_MAX/sizeof *names) goto done;
                b=realloc(names,next*sizeof *names);if(!b)goto done;names=b;cap=next;
            }
            memcpy(names[n],p,k);names[n][k]=0;n++;
        }
    }
    if(n>1) qsort(names,n,sizeof *names,cmp_reserved);
    if(n>(SIZE_MAX-1)/42)goto done;
    out=malloc(n*42+1);if(!out)goto done;
    for(j=0;j<n;j++) if(!j || strcasecmp(names[j],names[j-1])) {
        size_t len=strlen(names[j]);memcpy(out+used,names[j],len);used+=len;out[used++]='\n';
    }
    out[used]=0;ok=apr_atomic("data/scores-reserved.txt",out);
done:free(existing);free(names);free(out);return ok;
}

/* Every changed index leaves a snapshot, so the folder would grow for ever. Keep
 * the oldest (the index as it was before the first rebuild, the one that can hold
 * rows no player file has), the newest HISTORY_KEEP, and the one just recorded.
 * Only files this door named are ever touched. */
#define HISTORY_DIR "data/scores-history"
#define HISTORY_KEEP 20
typedef struct { char name[70]; time_t when; } Snapshot;
static int cmp_snapshot(const void *a,const void *b)
{
    const Snapshot *x=a,*y=b;
    return x->when<y->when ? -1 : x->when>y->when ? 1 : strcmp(x->name,y->name);
}
static void prune_history(const char *current)
{
    Snapshot *list=NULL; size_t n=0,cap=0,i; int ok=1; char path[200];
#ifdef _WIN32
    WIN32_FIND_DATAA ent; HANDLE d=FindFirstFileA(HISTORY_DIR "/*.tsv",&ent);
    if(d==INVALID_HANDLE_VALUE) return;
    do {
        const char *nm=ent.cFileName;
#else
    struct dirent *ent; DIR *d=opendir(HISTORY_DIR);
    if(!d) return;
    while((ent=readdir(d))!=NULL) {
        const char *nm=ent->d_name;
#endif
        struct stat st;
        if(strlen(nm)!=68 || strspn(nm,"0123456789abcdef")!=64 || strcmp(nm+64,".tsv")) continue;
        snprintf(path,sizeof path,HISTORY_DIR "/%.68s",nm);
        if(stat(path,&st)) continue;
        if(n==cap) {
            size_t next=cap ? cap*2 : 64; Snapshot *b=realloc(list,next*sizeof *list);
            if(!b) {ok=0;break;}
            list=b;cap=next;
        }
        snprintf(list[n].name,sizeof list[n].name,"%.68s",nm); list[n++].when=st.st_mtime;
#ifdef _WIN32
    } while(FindNextFileA(d,&ent));
    FindClose(d);
#else
    }
    closedir(d);
#endif
    if(ok && n>HISTORY_KEEP+1) {
        qsort(list,n,sizeof *list,cmp_snapshot);
        for(i=1;i<n-HISTORY_KEEP;i++) if(strncmp(list[i].name,current,64)) {
            snprintf(path,sizeof path,HISTORY_DIR "/%s",list[i].name); (void)remove(path);
        }
    }
    free(list);
}

int scores_rebuild(void)
{
    AprLock l=APR_LOCK_INIT; IndexText text={NULL,0,0}; int ok; char *previous=NULL,snapshot[65]=""; size_t previous_len=0;
    if(!apr_lock(&l,INDEX_LOCK ".guard",3000)) return 0;
    /* Preserve every previous index, including orphan/historical rows. A content
     * address avoids repeated copies without ever overwriting prior evidence. */
    { FILE *f=fopen(INDEX,"rb");
      if(f) { long n; char *old=NULL,hash[65],path[200];
        if(fseek(f,0,SEEK_END) || (n=ftell(f))<0 || fseek(f,0,SEEK_SET)) {fclose(f); apr_unlock(&l); return 0;}
        old=malloc((size_t)n+1);
        if(!old || fread(old,1,(size_t)n,f)!=(size_t)n) {free(old); fclose(f); apr_unlock(&l); return 0;}
        if(fclose(f)) {free(old); apr_unlock(&l); return 0;}
        sha_hex(old,(size_t)n,hash); if(!apr_directory("data/scores-history")) {free(old); apr_unlock(&l); return 0;}
        snprintf(path,sizeof path,"data/scores-history/%s.tsv",hash);
        { struct stat st; /* already kept: leave its date, which says when it was first seen */
          if((stat(path,&st) || (long)st.st_size!=n) && !apr_atomic_bytes(path,old,(size_t)n)) {free(old); apr_unlock(&l); return 0;} }
        strcpy(snapshot,hash);
        old[n]=0; previous=old; previous_len=(size_t)n;
      } else if(errno!=ENOENT) {apr_unlock(&l); return 0;}
    }
    ok=visit_players(index_row,&text);
    if(ok) {
        ok=reserve_names(previous,previous_len,text.s ? text.s : "");
        if(ok) ok=reconciliation(previous,text.s ? text.s : "");
        if(ok && !apr_fault("index_replace")) ok=apr_atomic(INDEX,text.s ? text.s : "");
        else ok=0;
    }
    if(ok && *snapshot) prune_history(snapshot);
    free(previous); free(text.s); apr_unlock(&l); return ok;
}

int player_save(const Player *p)
{
    char path[200], text[2048];
    int ok;
    Player existing;
    if(player_load(&existing,p->name)<0) return 0;
    if(!ensure_dirs()) return 0;
    file_for(p->name, path, sizeof path, "ply");
    snprintf(text, sizeof text,
             "name=%s\nstage=%d\ntier=%d\ncareer=%ld\nshards=%ld\n"
             "up_vitality=%d\nup_edge=%d\nup_ward=%d\nup_well=%d\nprism_heart=%d\n"
             "wins=%ld\nlosses=%ld\nbattles=%ld\ngauntlet_best=%ld\ngauntlet_wave=%d\n"
             "daily_date=%ld\ndaily_score=%ld\ndaily_best=%ld\ndaily_done=%d\n"
             "pref_mouse=%d\npref_sound=%d\npref_music=%d\npref_ticker=%d\n"
             "pref_color=%d\n"
             "first_seen=%ld\nlast_seen=%ld\n",
             p->name, p->stage, p->tier, p->career, p->shards,
             p->up[UP_VITALITY], p->up[UP_EDGE], p->up[UP_WARD], p->up[UP_WELL], p->heart,
             p->wins, p->losses, p->battles, p->gauntlet_best, p->gauntlet_wave,
             p->daily_date, p->daily_score, p->daily_best, p->daily_done,
             p->pref_mouse, p->pref_sound, p->pref_music, p->pref_ticker,
             p->pref_color >= 0 && p->pref_color <= 4 ? p->pref_color : 0,
             p->first_seen, (long)time(NULL));
    ok = apr_atomic(path, text);
    /* Rankings always scan authoritative records; refresh the derived index
     * on demand, avoiding an O(population) rewrite on every gameplay save. */
    return ok;
}

void player_rename(const char *from, const char *to)
{
    Player p;
    char a[200], b[200];
    if (player_load(&p, from)!=1 || player_exists(to)) return;
    snprintf(p.name, sizeof p.name, "%s", to);
    file_for(from, a, sizeof a, "ply");
    file_for(to, b, sizeof b, "ply");
    if (player_save(&p)) {
        if (strcmp(a, b) && remove(a)) return;
        (void)scores_rebuild();
    }
}

/* ------------------------------------------------------------------ */
static AprLock session=APR_LOCK_INIT;
/* Honor legacy directory locks held by an older door. Never expire live owners.
 * Unknown ownership fails closed; the sysop can inspect an abandoned legacy lock. */
int player_lock(const char *name)
{
    char legacy[200], pidpath[220], guard[220]; struct stat st;
    if(!ensure_dirs()) return 0;
    if(session.fd>=0) return 0;
    file_for(name,legacy,sizeof legacy,"lock");
    snprintf(guard,sizeof guard,"%s.guard",legacy);
    if(!apr_lock(&session,guard,0)) return 0;
    if(stat(legacy,&st)==0) {
        FILE *f; long pid=0; int alive=1;
        snprintf(pidpath,sizeof pidpath,"%s/pid",legacy);
        f=fopen(pidpath,"r");
        if(f) {
            char id[80]; long candidate;
            if(fgets(id,sizeof id,f) && strchr(id,'\n') && fgetc(f)==EOF && !ferror(f)) {
                id[strcspn(id,"\r\n")]=0;
                if(apr_number(id,&candidate) && candidate>0 && candidate<=INT_MAX) pid=candidate;
            }
            if(fclose(f)) pid=0;
        }
        if(pid>0) {
#ifdef _WIN32
            HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,(DWORD)pid);
            if(h) { alive=WaitForSingleObject(h,0)!=WAIT_OBJECT_0; CloseHandle(h); }
            else alive=GetLastError()!=ERROR_INVALID_PARAMETER;
#else
            alive=kill((pid_t)pid,0)==0 || errno!=ESRCH;
#endif
        }
        if(alive || remove(pidpath) || RMDIR(legacy)) {apr_unlock(&session); return 0;}
    } else if(errno!=ENOENT) { apr_unlock(&session); return 0; }
    return 1;
}
void player_unlock(void) { apr_unlock(&session); }

/* ------------------------------------------------------------------ */
static int g_by;
static long key_of(const ScoreRow *r) { return g_by == 0 ? r->career : g_by == 1 ? r->daily : r->gauntlet; }
static int cmp_rows(const void *a, const void *b)
{
    long x = key_of(a), y = key_of(b);
    return x < y ? 1 : x > y ? -1 : strcmp(((const ScoreRow *)a)->name, ((const ScoreRow *)b)->name);
}

typedef struct { ScoreRow *rows; int n,max,by; long date; const char *name; long score; int rank,total; } Ranking;
static int rank_row(const Player *p, void *ctx)
{
    Ranking *r=ctx; ScoreRow row; long key;
    memset(&row,0,sizeof row); snprintf(row.name,sizeof row.name,"%s",p->name);
    row.career=p->career; row.daily_date=p->daily_date;
    row.daily=p->daily_date==r->date ? p->daily_score : 0;
    row.gauntlet=p->gauntlet_best; row.stage=p->stage; row.tier=p->tier;
    key=r->by==0 ? row.career : r->by==1 ? row.daily : row.gauntlet;
    if(r->by && key<=0) return 1;
    r->total++;
    if(r->name && (key>r->score || (key==r->score && strcmp(row.name,r->name)<0))) r->rank++;
    if(r->max>0) {
        g_by=r->by;
        if(r->n<r->max) r->rows[r->n++]=row;
        else if(cmp_rows(&row,&r->rows[r->n-1])<0) r->rows[r->n-1]=row;
        qsort(r->rows,(size_t)r->n,sizeof row,cmp_rows);
    }
    return 1;
}
int scores_load(ScoreRow *rows, int max, int by)
{
    Ranking r={rows,0,max,by,0,NULL,0,0,0};
    r.date=today_utc(); (void)scores_rebuild();
    (void)visit_players(rank_row,&r); return r.n;
}
int scores_daily_rank(const char *name, long score, long date, int *total)
{
    Ranking r={NULL,0,0,1,0,name,score,0,0};
    r.date=date; (void)visit_players(rank_row,&r); *total=r.total; return r.rank+1;
}
