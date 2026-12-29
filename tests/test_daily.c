#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
/* Runs the actual daily flow against deterministic clocks and a headless UI. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define today_utc clock_today
#include "../src/daily.c"
static long day=20261217,queued_date; static int phase,calls,queues,saves,cancel,save_ok=1,online,rank_value=1,total_value=1;
static Player persisted;
static char dialog_text[8][160]; static int dialog_count;
long clock_today(void) { calls++; return day; }
int player_save(const Player *p) {saves++; if(save_ok) persisted=*p; return save_ok;}
int scores_daily_rank(const char *n,long s,long dt,int *total) {(void)n;(void)s; assert(dt==20261217 || dt==20261218); *total=total_value; return rank_value;}
int ibbs_queue_date(const char *n,long s,const char *b,long dt) {(void)n;(void)s;(void)b;queues++;queued_date=dt;return 1;}
int ibbs_enabled(void){return 1;} void ibbs_nudge(void){}
void record_career(Player *p,long n){p->career+=n;}
const DailyRule DAILY_RULES[NDAILY]={{"a","a"},{"b","b"},{"c","c"},{"d","d"},{"e","e"},{"f","f"},{"g","g"}};
int ui_dialog(const char *t,const char *const *l,int n,uint8_t a,int ask,int ms){int i;(void)a;(void)ask;(void)ms;if(!strcmp(t,"Daily Prism ended")||!strcmp(t,"Daily Prism complete!")){dialog_count=n<8?n:8;for(i=0;i<dialog_count;i++)snprintf(dialog_text[i],sizeof dialog_text[i],"%s",l[i]);}if(phase==1)day=20261218;return cancel?KEY_ESC:KEY_ENTER;}
int term_key(int ms){(void)ms;if(phase==2)day=20261218;return KEY_HANGUP;}
int term_online(void){return online;} uint64_t term_now(void){return 1;} void term_sleep(int n){(void)n;}
void play_init(Play *p,int x,int y,RedrawFn r,void *c){(void)p;(void)x;(void)y;(void)r;(void)c;}
void play_draw(Play*p){(void)p;} void play_idle_tick(Play*p){(void)p;}
int play_input(Play*p,int k,Move*m){(void)p;(void)k;(void)m;return 0;}
int play_resolve(Play*p,int x,int y,int z,int w,StepFn f){(void)p;(void)x;(void)y;(void)z;(void)w;(void)f;return 0;}
void fx_poll(void){} void fx_jingle(int n){(void)n;} void fx_music(int n){(void)n;}
void lobby_run(void){} void chat_set_location(int n){(void)n;}
void scr_clear(uint8_t a){(void)a;} void scr_flush(void){}
void scr_put(int x,int y,const char*s,uint8_t a){(void)x;(void)y;(void)s;(void)a;}
void scr_putc(int x,int y,unsigned char c,uint8_t a){(void)x;(void)y;(void)c;(void)a;}
void scr_printf(int x,int y,uint8_t a,const char*f,...){(void)x;(void)y;(void)a;(void)f;}
void ui_buttons_reset(void){} void ui_pops_clear(void){} void ui_pops_draw(void){}
void ui_header(const char*a,const char*b,uint8_t c){(void)a;(void)b;(void)c;} void ui_footer(const char*s){(void)s;}
void ui_ticker(int n){(void)n;} void ui_pop(int x,int y,uint8_t a,const char*f,...){(void)x;(void)y;(void)a;(void)f;}
void ui_wrap(int x,int y,int w,const char*s,uint8_t a,int n){(void)x;(void)y;(void)w;(void)s;(void)a;(void)n;}
void ui_comma(long v,char*out,int n){snprintf(out,(size_t)n,"%ld",v);if(phase==3)day=20261218;}
int ui_confirm(const char*s){(void)s;return 1;} int ui_tick_left(const uint64_t*p,int n){(void)p;return n;} int ui_ticks(uint64_t*p,int n){(void)p;(void)n;return 0;}
/* no gamepad here */
const PadKey PLAY_PAD[] = { { 0, 0 } };
int pad_present(void) { return 0; }
int pad_mode(int m) { return m; }
void pad_play_keys(const PadKey *t) { (void)t; }

int main(void){Player p;int mode,i,found;
 for(mode=1;mode<=3;mode++) {memset(&p,0,sizeof p);phase=mode;calls=queues=saves=0;day=20261217;
   daily_run(&p);assert(calls==1 && p.daily_date==20261217 && persisted.daily_done==1 && queued_date==20261217 && queues==1);
   day=20261218; calls=queues=0; daily_run(&p);assert(calls==1 && p.daily_date==20261218 && queues==1);
   calls=queues=0;daily_run(&p);assert(calls==1 && queues==0);
 }
 memset(&p,0,sizeof p);p.daily_date=20261216;p.daily_score=123;cancel=1;daily_run(&p);assert(p.daily_date==20261216 && p.daily_score==123);cancel=0;
 save_ok=0;daily_run(&p);assert(p.daily_date==20261216 && p.daily_score==123);
 memset(&p,0,sizeof p);phase=0;day=20261217;online=1;save_ok=1;rank_value=0;total_value=0;dialog_count=0;
 daily_run(&p);found=0;for(i=0;i<dialog_count;i++)if(!strcmp(dialog_text[i],"Not ranked: score must be above zero."))found=1;
 assert(found);for(i=0;i<dialog_count;i++)assert(!strstr(dialog_text[i],"#1 of 0") && !strstr(dialog_text[i],"Sent to"));
 puts("daily intro/gameplay/results midnight, next day, practice, cancellation and failed start: PASS");return 0;}
