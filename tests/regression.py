if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
import concurrent.futures, os, pathlib, subprocess, sys, tempfile
exe=str(pathlib.Path(sys.argv[1]).resolve())
with tempfile.TemporaryDirectory(prefix='apr-regression-') as td:
    root=pathlib.Path(td)
    def run(*args,env=None):
        return subprocess.run([exe,*args],cwd=root,text=True,capture_output=True,env=env)
    with concurrent.futures.ThreadPoolExecutor(max_workers=32) as pool:
        results=list(pool.map(lambda i:run('save',f'P{i:04}',str(i+1)),range(1000)))
    assert all(r.returncode==0 for r in results)
    assert len(list((root/'data/players').glob('*.ply')))==1000
    assert run('rank').stdout.splitlines()[0]=='P0999 1000'
    assert len((root/'data/scores.tsv').read_text().splitlines())==1000
    record=next((root/'data/players').glob('p0000-*.ply'))
    original=record.read_bytes()
    for fault in ('open','write','close','fsync','rename'):
        env=dict(os.environ,APR_FAIL=fault)
        assert run('save','P0000','999',env=env).returncode!=0
        assert record.read_bytes()==original
    # Directory sync may fail after a complete atomic rename. The API reports
    # failure, and the resulting record must still be complete and loadable.
    env=dict(os.environ,APR_FAIL='dirsync')
    assert run('advance','P0000',env=env).returncode!=0
    assert run('load','P0000').stdout.strip()=='1'
    owner=subprocess.Popen([exe,'lock','P0000'],cwd=root,stdout=subprocess.PIPE,text=True)
    assert owner.stdout.readline().strip()=='locked'
    assert run('lock','P0000').returncode==2
    owner.kill(); owner.wait()
    assert run('lock','P0000').returncode==0
    record.write_text('name=P0000\ncareer=broken')
    assert run('load','P0000').stdout.strip()=='-1'
    damaged=record.read_bytes()
    assert run('save','P0000','999').returncode!=0
    assert record.read_bytes()==damaged
    print('1000 concurrent saves, complete recovery, top-15 selection, atomic fault preservation, malformed load: PASS')
