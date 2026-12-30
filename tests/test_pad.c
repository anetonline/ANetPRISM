#ifdef NDEBUG
#error Regression assertions must remain enabled
#endif
/* Which names a screen shows: the gamepad's buttons only while it is the last
 * thing used, the keys otherwise. */
#include <assert.h>
#include <stdio.h>
#include "term.h"
#include "pad.h"
TermCaps g_caps;
uint64_t term_now(void){return 1;} int term_online(void){return 1;} int term_key(int n){(void)n;return KEY_NONE;} void term_ctl(const char*s){(void)s;}
static void plug(int in){long v[3];v[0]=in?1:5;v[1]=1;v[2]=0;pad_report(v,3);}
static void button(int b,int down){long v[5];v[0]=3;v[1]=1;v[2]=1;v[3]=b;v[4]=down;pad_report(v,5);}
static void stick(long zigzag){long v[5];v[0]=3;v[1]=1;v[2]=3;v[3]=0;v[4]=zigzag;pad_report(v,5);}
int main(void){
 static const PadKey KEYS[]={{PAD_X,'1'},{PAD_B,'3'},{0,0}};
 g_caps.pads=1;pad_start();
 assert(!pad_present());plug(1);assert(!pad_present());                  /* plugged in, never touched */
 stick(200);assert(!pad_present() && !pad_key());                        /* a worn stick is not a hand */
 button(PAD_A,1);assert(pad_present() && pad_key()==KEY_ENTER);button(PAD_A,0);assert(pad_present());
 pad_keyboard();assert(!pad_present());                                  /* a key */
 stick(65534);assert(pad_present() && pad_key()==KEY_RIGHT);stick(0);
 assert(pad_letter('A')==KEY_ENTER && pad_letter('B')==KEY_ESC && pad_letter('X')=='X' && pad_letter('Q')=='Q');
 pad_mode(PAD_PLAY);pad_play_keys(KEYS);
 assert(pad_letter('X')=='1' && pad_letter('B')=='3' && pad_letter('A')=='A');
 pad_keyboard();assert(pad_letter('X')=='X');                            /* the keyboard's own X */
 button(PAD_X,1);assert(pad_key()=='1' && pad_present());plug(0);assert(!pad_present());
 puts("gamepad or key names, footer letters, unplugging: PASS");return 0;}
