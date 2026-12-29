#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
/* The real Story code, headless: a caller who drops as the King falls must get
 * the ending (and its reward) next time, not a battle past the last enemy. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../src/story.c"
Mouse g_mouse; Color g_px[PX_H][PX_W]; int term_24bit(void){return 0;} int term_256(void){return 0;} void term_rgb_of(Color c,int v[3]){(void)c;v[0]=v[1]=v[2]=0;} Color gfx_get(int x,int y){(void)x;(void)y;return 0;}
static int online=1,drop_in_battle,drop_at_ending,battles,saves,endings,last_stage=-1; static Player saved; static const char *keys="";
int battle_run(Player *p,BattleSetup *bs){(void)p;assert(bs->stage>=0 && bs->stage<NSTAGES);battles++;last_stage=bs->stage;bs->dealt=400;bs->shards=5;if(drop_in_battle)online=0;return BR_WIN;}
int player_save(const Player *p){saves++;saved=*p;return 1;}
int ibbs_queue(const char *n,long s,const char *b){(void)n;(void)s;(void)b;return 1;} void ibbs_nudge(void){}
int term_key(int ms){(void)ms;if(!online || !*keys)return KEY_HANGUP;return *keys++;}
int term_online(void){return online;} uint64_t term_now(void){return 1;} void term_sleep(int n){(void)n;}
int ui_dialog(const char*t,const char*const*l,int n,uint8_t a,int k,int w){(void)t;(void)l;(void)n;(void)a;(void)k;(void)w;return online?KEY_ENTER:KEY_HANGUP;}
int ui_wait(int n){(void)n;return KEY_ENTER;} int ui_tick_left(const uint64_t*p,int n){(void)p;return n;} int ui_ticks(uint64_t*p,int n){(void)p;(void)n;return 0;}
void ui_comma(long v,char*o,int n){snprintf(o,(size_t)n,"%ld",v);} void ui_button(int x,int y,int w,int i){(void)x;(void)y;(void)w;(void)i;} int ui_button_at(int x,int y){(void)x;(void)y;return -1;}
void ui_buttons_reset(void){} void ui_footer(const char*s){(void)s;} void ui_header(const char*a,const char*b,uint8_t c){(void)a;(void)b;(void)c;} void ui_ticker(int y){(void)y;}
void lobby_run(void){} void fx_jingle(int n){(void)n;} void fx_music(int n){(void)n;} void fx_poll(void){} void fx_rainbow(int n){(void)n;} void fx_rainbow_off(void){} int fx_rainbow_on(void){return 0;} void fx_sfx(int a,int b){(void)a;(void)b;}
void gfx_clear(Color c){(void)c;} void gfx_hline(int a,int b,int c,Color d){(void)a;(void)b;(void)c;(void)d;} void gfx_line(int a,int b,int c,int d,Color e){(void)a;(void)b;(void)c;(void)d;(void)e;}
void gfx_plot(int a,int b,Color c){(void)a;(void)b;(void)c;} void gfx_rect(int a,int b,int c,int d,Color e){(void)a;(void)b;(void)c;(void)d;(void)e;} void gfx_resolve_all(void){}
void gfx_resolve_rect(int a,int b,int c,int d,int e,int f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;} int gfx_text(int a,int b,const char*s,int c,int d,Color e,Color f){(void)a;(void)b;(void)s;(void)c;(void)d;(void)e;(void)f;return 0;}
void gfx_tri(int a,int b,int c,int d,int e,int f,Color g){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;}
void scr_center(int y,const char*s,uint8_t a){(void)y;(void)a;if(!strcmp(s,"The Hueless King shatters like a dropped lens."))endings++;if(endings && drop_at_ending)online=0;}
void scr_clear(uint8_t a){(void)a;} void scr_fill(int a,int b,int c,int d,unsigned char e,uint8_t f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;} void scr_flush(void){}
void scr_printf(int x,int y,uint8_t a,const char*f,...){(void)x;(void)y;(void)a;(void)f;} void scr_put(int x,int y,const char*s,uint8_t a){(void)x;(void)y;(void)s;(void)a;} void scr_putc(int x,int y,unsigned char c,uint8_t a){(void)x;(void)y;(void)c;(void)a;}
static void reset(Player *p,int tier,int stage){memset(p,0,sizeof *p);strcpy(p->name,"Finale");p->tier=tier;p->stage=stage;p->battles=20;p->career=1000;p->shards=50;p->up[0]=3;online=1;drop_in_battle=drop_at_ending=battles=saves=endings=0;}
/* no gamepad here */
int g_ui_pad_keys;
int pad_present(void) { return 0; }
int pad_mode(int m) { return m; }
void pad_play_keys(const PadKey *t) { (void)t; }

int main(void){Player p;int tier;
 for(tier=0;tier<3;tier++){long before;
  reset(&p,tier,NSTAGES-1);drop_in_battle=1;keys="F";story_run(&p);
  assert(battles==1 && last_stage==NSTAGES-1 && saved.stage==NSTAGES && saved.tier==tier && endings==0);
  /* next call: straight to the ending, once, then the first battle of Prism+ */
  before=saved.career;p=saved;online=1;drop_in_battle=0;battles=0;keys="FQ";story_run(&p);
  assert(endings>0 && battles==1 && last_stage==0 && saved.tier==tier+1 && saved.stage==1);
  assert(saved.shards>=55 && saved.up[0]==3 && p.career>before+2000L*(tier+1));
  endings=0;battles=0;keys="Q";story_run(&p);assert(!endings && !battles && p.tier==tier+1);
  /* drops again during the ending: the reward is still given exactly once */
  reset(&p,tier,NSTAGES);drop_at_ending=1;keys="F";story_run(&p);
  assert(!battles && saved.tier==tier+1 && saved.stage==0 && saved.career==1000+2000L*(tier+1));
  /* the ordinary finale is unchanged */
  reset(&p,tier,NSTAGES-1);keys="FQ";story_run(&p);assert(battles==1 && endings>0 && p.tier==tier+1 && p.stage==0);
 }
 puts("finale drop, recovery, reward once, ordinary ending: PASS");return 0;}
