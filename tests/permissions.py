if not __debug__:raise RuntimeError('Regression assertions must remain enabled')
"""Files made by a sysop's own command must stay usable by the BBS account.
Run as root (sudo) to exercise the two-account cases as well."""
import http.server,json,os,pathlib,stat,subprocess,sys,tempfile,threading
if os.name=='nt':print('Windows files inherit the folder ACL: not applicable');sys.exit(0)
exe=str(pathlib.Path(sys.argv[1]).resolve());BBS,OTHER=54321,54322
class Hub(http.server.BaseHTTPRequestHandler):
 def log_message(self,*a):pass
 def do_POST(self):self.rfile.read(int(self.headers['Content-Length']));self.send_response(200);self.end_headers();self.wfile.write(json.dumps({'ok':1,'secret':'s'*40}).encode())
 def do_GET(self):self.send_response(404);self.end_headers()
hub=http.server.ThreadingHTTPServer(('127.0.0.1',0),Hub);threading.Thread(target=hub.serve_forever,daemon=True).start();url=f'http://127.0.0.1:{hub.server_port}'
mode=lambda p:stat.S_IMODE(p.stat().st_mode)
def run(r,*a,uid=None,gid=None,ok=True,umask=0o077):
 kw={} if uid is None else dict(user=uid,group=uid if gid is None else gid,extra_groups=[])
 x=subprocess.run([app,*a],cwd=r,capture_output=True,text=True,timeout=60,umask=umask,**kw)
 assert not ok or x.returncode==0,(a,uid,x.stdout,x.stderr);return x
def everything(r,**k):
 run(r,'--enroll','Perm BBS',url,**k);run(r,'save','Someone','5',**k);run(r,'queue','Someone',**k);run(r,'rebuild',**k);run(r,'advance','Someone',**k);run(r,'rebuild',**k);run(r,'--sync',**k)
def files(r):return [p for d in ('data','hub') for p in (r/d).rglob('*') if p.is_file()]
with tempfile.TemporaryDirectory(prefix='apr-perm-') as td:
 base=pathlib.Path(td);base.chmod(0o755);app=str(base/'driver');pathlib.Path(app).write_bytes(pathlib.Path(exe).read_bytes());os.chmod(app,0o755)
 def site(name,bits,uid=None):
  r=base/name;r.mkdir();os.chown(r,-1,os.getegid());r.chmod(bits) # BSD: a new folder takes /tmp's group
  if uid is not None:os.chown(r,uid,uid)
  return r
 me=os.geteuid()
 # One account: the folder decides who may read, the hub credential stays private.
 for umask,want in ((0o022,0o644),(0o077,0o600)):
  r=site(f'plain{umask:o}',0o755);everything(r,umask=umask);assert files(r)
  for p in files(r):assert me==0 or mode(p)==(0o600 if p.name=='sync.json' else want),(p,oct(mode(p)))
 r=site('group',0o2775);everything(r)
 for p in files(r):assert mode(p)==(0o600 if p.name=='sync.json' else 0o664),(p,oct(mode(p)))
 assert mode(r/'data')&0o20 and mode(r/'data/scores-history')&0o20
 r=site('open',0o777);everything(r);assert not any(mode(p)&0o2 for p in files(r))
 # A sysop's own tighter setting survives a save.
 r=site('tight',0o755);run(r,'save','Someone','5');ply=next((r/'data/players').glob('*.ply'));ply.chmod(0o600);run(r,'advance','Someone');assert mode(ply)==0o600
 (r/'data').chmod(0o700);(r/'data/scores.tsv').unlink(missing_ok=True);run(r,'rebuild');assert mode(r/'data/scores.tsv')==0o600
 if me==0:
  # Root does everything first, then the BBS account must be able to carry on.
  r=site('root-first',0o755,BBS);everything(r)
  for p in [*files(r),r/'data',r/'hub',r/'data/players']:assert p.stat().st_uid==BBS,(p,p.stat().st_uid)
  assert mode(r/'hub/sync.json')==0o600
  for a in (('save','Newcomer','1'),('load','Someone'),('queue','Newcomer'),('rebuild',),('--sync',)):run(r,*a,uid=BBS)
  assert run(r,'load','Never Seen',uid=BBS).stdout.strip()=='0'
  # What 1.0.8 left behind (root-owned, owner-only) is repaired by running as root once.
  r=site('repair',0o755,BBS);everything(r,uid=BBS)
  for n in ('scores-reserved.txt','scores.tsv','scores.lock.guard','interbbs-outbox.tsv.guard','interbbs-sync.lock.guard'):
   os.chown(r/'data'/n,0,0);(r/'data'/n).chmod(0o600)
  assert run(r,'load','Never Seen',uid=BBS).stdout.strip()=='-1' and run(r,'queue','Someone',uid=BBS,ok=False).returncode!=0
  run(r,'rebuild');run(r,'--sync')
  assert run(r,'load','Never Seen',uid=BBS).stdout.strip()=='0';run(r,'queue','Someone',uid=BBS);run(r,'rebuild',uid=BBS)
  # A planted link can't make root give away the file it points to.
  r=site('link',0o755,BBS);run(r,'save','Someone','5',uid=BBS);secret=base/'secret';secret.write_text('root only\n');secret.chmod(0o600)
  for n in ('scores.lock.guard','interbbs-outbox.tsv.guard','interbbs-sync.lock.guard','scores.tsv','interbbs-outbox.tsv'):
   (r/'data'/n).unlink(missing_ok=True);(r/'data'/n).symlink_to(secret)
  run(r,'rebuild',ok=False);run(r,'--enroll','Perm BBS',url,ok=False);run(r,'--sync',ok=False)
  assert secret.stat().st_uid==0 and mode(secret)==0o600
  # Two ordinary accounts sharing a group-writable folder.
  r=site('shared',0o2775,BBS);everything(r,uid=OTHER,gid=BBS);os.chown(r/'hub/sync.json',BBS,BBS)
  for a in (('save','Newcomer','1'),('queue','Newcomer'),('rebuild',),('--sync',)):run(r,*a,uid=BBS)
  print('root handover, 1.0.8 repair, planted links, shared group folder: PASS')
 else:print('(not root: two-account cases skipped)')
 print('file access follows the folder; credential private; sysop modes kept: PASS')
hub.shutdown();hub.server_close()
