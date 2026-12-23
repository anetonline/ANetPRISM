if not __debug__:
    raise RuntimeError("Regression assertions must remain enabled")
"""Loopback-only HTTP matrix, queue persistence, crash recovery and concurrency."""
import urllib.parse
import shlex
import concurrent.futures, hashlib, hmac, http.server, json, os, pathlib, subprocess, sys, tempfile, threading, time
exe=str(pathlib.Path(sys.argv[1]).resolve()); checks=0
class Hub(http.server.BaseHTTPRequestHandler):
    arrived=threading.Event()
    calls=[]; status=200; reason='invalid_score'; dedup=set(); delay=0; board=False; rows=None; days=False; gets=[]
    def log_message(self,*a): pass
    def do_POST(self):
        body=self.rfile.read(int(self.headers['Content-Length'])); obj=json.loads(body)
        assert hmac.compare_digest(self.headers['X-A-Net-Signature'],hmac.new(b'x'*32,body,hashlib.sha256).hexdigest())
        self.calls.append(obj); self.arrived.set(); time.sleep(self.delay)
        status=self.status if obj['player']=='Bad' else 200
        if status==200:self.dedup.add(obj['event_id'])
        self.send_response(status); self.end_headers(); self.wfile.write(json.dumps({'ok':1} if status==200 else {'error':self.reason}).encode())
    def do_GET(self):
        self.arrived.set();time.sleep(self.delay)
        self.send_response(200 if self.board else 404);self.end_headers()
        if self.board:
            q=urllib.parse.parse_qs(urllib.parse.urlparse(self.path).query);mode=q['mode'][0];self.gets.append(q)
            obj={'game':'anetprism','mode':mode,'scores':[{'bbs':'Test','player':'Cache','score':123}]}
            if self.days and 'day' in q:obj={'game':'anetprism','mode':mode,'day':q['day'][0],'scores':[{'bbs':'Test','player':'Today','score':45}]}
            reply=json.dumps(obj)
            if self.rows is not None: reply='{"game":"anetprism","mode":"'+mode+'","scores":['+self.rows+']}'
            self.wfile.write((reply if self.board=='valid' else reply[:-2]).encode())
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Hub); threading.Thread(target=server.serve_forever,daemon=True).start()
def line(name='Bad',score=1):return f'anetprism\t20261217\t{name}\t{score}\tstory\ttag\n'.encode()
def eid(raw,offset=0):return hashlib.sha256(b'Test\0'+str(offset).encode()+b'\0'+raw).hexdigest()
def setup(root,raw):
    (root/'hub').mkdir();(root/'data').mkdir()
    (root/'hub/sync.json').write_text(json.dumps(dict(url=f'http://127.0.0.1:{server.server_port}',bbs='Test',secret='x'*32)))
    (root/'data/interbbs-outbox.tsv').write_bytes(raw);Hub.calls=[];Hub.status=200;Hub.reason='invalid_score';Hub.delay=0;Hub.board=False

def run(root,*args,fault=None):
    env=dict(os.environ)
    if fault:env['APR_FAIL']=fault
    return subprocess.run([*shlex.split(os.environ.get("APR_DRIVER_PREFIX","")),exe,*args],cwd=root,capture_output=True,text=True,env=env,timeout=60)
def cursor(root):
    p=root/'data/interbbs-sync.cursor';return int(p.read_text()) if p.exists() else 0
