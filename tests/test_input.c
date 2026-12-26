#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
#include "play.h"
#include "term.h"
#include "fx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
Mouse g_mouse;
uint64_t term_now(void){return 1;} void fx_sfx(int a,int b){(void)a;(void)b;}
static int mouse(Play*p,int x,int y,int button,int press,int release,int motion){Move m;memset(&g_mouse,0,sizeof g_mouse);g_mouse.x=p->ox+x*CELL_W;g_mouse.y=p->oy+y*CELL_H;g_mouse.button=button;g_mouse.press=press;g_mouse.release=release;g_mouse.motion=motion;return play_input(p,KEY_MOUSE,&m);}
int main(void){Play p;Move m;memset(&p,0,sizeof p);board_seed(&p.b,1);board_fill(&p.b);play_init(&p,2,4,NULL,NULL);
 assert(mouse(&p,0,0,0,1,0,0)==MV_NONE);assert(mouse(&p,0,0,0,0,1,0)==MV_NONE);
 assert(mouse(&p,1,0,0,1,0,0)==MV_SWAP);assert(mouse(&p,2,0,0,0,1,0)==MV_NONE);
 assert(mouse(&p,0,0,0,1,0,0)==MV_NONE);assert(mouse(&p,1,0,0,0,0,1)==MV_NONE);assert(mouse(&p,1,0,0,0,1,0)==MV_SWAP);
 assert(mouse(&p,1,0,0,0,1,0)==MV_NONE);
 assert(mouse(&p,0,0,0,1,0,0)==MV_NONE);assert(mouse(&p,0,0,2,1,0,0)==MV_NONE);assert(mouse(&p,1,0,2,0,1,0)==MV_NONE);
 assert(play_input(&p,KEY_ENTER,&m)==MV_NONE);assert(play_input(&p,KEY_ENTER,&m)==MV_NONE);assert(play_input(&p,KEY_RIGHT,&m)==MV_SWAP);
 puts("click, drag, release, right cancel, keyboard: PASS");return 0;}
/* Headless drawing dependencies are linked explicitly on PE/COFF as well. */
void gfx_plot(int x,int y,uint8_t c){(void)x;(void)y;(void)c;}
void gfx_rect(int x,int y,int w,int h,uint8_t c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void gfx_resolve_rect(int x,int y,int w,int h,int a,int b){(void)x;(void)y;(void)w;(void)h;(void)a;(void)b;}
void scr_dbox(int x,int y,int w,int h,uint8_t c,const char*t){(void)x;(void)y;(void)w;(void)h;(void)c;(void)t;}
void fx_poll(void){} void term_sleep(int n){(void)n;} int term_256(void){return 0;} int fx_hd_on(void){return 0;} int fx_hd_tile_w(void){return 0;} int fx_hd_tile_h(void){return 0;} void scr_blit(int a,int b,int c,int d,int e,int f,int g,int h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;} int term_24bit(void){return 0;} void term_rgb_of(Color c,int v[3]){(void)c;v[0]=v[1]=v[2]=0;}
