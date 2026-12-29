"""Compare actual historical/current Daily setup functions and board generators."""
import datetime,hashlib,json,pathlib,subprocess

def verify(root,work):
 def function(text,name):
  start=text.index('static ',text.index('static ') if name=='days_since_epoch' else 0)
  # Select the definition, then preserve its original bytes without edits.
  import re
  match=re.search(r'static [^\n]+\b'+name+r'\([^\n]*\)\s*\{',text)
  assert match,name
  brace=text.index('{',match.start());depth=1;end=brace+1
  while depth:
   depth+=(text[end]=='{')-(text[end]=='}');end+=1
  return text[match.start():end]
 dates=[int((datetime.date(2024,1,1)+datetime.timedelta(days=i)).strftime('%Y%m%d')) for i in range(1461)]
 outputs=[]
 for tag,src in [('v107',root/'tests/legacy-v107/full/src'),('v108',root/'src')]:
  daily=(src/'daily.c').read_text()
  code='#include "board.h"\n#include <stdio.h>\n#include <string.h>\n#define NDAILY 7\n#ifdef _WIN32\n#include <fcntl.h>\n#include <io.h>\n#define BINARY_OUTPUT _setmode(1,_O_BINARY)\n#else\n#define BINARY_OUTPUT (void)0\n#endif\nstatic long date;\nlong today_utc(void){return date;}\ntypedef struct {struct {Board b;} pl;int rule;long date;} Daily;\n'
  code+=function(daily,'days_since_epoch')+'\n'+function(daily,'setup_board')
  code+='\nint main(void){BINARY_OUTPUT;while(scanf("%ld",&date)==1){Daily d;int i;memset(&d,0,sizeof d);d.date=date;d.rule=(int)(days_since_epoch(date)%NDAILY);setup_board(&d);fwrite(&d.rule,sizeof d.rule,1,stdout);fwrite(&d.pl.b,sizeof d.pl.b,1,stdout);for(i=0;i<256;i++){unsigned r=board_rand(&d.pl.b);fwrite(&r,sizeof r,1,stdout);}}return ferror(stdout)?1:0;}\n'
  harness=work/(tag+'-daily.c');harness.write_text(code);exe=work/(tag+'-daily')
  subprocess.run(['cc','-std=c99','-O2','-I',str(src),str(harness),str(src/'board.c'),'-o',str(exe)],check=True)
  outputs.append(subprocess.run([str(exe)],input=''.join(str(d)+'\n' for d in dates).encode(),capture_output=True,check=True).stdout)
 size=len(outputs[0])//len(dates);assert len(outputs[0])==len(outputs[1])==size*len(dates)
 changed=[d for i,d in enumerate(dates) if outputs[0][i*size:(i+1)*size]!=outputs[1][i*size:(i+1)*size]]
 # 2027-07-17 had no legal move before 1.2.0, which reshuffles it; every other day must be the same
 assert changed==[20270717],('Daily definitions diverged',changed)
 return {'dates':len(dates),'range':[dates[0],dates[-1]],'following_rng_values_per_date':256,'rule_board_hazards_weights_rng_identical_except':changed,'sha256':hashlib.sha256(outputs[0]).hexdigest()}
