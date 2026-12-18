#include <stddef.h>
#include "storage.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#endif
#include "player.h"
#include "ibbs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
const UpgradeDef UPGRADES[NUPGRADES] = {{"","",0,8},{"","",0,5},{"","",0,5},{"","",0,4}};
int main(int argc, char **argv) {
    Player p; ScoreRow r[15]; int i, n;
    if(argc>2 && !strcmp(argv[1],"lock")) {
        if(!player_lock(argv[2])) return 2;
        puts("locked"); fflush(stdout);
#ifdef _WIN32
        Sleep(2000);
#else
        sleep(2);
#endif
        player_unlock(); return 0;
    }
#ifndef APR_LEGACY_DRIVER
    if(argc>2 && !strcmp(argv[1],"http")) {int k;long status;ibbs_quiet();
#ifndef _WIN32
        int fd,before=0,after=0;
        for(fd=0;fd<1024;fd++) if(fcntl(fd,F_GETFD)>=0) before++;
#endif
        for(k=0;k<10;k++){char *reply=ibbs_http(argv[2],"{}",NULL,&status);free(reply);}
#ifndef _WIN32
        for(fd=0;fd<1024;fd++) if(fcntl(fd,F_GETFD)>=0) after++;
        if(before!=after) return 9;
#endif
        return 0;}
    if(argc>2 && !strcmp(argv[1],"queue")) return !ibbs_queue(argv[2],123,"story");
    if(argc>1 && !strcmp(argv[1],"rebuild")) return !scores_rebuild();
    if(argc>2 && !strcmp(argv[1],"guard")) {AprLock l=APR_LOCK_INIT;
        if(!apr_lock(&l,argv[2],0)) return 2; puts("locked"); fflush(stdout);
#ifdef _WIN32
        Sleep(2000);
#else
        sleep(2);
#endif
        apr_unlock(&l); return 0;}
    if(argc>2 && (!strcmp(argv[1],"share") || !strcmp(argv[1],"share-replace"))) {
#ifdef _WIN32
        DWORD sharing=!strcmp(argv[1],"share-replace") ? FILE_SHARE_READ|FILE_SHARE_WRITE : 0;
        HANDLE h=CreateFileA(argv[2],GENERIC_READ,sharing,NULL,OPEN_EXISTING,0,NULL);
        if(h==INVALID_HANDLE_VALUE) return 3; puts("shared"); fflush(stdout); Sleep(argc>3 ? (DWORD)atoi(argv[3]) : 3000); CloseHandle(h); return 0;
#else
        return 77;
#endif
    }
#endif
    if(argc>2 && !strcmp(argv[1],"seed")) {int count=atoi(argv[2]);
        for(i=0;i<count;i++) {char name[41];snprintf(name,sizeof name,"Upgrade%04d",i);player_new(&p,name);
            p.stage=i%12;p.tier=i%4;p.career=1000000+i*11;p.shards=10000+i;p.wins=50+i;p.losses=4;p.battles=54+i;
            p.gauntlet_best=4000+i;p.gauntlet_wave=20;p.daily_date=today_utc();p.daily_score=200+i;p.daily_best=1000+i;p.daily_done=i%2;
            p.pref_mouse=i%2;p.pref_sound=(i+1)%2;p.pref_music=i%2;p.pref_ticker=(i+1)%2;
            {int j;for(j=0;j<NUPGRADES;j++)p.up[j]=i%(UPGRADES[j].max+1);}
            if(!player_save(&p)) return 1;
        } return 0;
    }
    if(argc>2 && !strcmp(argv[1],"advance")) {if(player_load(&p,argv[2])!=1)return 1;p.career+=7;p.shards+=3;return !player_save(&p);}
    if(argc>2 && !strcmp(argv[1],"export")) {
        if(player_load(&p,argv[2])!=1) return 1;
        printf("%s %d %d %ld %ld %d %d %d %d %ld %ld %ld %ld %d %ld %ld %ld %d %d %d %d %d %ld %ld\n",
            p.name,p.stage,p.tier,p.career,p.shards,p.up[0],p.up[1],p.up[2],p.up[3],p.wins,p.losses,p.battles,p.gauntlet_best,p.gauntlet_wave,
            p.daily_date,p.daily_score,p.daily_best,p.daily_done,p.pref_mouse,p.pref_sound,p.pref_music,p.pref_ticker,p.first_seen,p.last_seen);return 0;}
    if (argc > 2 && !strcmp(argv[1], "save")) {
        player_new(&p, argv[2]); p.career = argc > 3 ? atol(argv[3]) : 1;
        return !player_save(&p);
    }
    if (argc > 2 && !strcmp(argv[1], "load")) { printf("%d\n", player_load(&p, argv[2])); return 0; }
    if (argc > 1 && !strcmp(argv[1], "rank")) {
        n = scores_load(r, 15, 0); for(i=0;i<n;i++) printf("%s %ld\n",r[i].name,r[i].career); return 0;
    }
    return ibbs_cli(argc, argv);
}