try:
    for status in [400,422,401,403,404,405,408,429,500,502,503,418]:
        with tempfile.TemporaryDirectory(prefix='apr-hub-') as td:
            r=pathlib.Path(td); raw=line()+line('Good',2);setup(r,raw);Hub.status=status
            result=run(r,'--sync')
            if status in (400,422):
                assert result.returncode==0,result.stdout
                assert [x['player'] for x in Hub.calls]==['Bad','Good'] and cursor(r)==len(raw)
                key=eid(line());base=r/'data/interbbs-rejected'/key
                assert base.with_suffix('.raw').read_bytes()==line()
                meta=base.with_suffix('.meta').read_text();assert f'status={status}' in meta and 'reason=invalid_score' in meta and 'timestamp=' in meta
                Hub.status=200;assert run(r,'--replay-rejected',key).returncode==0
                assert Hub.calls[-1]['event_id']==key
                old=base.with_suffix('.json').read_text();base.with_suffix('.json').write_text(old.replace('"score":1','"score":2'))
                before=len(Hub.calls);assert run(r,'--replay-rejected',key).returncode!=0 and len(Hub.calls)==before
            else: assert result.returncode!=0 and cursor(r)==0 and len(Hub.calls)==1
            checks+=1
    for raw in [b'broken\n',b'x'*100000+b'\n',b'a\x00b\n',line(score=100000001),b'anetprism\t20261301\tBad\t1\tstory\tt\n',line()+b'partial']:
        with tempfile.TemporaryDirectory(prefix='apr-malformed-') as td:
            r=pathlib.Path(td);setup(r,raw+line('Good') if not raw.endswith(b'partial') else raw)
            assert run(r,'--sync').returncode==0
            if raw.endswith(b'partial'):assert cursor(r)==len(line())
            else:
                assert cursor(r)==len(raw+line('Good'))
                assert (r/f'data/interbbs-rejected/{eid(raw)}.raw').read_bytes()==raw
            checks+=1
    for checkpoint in ['-1','nope','1','\n','999999999999999999999999999999']:
        with tempfile.TemporaryDirectory(prefix='apr-cursor-') as td:
            r=pathlib.Path(td);setup(r,line());(r/'data/interbbs-sync.cursor').write_text(checkpoint)
            assert run(r,'--sync').returncode!=0 and not Hub.calls
            assert (r/'data/interbbs-sync.cursor').read_text()==checkpoint;checks+=1
    for fault in ['quarantine','checkpoint','after_quarantine','after_checkpoint']:
        with tempfile.TemporaryDirectory(prefix='apr-crash-') as td:
            r=pathlib.Path(td);raw=line()+line('Good');setup(r,raw);Hub.status=400
            result=run(r,'--sync',fault=fault);assert result.returncode!=0
            assert (r/'data/interbbs-outbox.tsv').read_bytes()==raw
            assert run(r,'--sync').returncode==0 and cursor(r)==len(raw)
            assert len(Hub.dedup)==len(set(Hub.dedup));checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-queue-') as td:
        r=pathlib.Path(td);setup(r,b'')
        assert run(r,'queue','Bad',fault='append').returncode!=0 and (r/'data/interbbs-outbox.tsv').read_bytes()==b''
        with concurrent.futures.ThreadPoolExecutor(max_workers=16) as pool:
            results=list(pool.map(lambda i:run(r,'queue',f'Writer{i:03}'),range(100)))
        assert all(x.returncode==0 for x in results)
        rows=(r/'data/interbbs-outbox.tsv').read_bytes().splitlines();assert len(rows)==100 and all(len(x.split(b'\t'))==6 for x in rows)
        assert run(r,'--sync').returncode==0 and len(Hub.calls)==100
        before=len(Hub.calls);assert run(r,'--sync').returncode==0 and len(Hub.calls)==before;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-concurrent-') as td:
        r=pathlib.Path(td);setup(r,line());Hub.status=400;assert run(r,'--sync').returncode==0;Hub.status=200;Hub.delay=2 if os.environ.get('APR_DRIVER_PREFIX') else .3
        Hub.arrived.clear();p=subprocess.Popen([exe,'--replay-rejected',eid(line())],cwd=r,stdout=subprocess.PIPE)
        assert Hub.arrived.wait(10);other=run(r,'--sync');p.wait(timeout=10)
        assert p.returncode==0 and other.returncode!=0;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-rollback-fail-') as td:
        r=pathlib.Path(td);setup(r,line('Good'))
        before=(r/'data/interbbs-outbox.tsv').read_bytes()
        assert run(r,'queue','Bad',fault='append_rollback').returncode!=0
        assert (r/'data/interbbs-outbox.tsv').read_bytes()==before+b'ane'
        assert run(r,'--sync').returncode==0 and cursor(r)==len(before)
        assert run(r,'queue','Bad').returncode!=0;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-unknown-rejection-') as td:
        r=pathlib.Path(td);setup(r,line());Hub.status=400;Hub.reason='unsupported_game'
        assert run(r,'--sync').returncode!=0 and cursor(r)==0;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-ack-before-checkpoint-') as td:
        r=pathlib.Path(td);raw=line('Good');setup(r,raw);Hub.dedup.clear()
        assert run(r,'--sync',fault='checkpoint').returncode!=0 and cursor(r)==0
        assert run(r,'--sync').returncode==0 and cursor(r)==len(raw)
        assert [x['event_id'] for x in Hub.calls]==[eid(raw),eid(raw)] and len(Hub.dedup)==1
        checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-delayed-') as td:
        r=pathlib.Path(td);raw=line('Good').replace(b'20261217',b'20200101');setup(r,raw)
        assert run(r,'--sync').returncode==0
        event=Hub.calls[0];assert event['event_id']==eid(raw) and abs(event['timestamp']-int(time.time()))<60
        assert set(event)=={'game','bbs','player','mode','score','timestamp','event_id'}
        assert (r/'data/interbbs-outbox.tsv').read_bytes()==raw;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-cache-') as td:
        r=pathlib.Path(td);setup(r,b'');Hub.board='valid'
        assert run(r,'--interbbs-test').returncode==0
        cache=r/'data/interbbs-story.tsv';before=cache.read_bytes();assert before==b'Test\tCache\t123\n'
        Hub.board='truncated';assert run(r,'--interbbs-test').returncode!=0 and cache.read_bytes()==before;checks+=1
    # Daily per day: an old hub ignores &day= (no per-day cache, the all-time
    # board stays as it was); a hub that echoes the day gets its own cache.
    with tempfile.TemporaryDirectory(prefix='apr-daily-day-') as td:
        r=pathlib.Path(td);setup(r,b'');Hub.board='valid';Hub.rows=None;Hub.days=False;Hub.gets.clear()
        today=time.strftime('%Y%m%d',time.gmtime())
        assert run(r,'--interbbs-test').returncode==0
        assert any(g.get('day')==[today] and g['mode']==['daily'] for g in Hub.gets),Hub.gets
        assert not (r/'data/interbbs-daily-today.tsv').exists()
        assert (r/'data/interbbs-daily.tsv').read_bytes()==b'Test\tCache\t123\n'
        Hub.days=True;assert run(r,'--interbbs-test').returncode==0
        assert (r/'data/interbbs-daily-today.tsv').read_bytes()==f'#day\t{today}\nTest\tToday\t45\n'.encode()
        assert (r/'data/interbbs-daily.tsv').read_bytes()==b'Test\tCache\t123\n'
        Hub.days=False;assert run(r,'--interbbs-test').returncode==0
        assert not (r/'data/interbbs-daily-today.tsv').exists();checks+=1
        Hub.board='valid';Hub.delay=2 if os.environ.get('APR_DRIVER_PREFIX') else .3;Hub.arrived.clear()
        p=subprocess.Popen([exe,'--interbbs-test'],cwd=r,stdout=subprocess.PIPE)
        assert Hub.arrived.wait(10);assert run(r,'--interbbs-test').returncode!=0;p.wait(timeout=15);assert p.returncode==0;checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-rows-') as td:
        r=pathlib.Path(td);setup(r,b'');Hub.board='valid';cache=r/'data/interbbs-story.tsv'
        row=lambda b,p,s,extra='':'{"bbs":%s,"player":%s,"score":%s%s}'%(json.dumps(b),json.dumps(p),s,extra)
        good=[row('First','One',300),row('Last ]},{[ "q"','Two',100)];want=b'First\tOne\t300\nLast ]},{[ "q"\tTwo\t100\n'
        def board(rows):
            Hub.rows=rows;x=run(r,'--interbbs-test');return x.returncode,cache.read_bytes(),x.stdout
        for bad in ['{}','null','7','"text"','[1,{"a":[2]}]',row('A','B','"9"'),row('A','B','1.5'),row('A','B','-1'),row('A','B','9'*40),row('','B','1'),row('A'*300,'B','1'),'{"bbs":"A","player":"B"}','{"bbs":"A","score":1}']:
            code,data,text=board(good[0]+','+bad+','+good[1]);assert code==0 and data==want and 'Left out 1 ' in text,(bad,code,data,text)
            checks+=1
        assert board(','.join(good))==(0,want,'Uploaded 0 score(s).\n')
        for rows in ('{}','null,7'):code,data,_=board(rows);assert code!=0 and data==want          # nothing usable: keep the old board
        for rows in (good[0]+',{"bbs":"cut',good[0]+',}',good[0]+',{"a":[}'):code,data,_=board(rows);assert code!=0 and data==want,rows
        assert board('')[:2]==(0,b'');checks+=1
        code,data,_=board(row('N'*60,'P'*60,5,',"note":"'+'z'*5000+'"'));assert code==0 and data==b'N'*32+b'\t'+b'P'*32+b'\t5\n';checks+=1
        code,data,_=board(','.join(row('Board %030d'%i,'Player',1000-i) for i in range(400)));lines=data.splitlines()
        assert code==0 and 90<len(lines)<400 and all(int(x.split(b'\t')[2])==1000-i for i,x in enumerate(lines));checks+=1
        Hub.rows=None
    with tempfile.TemporaryDirectory(prefix='apr-legacy-sync-') as td:
        r=pathlib.Path(td);setup(r,line());legacy=r/'data/interbbs-sync.lock';legacy.mkdir();os.utime(legacy,(1,1))
        assert run(r,'--sync').returncode!=0 and not Hub.calls and cursor(r)==0 and legacy.exists();checks+=1
    with tempfile.TemporaryDirectory(prefix='apr-http-fault-') as td:
        r=pathlib.Path(td);setup(r,b'')
        for fault in ('http_fdopen','http_write','http_wait'):
            assert run(r,'http','http://127.0.0.1:1',fault=fault).returncode==0;checks+=1
    print(f'mock hub: {checks} scenarios PASS')
finally:server.shutdown();server.server_close()
