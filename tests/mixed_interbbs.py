if not __debug__:raise RuntimeError('Assertions required')
import concurrent.futures,hashlib,hmac,http.server,json,pathlib,shutil,subprocess,sys,tempfile,threading,time,urllib.parse
root=pathlib.Path(__file__).resolve().parent.parent
work=pathlib.Path(sys.argv[1]).resolve()
subprocess.run([sys.executable,str(root/'tests/build_interbbs_clients.py'),str(work)],check=True)
suffix='.exe' if sys.platform=='win32' else ''
old=work/'v107'/('anetprism'+suffix);new=work/'v108'/('anetprism'+suffix)
for app,version in [(old,'1.0.7'),(new,'1.0.10')]:
 assert subprocess.check_output([str(app),'--version'],cwd=work,text=True).strip()=='ANetPRISM v'+version
class Hub(http.server.BaseHTTPRequestHandler):
 lock=threading.Lock();events={};scores={('Historic','Founder','story'):987654};messages=[];calls=[];reject=True;transient=False
 def log_message(self,*a):pass
 def do_POST(self):
  raw=self.rfile.read(int(self.headers['Content-Length']));o=json.loads(raw);secret=('secret-'+o['bbs']+'x'*32).encode()
  assert hmac.compare_digest(self.headers.get('X-A-Net-Signature',''),hmac.new(secret,raw,hashlib.sha256).hexdigest())
  status=200
  with self.lock:
   if self.path=='/v1/score':
    assert set(o)=={'game','bbs','player','mode','score','timestamp','event_id'} and o['game']=='anetprism' and isinstance(o['score'],int) and isinstance(o['timestamp'],int)
    self.calls.append(o.copy())
    if o['player']=='Rejected' and self.reject:status=400;reply={'error':'invalid_score'}
    elif o['player']=='Delayed' and self.transient:status=503;reply={'error':'temporary'}
    else:
     if o['event_id'] not in self.events:
      self.events[o['event_id']]=o.copy();key=(o['bbs'],o['player'],o['mode']);self.scores[key]=max(self.scores.get(key,0),o['score'])
     reply={'ok':1}
   elif self.path=='/v1/chat':
    assert o['game']=='anetprism' and isinstance(o['seq'],int) and isinstance(o['timestamp'],int)
    if o['op']=='message':self.messages.append(f"{o['bbs']} {o['player']}: {o['text']}")
    reply={'ok':1,'players':4,'bbses':4,'chatting':4,'cursor':len(self.messages),'lines':self.messages}
   else:raise AssertionError(self.path)
  self.send_response(status);self.end_headers();self.wfile.write(json.dumps(reply).encode())
 def do_GET(self):
  q=urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query);assert self.path.startswith('/v1/leaderboard?') and q['game']==['anetprism'];mode=q['mode'][0]
  with self.lock:rows=[dict(bbs=b,player=p,score=s) for (b,p,m),s in self.scores.items() if m==mode]
  rows.sort(key=lambda x:(-x['score'],x['bbs'],x['player']))
  self.send_response(200);self.end_headers();self.wfile.write(json.dumps(dict(game='anetprism',mode=mode,scores=rows)).encode())
