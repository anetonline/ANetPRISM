if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
import concurrent.futures,os,pathlib,subprocess,sys,tempfile,time
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='apr-locks-') as td:
 r=pathlib.Path(td)
 def run(*args):return subprocess.run([exe,*args],cwd=r,capture_output=True,text=True,timeout=10)
 def owner(*args):
  p=subprocess.Popen([exe,*args],cwd=r,stdout=subprocess.PIPE,text=True);assert p.stdout.readline().strip() in ('locked','shared');return p
 assert run('save','LockPlayer','100').returncode==0
 record=next((r/'data/players').glob('*.ply'));guard=record.with_suffix('.lock.guard')
 p=owner('lock','LockPlayer');os.utime(guard,(1,1))
 assert run('lock','LockPlayer').returncode==2
 with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
  assert all(x.returncode==2 for x in pool.map(lambda i:run('lock','LockPlayer'),range(12)))
 p.kill();p.wait();assert run('lock','LockPlayer').returncode==0
 # A terminated previous owner cannot release its replacement's descriptor.
 p=owner('lock','LockPlayer');assert run('lock','LockPlayer').returncode==2;p.wait()
 assert guard.exists()
 # Legacy live owner and unknown ownership fail closed, even when ancient.
 legacy=record.with_suffix('.lock');legacy.mkdir();(legacy/'pid').write_text(str(os.getpid())+'\n');os.utime(legacy,(1,1));assert run('lock','LockPlayer').returncode==2
 (legacy/'pid').write_text('unknown');assert run('lock','LockPlayer').returncode==2
 (legacy/'pid').write_text('999999999999999999999999999999999\n');assert run('lock','LockPlayer').returncode==2
 (legacy/'pid').write_text('2147483647\n');assert run('lock','LockPlayer').returncode==0 and not legacy.exists()
 # Simultaneous first acquisition: exactly one owner must win.
 with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
  results=list(pool.map(lambda i:run('guard','race.guard'),range(12)))
 assert sum(x.returncode==0 for x in results)==1
 if os.name=='nt':
  before=record.read_bytes()
  for sharing in ('share','share-replace'):
   p=owner(sharing,str(record))
   assert run('load','LockPlayer').stdout.strip()==('-1' if sharing=='share' else '1')
   assert run('save','LockPlayer','999').returncode!=0;p.wait();assert record.read_bytes()==before
  # A short read by another node only delays the save.
  for _ in range(5):
   p=owner('share-replace',str(record),'300');assert run('advance','LockPlayer').returncode==0;p.wait()
  assert run('advance','LockPlayer').returncode==0
 else:
  before=record.read_bytes();record.chmod(0)
  assert run('load','LockPlayer').stdout.strip()=='-1' and run('save','LockPlayer','999').returncode!=0
  record.chmod(0o600);assert record.read_bytes()==before
 print('active, ancient live owner, termination, replacement, simultaneous acquisition, legacy directories, unreadable/sharing: PASS')
