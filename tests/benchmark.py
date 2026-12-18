if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
"""Benchmark realistic synthetic records, using the original serializer template."""
import hashlib,json,pathlib,statistics,subprocess,sys,tempfile,time
new,old=[str(pathlib.Path(x).resolve()) for x in sys.argv[1:3]];rows=[]
with tempfile.TemporaryDirectory(prefix='apr-benchmark-') as td:
 r=pathlib.Path(td);subprocess.run([old,'seed','1'],cwd=r,check=True)
 template=next((r/'data/players').glob('*.ply')).read_text()
 for count in (100,1000,5000,10000):
  for i in range(len(list((r/'data/players').glob('*.ply'))),count):
   name=f'Bench{i:05}';low=name.lower();p=r/'data/players'/f'{low}-{hashlib.sha256(low.encode()).hexdigest()[:8]}.ply'
   p.write_text(template.replace('name=Upgrade0000','name='+name))
  result={'players':count}
  for label,args in [('leaderboard_ms',['rank']),('index_rebuild_ms',['rebuild']),('save_ms',['advance','Upgrade0000'])]:
   values=[]
   for _ in range(3):
    start=time.perf_counter();subprocess.run([new,*args],cwd=r,stdout=subprocess.DEVNULL,check=True);values.append((time.perf_counter()-start)*1000)
   result[label]=round(statistics.median(values),3)
  rows.append(result)
print(json.dumps(rows,indent=2))