hub=http.server.ThreadingHTTPServer(('127.0.0.1',0),Hub);threading.Thread(target=hub.serve_forever,daemon=True).start()
from daily_interop import verify
daily=verify(root,work)
checks=[]
try:
 with tempfile.TemporaryDirectory(prefix='apr-mixed-network-') as td:
  base=pathlib.Path(td);nodes={};configs={};expected={};offsets={};profiles={}
  for label in 'ABCD':
   d=base/label;d.mkdir();(d/'data').mkdir();(d/'hub').mkdir();app=d/('anetprism'+suffix);shutil.copy2(old,app);nodes[label]=(d,app)
   cfg=json.dumps(dict(url=f'http://127.0.0.1:{hub.server_port}',chat_url=f'http://127.0.0.1:{hub.server_port}/v1/chat',bbs='BBS-'+label,secret='secret-BBS-'+label+'x'*32))
   (d/'hub/sync.json').write_text(cfg);configs[label]=cfg;offsets[label]=0
   subprocess.run([str(work/'legacy-fixtures'),'seed','2'],cwd=d,check=True)
   profiles[label]={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (d/'data/players').glob('*.ply')}
  def run(label,*args,ok=True):
   d,a=nodes[label];r=subprocess.run([str(a),*args],cwd=d,capture_output=True,text=True,timeout=60)
   if ok:assert r.returncode==0,(label,args,r.stdout,r.stderr)
   return r
  def queue(label,player,score,mode):
   raw=f'anetprism\t20261217\t{player}\t{score}\t{mode}\tlegacy-tag\n'.encode();off=offsets[label];offsets[label]+=len(raw)
   with (nodes[label][0]/'data/interbbs-outbox.tsv').open('ab') as f:f.write(raw)
   eid=hashlib.sha256(('BBS-'+label).encode()+b'\0'+str(off).encode()+b'\0'+raw).hexdigest();expected[eid]=(label,player,score,mode);return eid
  def visible():
   for label in nodes:run(label,'--interbbs-test')
   for mode in ('story','daily','gauntlet'):
    blobs=[(d/f'data/interbbs-{mode}.tsv').read_bytes() for d,a in nodes.values()];assert all(x==blobs[0] for x in blobs)
    wanted={(b,p,s) for (b,p,m),s in Hub.scores.items() if m==mode}
    got={(b,p,int(s)) for b,p,s in (line.split('\t') for line in blobs[0].decode().splitlines())};assert got==wanted
  for phase in range(3):
   if phase==1:shutil.copy2(new,nodes['B'][1])
   if phase==2:shutil.copy2(new,nodes['D'][1])
   for label in nodes:
    for mode in ('story','daily','gauntlet'):queue(label,f'Player{label}',100+phase*100,mode)
   with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(lambda label:run(label,'--sync'),nodes))
   visible();assert Hub.scores[('Historic','Founder','story')]==987654
   for label in nodes:assert run(label,'--chat-test','Caller'+label,'hello-'+str(phase)+'-'+label).returncode==0
   for label in nodes:
    out=run(label,'--chat-test','Caller'+label).stdout
    assert all('hello-'+str(phase)+'-'+other in out for other in nodes)
   checks.append(f'phase {phase}: score modes, bidirectional cache population, signing and chat PASS')
  bad=queue('B','Rejected',1,'story');queue('B','Following',2,'story');run('B','--sync');assert bad not in Hub.events
  queue('A','Independent',3,'story');run('A','--sync');Hub.reject=False;run('B','--replay-rejected',bad);assert bad in Hub.events
  Hub.transient=True;delay=queue('D','Delayed',4,'daily');assert run('D','--sync',ok=False).returncode!=0
  queue('C','Unaffected',5,'gauntlet');run('C','--sync');Hub.transient=False;run('D','--sync');assert delay in Hub.events
  # Queue before a staggered upgrade, preserving the old cursor and event ID.
  pending=queue('A','PendingUpgrade',6,'story');shutil.copy2(new,nodes['A'][1]);run('A','--sync');assert pending in Hub.events;shutil.copy2(old,nodes['A'][1])
  # Same accepted event retried from its original checkpoint: one hub insertion.
  cursor=nodes['C'][0]/'data/interbbs-sync.cursor';before=cursor.read_bytes();retry=queue('C','Retry',7,'story');run('C','--sync');size=len(Hub.events);cursor.write_bytes(before);run('C','--sync');assert len(Hub.events)==size
  # Roll back D with a fully acknowledged queue; A and C remain old throughout final state.
  shutil.copy2(old,nodes['D'][1]);queue('D','RolledBack',8,'gauntlet');run('D','--sync');visible()
  assert set(Hub.events)==set(expected)
  for eid,(label,p,s,m) in expected.items():
   event=Hub.events[eid];assert (event['bbs'],event['player'],event['score'],event['mode'])==('BBS-'+label,p,s,m)
  for label,(d,a) in nodes.items():
   assert (d/'hub/sync.json').read_text()==configs[label]
   assert {p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (d/'data/players').glob('*.ply')}==profiles[label]
  result={'hub':'isolated protocol mock, not production server implementation','baseline':'489bbc0 full unmodified application','phases':checks,'accepted_events':len(Hub.events),'expected_events':len(expected),'existing_score':987654,'lost_scores':0,'incompatible_submissions':0,'duplicate_accepted_events':0,'bidirectional_score_and_chat_visibility':True,'staggered_upgrade_and_rollback':'PASS','configuration_bytes_unchanged':True,'original_serializer_player_files_preserved':8,'daily_puzzle_equivalence':daily}
  (work/'mixed-version-results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
finally:hub.shutdown();hub.server_close()
