if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
import hashlib,os,pathlib,subprocess,sys,tempfile
new,old=[str(pathlib.Path(x).resolve()) for x in sys.argv[1:3]]
with tempfile.TemporaryDirectory(prefix='apr-compat-') as td:
 r=pathlib.Path(td)
 def run(exe,*args,env=None):return subprocess.run([exe,*args],cwd=r,text=True,capture_output=True,env=env)
 assert run(old,'seed','1').returncode==0
 p=next((r/'data/players').glob('*.ply'));raw=p.read_bytes();index=r/'data/scores.tsv';original_index=index.read_bytes()
 for bad in [b'',b'name=Upgrade0000\n',raw[:-1],raw[:len(raw)//2],raw.replace(b'career=1000000',b'career=overflow'),raw.replace(b'stage=0',b'stage=999999999999999999999'),raw.replace(b'daily_score=200',b'daily_score=12garbage')]:
  p.write_bytes(bad);assert run(new,'load','Upgrade0000').stdout.strip()=='-1';assert run(new,'save','Upgrade0000','999').returncode!=0;assert p.read_bytes()==bad
 p.write_bytes(raw)
 # Unknown keys and optional preferences keep old defaults; case is preserved.
 p.write_bytes(raw.replace(b'pref_mouse=0\n',b'')+b'future_optional=42\n')
 assert run(new,'export','upgrade0000').stdout==run(old,'export','upgrade0000').stdout
 p.write_bytes(raw)
 # Orphan, corrupt, duplicate index rows are retained byte-for-byte in history.
 original_index+=original_index+b'Orphan\t9999\t0\t0\t0\t0\t0\nbroken\n';index.write_bytes(original_index)
 assert run(new,'load','Orphan').stdout.strip()=='-1'
 assert run(new,'save','Orphan','0').returncode!=0
 assert run(new,'rebuild').returncode==0
 assert run(new,'load','Orphan').stdout.strip()=='-1'
 assert run(new,'save','Orphan','0').returncode!=0
 assert not list((r/'data/players').glob('orphan-*.ply'))
 saved=r/'data/scores-history'/f'{hashlib.sha256(original_index).hexdigest()}.tsv';assert saved.read_bytes()==original_index
 assert 'previous-only: Orphan' in (r/'data/scores-reconciliation.txt').read_text()
 assert run(new,'save','GenuinelyNew','1').returncode==0
 # Historical identity remains reserved after its derived index row is gone.
 index.write_text('')
 assert run(new,'load','Orphan').stdout.strip()=='-1'
 assert run(new,'save','Orphan','0').returncode!=0
 assert run(new,'rebuild').returncode==0
 # Interrupted index replacement cannot destroy the previous index.
 before=index.read_bytes()
 for fault in ('alloc','index_replace'):
  env=dict(os.environ,APR_FAIL=fault);assert run(new,'rebuild',env=env).returncode!=0;assert index.read_bytes()==before
 assert run(new,'rebuild').returncode==0
 before=index.read_bytes()
 if os.name=='nt':
  holder=subprocess.Popen([new,'share',str(p)],cwd=r,stdout=subprocess.PIPE,text=True);assert holder.stdout.readline().strip()=='shared'
  assert run(new,'rebuild').returncode!=0;holder.wait(timeout=10)
 else:
  permissions=p.stat().st_mode;p.chmod(0)
  try:assert run(new,'rebuild').returncode!=0
  finally:p.chmod(permissions)
 assert index.read_bytes()==before
 for fault in ('before_replace','after_replace'):
  p.write_bytes(raw);env=dict(os.environ,APR_FAIL=fault)
  assert run(new,'advance','Upgrade0000',env=env).returncode!=0
  assert run(new,'load','Upgrade0000').stdout.strip()=='1'
  values=dict(x.split('=',1) for x in p.read_text().splitlines())
  assert int(values['career']) in (1000000,1000007)
 print('legacy serializer, optional fields, case identity, damaged/truncated/numeric overflow, index evidence and interrupted rebuild: PASS')
