if not __debug__:raise RuntimeError('Regression assertions must remain enabled')
"""data/scores-history stays bounded and never loses the original index."""
import hashlib,os,pathlib,subprocess,sys,tempfile
T=1600000000 # ordinary dates: Windows can't convert times next to 1970 in every zone
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='apr-history-') as td:
 r=pathlib.Path(td);h=r/'data/scores-history';index=r/'data/scores.tsv'
 def run(*a):x=subprocess.run([exe,*a],cwd=r,capture_output=True,text=True,timeout=60);assert x.returncode==0,(a,x.stdout,x.stderr)
 sha=lambda b:hashlib.sha256(b).hexdigest()+'.tsv'
 (r/'data').mkdir();run('rebuild');assert index.read_bytes()==b''          # nobody has played yet
 run('save','Keeper','5');original=b'Keeper\t5\t0\t0\t0\t0\t0\nOrphan\t9\t0\t0\t0\t0\t0\n';index.write_bytes(original);seen=[]
 for i in range(60):
  before=index.read_bytes();run('rebuild');name=sha(before)
  assert (h/name).read_bytes()==before
  if name not in seen:seen.append(name)
  os.utime(h/name,(T+1000+seen.index(name)*10,)*2)
  if i==0:(h/'sysop-notes.tsv').write_text('mine');(h/('A'*64+'.tsv')).write_text('mine');(h/'README').write_text('mine')
  run('advance','Keeper')
 kept={p.name for p in h.iterdir()}-{'sysop-notes.tsv','A'*64+'.tsv','README'}
 assert len(seen)==60 and len(kept)<=22,(len(seen),len(kept))
 assert (h/sha(original)).read_bytes()==original and set(seen[-20:])<=kept
 assert all((h/n).read_text()=='mine' for n in ('sysop-notes.tsv','A'*64+'.tsv','README'))
 assert 'Orphan' in (r/'data/scores-reserved.txt').read_text()
 # An old snapshot that comes up again is the one just recorded: never pruned.
 again=b'Keeper\t6\t0\t0\t0\t0\t0\n';(h/sha(again)).write_bytes(again);os.utime(h/sha(again),(T+2000,)*2)
 for n in kept:os.utime(h/n,(T+3000,)*2)
 os.utime(h/sha(original),(T,T));index.write_bytes(again);run('rebuild');assert (h/sha(again)).read_bytes()==again
 print('score history bounded; original, newest, current and unrelated files kept: PASS')
